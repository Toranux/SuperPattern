#include "TimelinePanel.h"

namespace sp::ui
{
using timeline::Clip;

namespace
{
    constexpr float kMinZoom = 2.0f, kMaxZoom = 120.0f;

    juce::Colour bankColour (int pattern)
    {
        static const juce::Colour colours[] = { col::accent, col::warm, col::melody, col::tie };
        return pattern < 0 ? col::stepOff : colours[(pattern / 8) % 4];
    }

    juce::Colour deviceColour (const Device& d)
    {
        if (d.typeId == "melody-pattern") return col::melody;
        if (d.typeId == "mono-pattern")   return col::mono;
        if (d.typeId == "chord-pattern")  return col::chord;
        if (d.typeId == "karvan-drum") return col::karvanDrum;
        if (d.typeId == "karvan-melody") return col::karvanMelody;
        return col::accent;
    }

    juce::String clipLabel (const Clip& c)
    {
        return timeline::patternName (c.pattern) + (c.repeats > 1 ? utf8 (" \xc3\x97") + juce::String (c.repeats) : juce::String());
    }
}

//==============================================================================
TimelineView::TimelineView (SuperPatternProcessor& p) : proc (p)
{
    setWantsKeyboardFocus (true);
    setOpaque (true);
    buildRows();
}

void TimelineView::buildRows()
{
    seenRackVersion = proc.rackVersion.load();
    drag = Drag::none;      // row indices change
    hover = {};
    rows.clear();
    int y = 0;
    for (auto* d : proc.getDevices())
    {
        if (d->numPatterns() == 0)
            continue;
        rows.push_back ({ d, -1, y, trackHeight });
        y += trackHeight;
        const int numParams = (int) d->getParams().size();
        for (int lane : d->track.shownLanes)
        {
            if (lane < 0 || lane >= numParams)
                continue;
            rows.push_back ({ d, lane, y, laneHeight });
            y += laneHeight;
        }
    }
    contentHeight = y;

    // Forget devices that left the rack (their address may be reused by a new one)
    const auto devices = proc.getDevices();
    exportOff.erase (std::remove_if (exportOff.begin(), exportOff.end(), [&] (const Device* d)
                     { return std::find (devices.begin(), devices.end(), d) == devices.end(); }),
                     exportOff.end());

    bool selectionAlive = false;
    for (auto& r : rows)
        selectionAlive = selectionAlive || r.device == selDevice;
    if (! selectionAlive)
    {
        selDevice = nullptr;
        selClip = -1;
    }
    setScroll (scrollX, scrollY);
    repaint();
}

std::vector<double> TimelineView::clipStarts (const Device& d) const
{
    const int n = d.track.size();
    std::vector<double> s ((size_t) n + 1, 0.0);
    for (int i = 0; i < n; ++i)
        s[(size_t) i + 1] = s[(size_t) i] + d.clipBeats (i, bar());
    return s;
}

int TimelineView::getContentWidth() const
{
    const auto song = proc.currentSong();
    double end = juce::jmax (song.lengthBeats, song.loopEndBeats(), song.endOn ? song.endBeats() : 0.0);
    for (auto& r : rows)
        if (r.lane < 0)
            end = juce::jmax (end, r.device->trackBeats (bar()) + r.device->patternBeats (r.device->currentPattern()));
    return (int) ((end + bar() * 8.0) * proc.timelineZoom);
}

int TimelineView::getContentHeight() const { return contentHeight; }

void TimelineView::setScroll (int x, int y)
{
    const int gridW = juce::jmax (1, getWidth() - headerWidth);
    const int gridH = juce::jmax (1, getHeight() - rulerHeight);
    x = juce::jlimit (0, juce::jmax (0, getContentWidth() - gridW), x);
    y = juce::jlimit (0, juce::jmax (0, contentHeight - gridH), y);
    if (x == scrollX && y == scrollY)
        return;
    scrollX = x;
    scrollY = y;
    repaint();
    if (onScrollChanged) onScrollChanged();
}

void TimelineView::setZoom (float z, int anchorX)
{
    z = juce::jlimit (kMinZoom, kMaxZoom, z);
    if (anchorX < headerWidth) anchorX = headerWidth;
    const double anchorBeat = beatAt (anchorX);
    proc.timelineZoom = z;
    scrollX = juce::jmax (0, (int) (anchorBeat * z) - (anchorX - headerWidth));
    setScroll (scrollX, scrollY);
    repaint();
    if (onScrollChanged) onScrollChanged();
}

void TimelineView::zoomToFit()
{
    double end = proc.songLength();
    if (end <= 0.0) end = bar() * 8.0;
    const int gridW = juce::jmax (100, getWidth() - headerWidth - 20);
    setZoom ((float) (gridW / (end + bar())), headerWidth);
    setScroll (0, scrollY);
}

double TimelineView::beatAt (int x) const { return (x - headerWidth + scrollX) / (double) proc.timelineZoom; }
int TimelineView::xOf (double beat) const  { return headerWidth + (int) std::round (beat * proc.timelineZoom) - scrollX; }

int TimelineView::playingClipOf (const Device& d) const
{
    const double pos = proc.songPosition.load();
    const int n = d.track.size();
    if (pos < 0.0 || n == 0 || ! proc.timelineEnabled.load())
        return -1;
    const auto s = clipStarts (d);
    for (int i = 0; i < n; ++i)
        if (pos < s[(size_t) i + 1])
            return i;
    return n - 1;   // after its end the last clip keeps going
}

void TimelineView::setExportMode (bool on)
{
    exportMode = on;
    repaint();
    if (onExportChanged) onExportChanged();
}

std::vector<const Device*> TimelineView::exportDevices() const
{
    std::vector<const Device*> r;
    for (const auto& row : rows)
        if (row.lane < 0 && exported (*row.device))
            r.push_back (row.device);
    return r;
}

int TimelineView::numTracks() const
{
    int n = 0;
    for (const auto& row : rows)
        n += row.lane < 0 ? 1 : 0;
    return n;
}

void TimelineView::syncWithRack()
{
    if (proc.rackVersion.load() != seenRackVersion)
        buildRows();
}

void TimelineView::refresh()
{
    syncWithRack();

    if (selDevice != nullptr && selClip >= selDevice->track.size())
        selClip = -1;

    const int w = getContentWidth();
    if (w != lastContentWidth)
    {
        lastContentWidth = w;
        if (onScrollChanged) onScrollChanged();
    }

    const double pos = proc.songPosition.load();
    if (followPlayhead && pos >= 0.0 && drag == Drag::none)
    {
        const int gridW = getWidth() - headerWidth;
        const int px = (int) (pos * proc.timelineZoom);
        if (px < scrollX || px > scrollX + gridW - 40)
            setScroll (px - gridW / 10, scrollY);
    }
    repaint();
}

//==============================================================================
// Painting
void TimelineView::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);
    const double songLen = proc.songLength();
    const auto barPx = bar() * proc.timelineZoom;
    const int gridTop = rulerHeight;

    // Rows
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (headerWidth, gridTop, getWidth() - headerWidth, getHeight() - gridTop);

        for (size_t i = 0; i < rows.size(); ++i)
        {
            const auto& r = rows[i];
            const int top = rowTop (r);
            if (top > getHeight() || top + r.h < gridTop)
                continue;
            g.setColour (r.lane < 0 ? col::panel : col::bg.interpolatedWith (col::panel, 0.45f));
            g.fillRect (headerWidth, top, getWidth() - headerWidth, r.h);
        }

        // After the song end (tracks hold their last clip) a little dimmed, after the end marker more
        const auto song = proc.currentSong();
        auto dimFrom = [&] (double beat, float alpha)
        {
            const int x = juce::jmax (headerWidth, xOf (beat));
            if (x < getWidth())
            {
                g.setColour (juce::Colours::black.withAlpha (alpha));
                g.fillRect (x, gridTop, getWidth() - x, getHeight() - gridTop);
            }
        };
        if (songLen > 0.0)  dimFrom (songLen, 0.18f);
        if (song.endOn)     dimFrom (song.endBeats(), 0.35f);
        if (song.looping())
        {
            const int x0 = xOf (song.loopStart), x1 = xOf (song.loopEndBeats());
            g.setColour (col::accent.withAlpha (0.05f));
            g.fillRect (x0, gridTop, x1 - x0, getHeight() - gridTop);
        }

        // Bar and beat lines
        if (barPx > 2.0)
        {
            const double firstBar = std::floor (beatAt (headerWidth) / bar());
            for (double b = firstBar; ; b += 1.0)
            {
                const int x = xOf (b * bar());
                if (x > getWidth()) break;
                g.setColour (col::panelHi.withAlpha (0.9f));
                g.fillRect (x, gridTop, 1, getHeight() - gridTop);
                if (proc.timelineZoom >= 12.0f)
                {
                    g.setColour (col::panelHi.withAlpha (0.35f));
                    for (int beat = 1; beat < (int) std::round (bar()); ++beat)
                        g.fillRect (xOf (b * bar() + beat), gridTop, 1, getHeight() - gridTop);
                }
            }
        }

        for (const auto& r : rows)
        {
            const int top = rowTop (r);
            if (top > getHeight() || top + r.h < gridTop)
                continue;
            const int playing = playingClipOf (*r.device);
            if (r.lane < 0) paintTrack (g, r, playing);
            else            paintLane (g, r, playing);
            if (exportMode && ! exported (*r.device))
            {
                g.setColour (col::bg.withAlpha (0.6f));
                g.fillRect (headerWidth, top, getWidth() - headerWidth, r.h);
            }
            g.setColour (col::bg);
            g.fillRect (headerWidth, top + r.h - 1, getWidth() - headerWidth, 1);
        }

        // Loop and end lines, playhead
        if (song.looping())
        {
            g.setColour (col::accent.withAlpha (0.7f));
            g.fillRect (xOf (song.loopStart) - 1, gridTop, 2, getHeight() - gridTop);
            g.fillRect (xOf (song.loopEndBeats()) - 1, gridTop, 2, getHeight() - gridTop);
        }
        if (song.endOn)
        {
            g.setColour (col::bypass.withAlpha (0.85f));
            g.fillRect (xOf (song.endBeats()) - 1, gridTop, 2, getHeight() - gridTop);
        }
        const double hostEnd = proc.hostLoopEnd.load();
        if (hostEnd > 0.0)
        {
            g.setColour (col::warm.withAlpha (0.6f));
            const int x = xOf (hostEnd);
            for (int y = gridTop; y < getHeight(); y += 8)
                g.fillRect (x, y, 1, 4);
        }
        const double pos = proc.songPosition.load();
        if (pos >= 0.0 && proc.timelineEnabled.load())
        {
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.fillRect (xOf (pos), gridTop, 2, getHeight() - gridTop);
        }
        else
        {
            g.setColour (juce::Colours::white.withAlpha (0.3f));   // stopped: play starts here
            g.fillRect (xOf (proc.cuePosition.load()), gridTop, 1, getHeight() - gridTop);
        }
        if (drag == Drag::playhead)
        {
            g.setColour (juce::Colours::white.withAlpha (0.5f));
            g.fillRect (xOf (dragCue), gridTop, 2, getHeight() - gridTop);
        }

        if (rows.empty())
        {
            g.setColour (col::dim);
            g.setFont (juce::FontOptions (14.0f));
            g.drawText ("Add a device to the rack to arrange its patterns here.",
                        getLocalBounds().withTrimmedLeft (headerWidth).withTrimmedTop (rulerHeight),
                        juce::Justification::centred);
        }
    }

    paintRuler (g, songLen);
    paintHeaders (g);
}

void TimelineView::paintRuler (juce::Graphics& g, double songLen)
{
    auto r = juce::Rectangle<int> (0, 0, getWidth(), rulerHeight);
    g.setColour (col::toolbar);
    g.fillRect (r);
    g.setColour (col::panelHi);
    g.fillRect (0, rulerHeight - 1, getWidth(), 1);
    g.setColour (col::bg.withAlpha (0.6f));
    g.fillRect (headerWidth, 0, getWidth() - headerWidth, markerHeight);   // the marker strip

    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (headerWidth, 0, getWidth() - headerWidth, rulerHeight);

    // Bar numbers (below the marker strip)
    const double barPx = bar() * proc.timelineZoom;
    int every = 1;
    while (every * barPx < 34.0 && every < 256)
        every *= 2;

    g.setFont (juce::FontOptions (11.0f));
    const int firstBar = (int) std::floor (beatAt (headerWidth) / bar());
    for (int b = (firstBar / every) * every; ; b += every)
    {
        const int x = xOf (b * bar());
        if (x > getWidth()) break;
        g.setColour (col::dim);
        g.fillRect (x, rulerHeight - 7, 1, 6);
        g.setColour (col::text.withAlpha (0.8f));
        g.drawText (juce::String (b + 1), x + 3, markerHeight, 40, rulerHeight - markerHeight - 2, juce::Justification::centredLeft);
    }

    if (songLen > 0.0)
    {
        g.setColour (col::dim);
        g.fillRect (xOf (songLen), markerHeight, 1, rulerHeight - markerHeight);
    }

    const auto song = proc.currentSong();
    const auto hot = [this] (Part p) { return hover.part == p || (drag == Drag::marker && dragMarker == p); };

    // Loop band with a handle at each end
    {
        const float x0 = (float) xOf (song.loopStart), x1 = (float) xOf (song.loopEndBeats());
        const bool on = song.looping();
        const auto c = on ? col::accent : col::dim;
        auto band = juce::Rectangle<float> (x0, 2.0f, juce::jmax (2.0f, x1 - x0), (float) markerHeight - 4.0f);
        g.setColour (c.withAlpha (hot (Part::loopBand) ? 0.55f : on ? 0.35f : 0.18f));
        g.fillRoundedRectangle (band, 3.0f);
        for (auto [x, part] : { std::pair<float, Part> { x0, Part::loopStart }, { x1, Part::loopEnd } })
        {
            g.setColour (hot (part) ? juce::Colours::white : c);
            g.fillRoundedRectangle (x - 2.5f, 1.0f, 5.0f, (float) markerHeight - 2.0f, 2.0f);
        }
        const juce::String label = ! song.loop ? juce::String ("loop off")
                                 : song.loopCount == 0 ? utf8 ("\xe2\x86\xba \xe2\x88\x9e")
                                 : utf8 ("\xe2\x86\xba \xc3\x97") + juce::String (song.loopCount);
        if (band.getWidth() > 44.0f)
        {
            g.setColour (on ? col::text : col::dim);
            g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
            g.drawText (label, band.reduced (6.0f, 0.0f), juce::Justification::centredLeft, true);
        }
    }

    // End flag
    if (song.endOn)
    {
        const float x = (float) xOf (song.endBeats());
        auto flag = juce::Rectangle<float> (x - 1.0f, 1.0f, 34.0f, (float) markerHeight - 2.0f);
        g.setColour (hot (Part::endMarker) ? col::bypass.brighter (0.3f) : col::bypass);
        g.fillRoundedRectangle (flag, 2.0f);
        g.fillRect (x - 1.0f, 1.0f, 2.0f, (float) rulerHeight - 1.0f);
        g.setColour (col::bg);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText ("END", flag, juce::Justification::centred);
    }

    // Host loop end
    const double hostEnd = proc.hostLoopEnd.load();
    if (hostEnd > 0.0)
    {
        const int x = xOf (hostEnd);
        g.setColour (col::warm);
        g.fillRect (x, markerHeight, 1, rulerHeight - markerHeight);
        g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        g.drawText ("HOST", x - 34, markerHeight, 31, rulerHeight - markerHeight - 2, juce::Justification::centredRight);
    }

    // Playhead: filled while playing; hollow while stopped (play starts there); a ghost while dragged
    auto triangle = [&] (double beat, juce::Colour c, bool filled)
    {
        const float x = (float) xOf (beat) + 1.0f;
        juce::Path tri;
        tri.addTriangle (x - 6.0f, (float) markerHeight + 1.0f, x + 6.0f, (float) markerHeight + 1.0f, x, (float) rulerHeight - 2.0f);
        g.setColour (c);
        if (filled) g.fillPath (tri);
        else        g.strokePath (tri, juce::PathStrokeType (1.5f));
    };
    const double pos = proc.songPosition.load();
    if (pos >= 0.0 && proc.timelineEnabled.load())
        triangle (pos, juce::Colours::white, true);
    else
        triangle (proc.cuePosition.load(), juce::Colours::white.withAlpha (hot (Part::ruler) ? 0.9f : 0.6f), false);
    if (drag == Drag::playhead)
        triangle (dragCue, juce::Colours::white.withAlpha (0.6f), true);
}

void TimelineView::paintTrack (juce::Graphics& g, const Row& r, int playing)
{
    auto& d = *r.device;
    const auto clips = d.track.getClips();
    const auto starts = clipStarts (d);
    const int top = rowTop (r);

    for (int i = 0; i < (int) clips.size(); ++i)
    {
        const auto& c = clips[(size_t) i];
        const int x0 = xOf (starts[(size_t) i]), x1 = xOf (starts[(size_t) i + 1]);
        if (x1 < headerWidth || x0 > getWidth())
            continue;

        auto box = juce::Rectangle<int> (x0, top + 4, x1 - x0, r.h - 9).toFloat().reduced (1.0f, 0.0f);
        const bool isPlaying = i == playing;
        const bool isSelected = &d == selDevice && i == selClip;
        const bool isDragged = drag == Drag::move && dragMoved && rows[(size_t) dragRow].device == &d && i == dragClip;
        auto fill = bankColour (c.pattern);
        if (c.pattern < 0)          fill = col::stepOff;
        g.setColour (fill.withAlpha (isDragged ? 0.3f : isPlaying ? 0.95f : 0.62f));
        g.fillRoundedRectangle (box, 4.0f);

        // One tick per repeat
        if (c.repeats > 1)
        {
            g.setColour (col::bg.withAlpha (0.45f));
            const double one = (starts[(size_t) i + 1] - starts[(size_t) i]) / c.repeats;
            for (int k = 1; k < c.repeats; ++k)
            {
                const int x = xOf (starts[(size_t) i] + one * k);
                g.fillRect (x, (int) box.getY() + 3, 1, (int) box.getHeight() - 6);
            }
        }

        if (isPlaying)
        {
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.drawRoundedRectangle (box.reduced (0.5f), 4.0f, 1.2f);
        }
        if (isSelected)
        {
            g.setColour (juce::Colours::white);
            g.drawRoundedRectangle (box.reduced (1.0f), 4.0f, 2.0f);
        }

        if (box.getWidth() > 14.0f)
        {
            g.setColour (c.pattern < 0 ? col::dim : col::bg);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (clipLabel (c), box.reduced (5.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
        }
    }

    // Insertion marker while moving a clip
    if (drag == Drag::move && dragMoved && dragTarget >= 0 && rows[(size_t) dragRow].device == &d)
    {
        const int x = xOf (starts[(size_t) juce::jlimit (0, (int) clips.size(), dragTarget)]);
        g.setColour (juce::Colours::white);
        g.fillRect (x - 1, top + 2, 3, r.h - 5);
    }

    // "+" slot after the end: click to add the device's current pattern
    const int p = d.currentPattern();
    const double end = starts.back();
    const int gx0 = xOf (end), gx1 = xOf (end + d.patternBeats (p));
    if (gx1 > headerWidth && gx0 < getWidth())
    {
        const bool hot = hover.part == Part::ghost && hover.row >= 0 && rows[(size_t) hover.row].device == &d;
        auto box = juce::Rectangle<int> (gx0, top + 4, gx1 - gx0, r.h - 9).toFloat().reduced (1.0f, 0.0f);
        juce::Path outline, dashed;
        outline.addRoundedRectangle (box, 4.0f);
        const float dash[] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, outline, dash, 2);
        g.setColour (bankColour (p).withAlpha (hot ? 0.9f : 0.4f));
        g.fillPath (dashed);
        if (hot)
        {
            g.setColour (bankColour (p).withAlpha (0.15f));
            g.fillRoundedRectangle (box, 4.0f);
        }
        if (box.getWidth() > 20.0f)
        {
            g.setColour (bankColour (p).withAlpha (hot ? 1.0f : 0.6f));
            g.setFont (juce::FontOptions (12.0f));
            g.drawText ("+ " + timeline::patternName (p), box.reduced (5.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
        }
    }
}

void TimelineView::paintLane (juce::Graphics& g, const Row& r, int playing)
{
    auto& d = *r.device;
    const auto& param = d.getParams()[(size_t) r.lane];
    const auto clips = d.track.getClips();
    const auto starts = clipStarts (d);
    const int top = rowTop (r);
    const auto colour = deviceColour (d);

    for (int i = 0; i < (int) clips.size(); ++i)
    {
        const int x0 = xOf (starts[(size_t) i]), x1 = xOf (starts[(size_t) i + 1]);
        if (x1 < headerWidth || x0 > getWidth())
            continue;
        auto box = juce::Rectangle<int> (x0, top + 3, x1 - x0, r.h - 7).toFloat().reduced (1.0f, 0.0f);
        const float v = clips[(size_t) i].values[(size_t) r.lane];

        g.setColour (col::stepOff.withAlpha (0.5f));
        g.fillRoundedRectangle (box, 3.0f);

        if (timeline::isSet (v))
        {
            const float n = param.toggle ? (v >= 0.5f ? 1.0f : 0.0f) : param.toNormal (v);
            auto filled = box.withTrimmedTop (box.getHeight() * (1.0f - juce::jmax (0.08f, n)));
            g.setColour (colour.withAlpha (i == playing ? 0.95f : 0.65f));
            g.fillRoundedRectangle (filled, 3.0f);
            if (box.getWidth() > 24.0f)
            {
                g.setColour (col::text);
                g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
                g.drawText (param.format (v), box.reduced (4.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
            }
        }
        else if (box.getWidth() > 24.0f)
        {
            g.setColour (col::dim.withAlpha (0.6f));
            g.setFont (juce::FontOptions (10.0f));
            g.drawText (utf8 ("\xe2\x80\x94"), box.reduced (4.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, true);
        }
    }
}

void TimelineView::paintHeaders (juce::Graphics& g)
{
    g.setColour (col::toolbar);
    g.fillRect (0, 0, headerWidth, getHeight());
    g.setColour (col::dim);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText ("TRACKS", 10, 0, headerWidth - 20, rulerHeight, juce::Justification::centredLeft);

    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (0, rulerHeight, headerWidth, getHeight() - rulerHeight);

    for (size_t i = 0; i < rows.size(); ++i)
    {
        const auto& r = rows[i];
        const int top = rowTop (r);
        if (top > getHeight() || top + r.h < rulerHeight)
            continue;
        auto& d = *r.device;
        auto area = juce::Rectangle<int> (0, top, headerWidth, r.h);
        const bool hot = hover.row == (int) i;

        if (r.lane < 0)
        {
            g.setColour (col::header);
            g.fillRect (area.withTrimmedBottom (1));
            g.setColour (d.bypass.load() ? col::bypass : deviceColour (d));
            g.fillRect (area.getX(), area.getY() + 1, 4, area.getHeight() - 2);

            auto text = area.withTrimmedLeft (12).withTrimmedRight (32);
            if (exportMode)
            {
                const bool on = exported (d);
                auto box = juce::Rectangle<float> (12.0f, (float) top + (float) (r.h - 16) / 2.0f, 16.0f, 16.0f);
                g.setColour (on ? col::warm : col::panelHi);
                g.fillRoundedRectangle (box, 3.0f);
                g.setColour (hot && hover.part == Part::headerCheck ? col::text : col::dim);
                g.drawRoundedRectangle (box, 3.0f, 1.0f);
                if (on)
                {
                    juce::Path tick;
                    tick.startNewSubPath (box.getX() + 3.5f, box.getCentreY());
                    tick.lineTo (box.getX() + 7.0f, box.getBottom() - 4.0f);
                    tick.lineTo (box.getRight() - 3.5f, box.getY() + 4.0f);
                    g.setColour (col::bg);
                    g.strokePath (tick, juce::PathStrokeType (2.0f));
                }
                text.removeFromLeft (22);
            }
            g.setColour (col::text);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText (d.name, text.removeFromTop (r.h / 2 + 3).withTrimmedTop (3), juce::Justification::bottomLeft, true);
            g.setColour (col::dim);
            g.setFont (juce::FontOptions (10.0f));
            const int n = d.track.size();
            g.drawText (n == 0 ? juce::String ("empty: plays ") + timeline::patternName (d.currentPattern())
                               : juce::String (n) + (n == 1 ? " clip, " : " clips, ")
                                   + juce::String (d.trackBeats (bar()) / bar(), 1).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + " bars",
                        text, juce::Justification::topLeft, true);

            auto add = juce::Rectangle<int> (headerWidth - 28, top + (r.h - 20) / 2, 20, 20).toFloat();
            const bool addHot = hot && hover.part == Part::headerAdd;
            g.setColour (addHot ? deviceColour (d) : col::panelHi);
            g.fillRoundedRectangle (add, 4.0f);
            g.setColour (addHot ? col::bg : col::text);
            g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
            g.drawText ("+", add, juce::Justification::centred);
        }
        else
        {
            g.setColour (col::toolbar.interpolatedWith (col::panel, 0.5f));
            g.fillRect (area.withTrimmedBottom (1));
            g.setColour (deviceColour (d).withAlpha (0.5f));
            g.fillRect (area.getX() + 12, area.getY() + 6, 2, area.getHeight() - 12);
            g.setColour (col::text.withAlpha (0.85f));
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (d.getParams()[(size_t) r.lane].name, area.withTrimmedLeft (20).withTrimmedRight (30),
                        juce::Justification::centredLeft, true);

            auto close = juce::Rectangle<int> (headerWidth - 26, top + (r.h - 16) / 2, 16, 16).toFloat();
            g.setColour (hot && hover.part == Part::headerClose ? col::bypass : col::dim);
            g.setFont (juce::FontOptions (12.0f));
            g.drawText (utf8 ("\xe2\x9c\x95"), close, juce::Justification::centred);
        }
    }

    g.setColour (col::panelHi);
    g.fillRect (headerWidth - 1, 0, 1, getHeight());
}

//==============================================================================
// Hit testing
TimelineView::Hit TimelineView::hitAt (juce::Point<int> p) const
{
    Hit h;
    if (p.y < rulerHeight)
    {
        h.part = p.x < headerWidth ? Part::none : Part::ruler;
        if (p.x >= headerWidth && p.y < markerHeight + 4)
        {
            const auto song = proc.currentSong();
            const int x0 = xOf (song.loopStart), x1 = xOf (song.loopEndBeats());
            if (song.endOn && p.x >= xOf (song.endBeats()) - 5 && p.x <= xOf (song.endBeats()) + 34)
                h.part = Part::endMarker;
            else if (std::abs (p.x - x1) <= 6)  h.part = Part::loopEnd;
            else if (std::abs (p.x - x0) <= 6)  h.part = Part::loopStart;
            else if (p.x > x0 && p.x < x1)      h.part = Part::loopBand;
        }
        return h;
    }
    for (size_t i = 0; i < rows.size(); ++i)
    {
        const int top = rowTop (rows[i]);
        if (p.y >= top && p.y < top + rows[i].h)
        {
            h.row = (int) i;
            break;
        }
    }
    if (h.row < 0)
        return h;

    const auto& r = rows[(size_t) h.row];
    const int top = rowTop (r);
    if (p.x < headerWidth)
    {
        h.part = Part::header;
        if (exportMode && r.lane < 0 && p.x < headerWidth - 30)
            h.part = Part::headerCheck;
        if (r.lane < 0 && juce::Rectangle<int> (headerWidth - 30, top, 28, r.h).contains (p))
            h.part = Part::headerAdd;
        if (r.lane >= 0 && juce::Rectangle<int> (headerWidth - 30, top, 28, r.h).contains (p))
            h.part = Part::headerClose;
        return h;
    }

    const auto& d = *r.device;
    const auto starts = clipStarts (d);
    const int n = (int) starts.size() - 1;
    const double beat = beatAt (p.x);

    if (r.lane < 0)
    {
        // Right edges first, so the handle wins over the clip body on either side of a boundary.
        for (int i = 0; i < n; ++i)
            if (std::abs (p.x - xOf (starts[(size_t) i + 1])) <= 5 && xOf (starts[(size_t) i + 1]) - xOf (starts[(size_t) i]) > 8)
            {
                h.clip = i;
                h.part = Part::clipEdge;
                return h;
            }
    }

    for (int i = 0; i < n; ++i)
        if (beat >= starts[(size_t) i] && beat < starts[(size_t) i + 1])
        {
            h.clip = i;
            h.part = Part::clip;
            return h;
        }

    if (r.lane < 0 && beat >= starts.back() && beat < starts.back() + d.patternBeats (d.currentPattern()))
    {
        h.part = Part::ghost;
        return h;
    }
    h.part = Part::empty;
    return h;
}

//==============================================================================
// Editing
void TimelineView::edit (Device& d, const std::function<void (std::vector<Clip>&)>& change)
{
    auto clips = d.track.getClips();
    change (clips);
    d.track.setClips (clips);
    repaint();
}

void TimelineView::appendCurrent (Device& d)
{
    if (d.track.size() >= timeline::kMaxClips)
        return;
    const int p = d.currentPattern();
    edit (d, [p] (auto& clips) { clips.push_back (Clip (p, 1)); });
    selDevice = &d;
    selClip = d.track.size() - 1;
}

void TimelineView::selectOnDevice (Device& d, int pattern)
{
    // Show the clip's pattern in the device panel. While playing the timeline decides.
    if (pattern >= 0 && ! d.isPlaying.load())
        d.followTimeline (pattern);
}

void TimelineView::setValueFromMouse (const Row& r, int clip, int y)
{
    const auto& param = r.device->getParams()[(size_t) r.lane];
    const int top = rowTop (r) + 3;
    const float n = 1.0f - (float) (y - top) / (float) juce::jmax (1, r.h - 7);
    const float v = param.fromNormal (n);
    edit (*r.device, [clip, lane = r.lane, v] (auto& clips)
    {
        if (clip >= 0 && clip < (int) clips.size())
            clips[(size_t) clip].values[(size_t) lane] = v;
    });
}

void TimelineView::showPatternMenu (Device& d, int clip)
{
    juce::PopupMenu m;
    const auto clips = d.track.getClips();
    const int current = clip >= 0 && clip < (int) clips.size() ? clips[(size_t) clip].pattern : -2;
    juce::Component::SafePointer<TimelineView> self (this);
    Device* dev = &d;
    auto set = [self, dev, clip] (int p)
    {
        if (self == nullptr) return;
        for (auto* alive : self->proc.getDevices())
            if (alive == dev)
            {
                self->edit (*dev, [clip, p] (auto& c) { if (clip >= 0 && clip < (int) c.size()) c[(size_t) clip].pattern = p; });
                self->selectOnDevice (*dev, p);
            }
    };
    for (int bank = 0; bank < d.numPatterns() / 8; ++bank)
    {
        juce::PopupMenu sub;
        for (int i = 0; i < 8; ++i)
        {
            const int p = bank * 8 + i;
            sub.addItem (timeline::patternName (p), true, p == current, [set, p] { set (p); });
        }
        m.addSubMenu (juce::String ("Bank ") + juce::String::charToString ((juce::juce_wchar) ('A' + bank)), sub, true,
                      nullptr, current >= bank * 8 && current < bank * 8 + 8);
    }
    m.addSeparator();
    m.addItem ("Rest (one bar of silence per repeat)", true, current == timeline::kRest, [set] { set (timeline::kRest); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

void TimelineView::showClipMenu (Device& d, int clip)
{
    const auto clips = d.track.getClips();
    if (clip < 0 || clip >= (int) clips.size())
        return;
    const auto c = clips[(size_t) clip];

    juce::Component::SafePointer<TimelineView> self (this);
    Device* dev = &d;
    auto apply = [self, dev] (std::function<void (std::vector<Clip>&)> change)
    {
        if (self == nullptr) return;
        for (auto* alive : self->proc.getDevices())
            if (alive == dev)
                self->edit (*dev, change);
    };

    juce::PopupMenu m;
    m.addSectionHeader ("Clip " + juce::String (clip + 1) + ":  " + clipLabel (c));
    m.addItem (utf8 ("Change pattern\xe2\x80\xa6"), [self, dev, clip]
    {
        if (self == nullptr) return;
        for (auto* alive : self->proc.getDevices())
            if (alive == dev) self->showPatternMenu (*dev, clip);
    });

    juce::PopupMenu reps;
    for (int n : { 1, 2, 3, 4, 6, 8, 12, 16, 24, 32 })
        reps.addItem (utf8 ("\xc3\x97 ") + juce::String (n), true, c.repeats == n,
                      [apply, clip, n] { apply ([clip, n] (auto& cl) { cl[(size_t) clip].repeats = n; }); });
    m.addSubMenu ("Repeats", reps);
    m.addSeparator();
    m.addItem ("Duplicate", d.track.size() < timeline::kMaxClips,
               false, [apply, clip] { apply ([clip] (auto& cl) { cl.insert (cl.begin() + clip + 1, cl[(size_t) clip]); }); });
    const int cur = d.currentPattern();
    m.addItem ("Insert " + timeline::patternName (cur) + " before", d.track.size() < timeline::kMaxClips, false,
               [apply, clip, cur] { apply ([clip, cur] (auto& cl) { cl.insert (cl.begin() + clip, Clip (cur, 1)); }); });
    m.addItem ("Insert " + timeline::patternName (cur) + " after", d.track.size() < timeline::kMaxClips, false,
               [apply, clip, cur] { apply ([clip, cur] (auto& cl) { cl.insert (cl.begin() + clip + 1, Clip (cur, 1)); }); });
    m.addItem ("Clear values", true, false, [apply, clip] { apply ([clip] (auto& cl) { cl[(size_t) clip].values.fill (timeline::kUnset); }); });
    m.addSeparator();
    m.addItem ("Delete", [self, apply, clip]
    {
        apply ([clip] (auto& cl) { cl.erase (cl.begin() + clip); });
        if (self != nullptr) self->selClip = -1;
    });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

void TimelineView::showTrackMenu (Device& d)
{
    juce::Component::SafePointer<TimelineView> self (this);
    Device* dev = &d;
    auto alive = [self, dev]
    {
        if (self == nullptr) return false;
        for (auto* a : self->proc.getDevices())
            if (a == dev) return true;
        return false;
    };

    juce::PopupMenu m;
    m.addSectionHeader (d.name);
    m.addItem ("Add " + timeline::patternName (d.currentPattern()) + " at the end", [self, dev, alive]
    {
        if (alive()) self->appendCurrent (*dev);
    });
    m.addItem ("Clear track", d.track.size() > 0, false, [self, dev, alive]
    {
        if (alive()) { dev->track.setClips ({}); self->selClip = -1; self->repaint(); }
    });
    m.addSeparator();
    juce::PopupMenu lanes;
    const auto& params = d.getParams();
    for (int i = 0; i < (int) params.size(); ++i)
    {
        const bool shown = std::find (d.track.shownLanes.begin(), d.track.shownLanes.end(), i) != d.track.shownLanes.end();
        lanes.addItem (params[(size_t) i].name, true, shown, [self, dev, alive, i]
        {
            if (! alive()) return;
            auto& l = dev->track.shownLanes;
            auto it = std::find (l.begin(), l.end(), i);
            if (it != l.end()) l.erase (it);
            else               l.push_back (i);
            self->buildRows();
        });
    }
    m.addSubMenu ("Value lanes", lanes);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

void TimelineView::showAddLaneMenu (Device& d)
{
    juce::Component::SafePointer<TimelineView> self (this);
    Device* dev = &d;
    juce::PopupMenu m;
    m.addSectionHeader ("Show a value lane");
    const auto& params = d.getParams();
    for (int i = 0; i < (int) params.size(); ++i)
    {
        const bool shown = std::find (d.track.shownLanes.begin(), d.track.shownLanes.end(), i) != d.track.shownLanes.end();
        m.addItem (params[(size_t) i].name, ! shown, shown, [self, dev, i]
        {
            if (self == nullptr) return;
            for (auto* a : self->proc.getDevices())
                if (a == dev)
                {
                    dev->track.shownLanes.push_back (i);
                    self->buildRows();
                }
        });
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

void TimelineView::showLaneMenu (const Row& r, int clip)
{
    juce::Component::SafePointer<TimelineView> self (this);
    Device* dev = r.device;
    const int lane = r.lane;
    const auto& param = dev->getParams()[(size_t) lane];
    auto apply = [self, dev] (std::function<void (std::vector<Clip>&)> change)
    {
        if (self == nullptr) return;
        for (auto* a : self->proc.getDevices())
            if (a == dev) self->edit (*dev, change);
    };

    juce::PopupMenu m;
    m.addSectionHeader (param.name);
    if (clip >= 0)
    {
        const auto clips = dev->track.getClips();
        const float v = clip < (int) clips.size() ? clips[(size_t) clip].values[(size_t) lane] : timeline::kUnset;
        m.addItem ("Use the device's own value here", timeline::isSet (v), false,
                   [apply, clip, lane] { apply ([clip, lane] (auto& c) { if (clip < (int) c.size()) c[(size_t) clip].values[(size_t) lane] = timeline::kUnset; }); });
        m.addItem ("Same value in every clip", timeline::isSet (v), false,
                   [apply, lane, v] { apply ([lane, v] (auto& c) { for (auto& x : c) x.values[(size_t) lane] = v; }); });
    }
    m.addItem ("Clear the whole lane", [apply, lane] { apply ([lane] (auto& c) { for (auto& x : c) x.values[(size_t) lane] = timeline::kUnset; }); });
    m.addItem ("Hide lane", [self, dev, lane]
    {
        if (self == nullptr) return;
        for (auto* a : self->proc.getDevices())
            if (a == dev)
            {
                auto& l = dev->track.shownLanes;
                l.erase (std::remove (l.begin(), l.end(), lane), l.end());
                self->buildRows();
            }
    });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

void TimelineView::showRulerMenu()
{
    juce::Component::SafePointer<TimelineView> self (this);
    auto& p = proc;
    const auto song = p.currentSong();
    const double clickBeat = snap (beatAt (getMouseXYRelative().x), false);

    juce::PopupMenu m;
    juce::Component::SafePointer<TimelineView> me (this);
    m.addItem ("Play from here", [me, clickBeat] { if (me != nullptr) me->movePlayhead (clickBeat); });
    m.addItem ("Play from the start", [me] { if (me != nullptr) me->movePlayhead (0.0); });
    m.addSectionHeader ("Loop");
    m.addItem ("Loop on", true, song.loop, [&p] { p.timelineLoop = ! p.timelineLoop.load(); });
    juce::PopupMenu reps;
    reps.addItem (utf8 ("Forever (\xe2\x88\x9e)"), true, song.loopCount == 0, [&p] { p.loopCount = 0; });
    for (int n : { 2, 3, 4, 5, 6, 8, 12, 16 })
        reps.addItem (juce::String (n) + " times", true, song.loopCount == n, [&p, n] { p.loopCount = n; });
    m.addSubMenu ("Play the loop", reps);
    m.addItem ("Loop start here", clickBeat < song.loopEndBeats(), false, [&p, clickBeat, song]
    {
        p.loopEnd = song.loopEndBeats();
        p.loopStart = clickBeat;
    });
    m.addItem ("Loop end here", clickBeat > song.loopStart, false, [&p, clickBeat] { p.loopEnd = clickBeat; });
    m.addItem ("Loop the whole song", [&p] { p.loopStart = 0.0; p.loopEnd = -1.0; });
    m.addSectionHeader ("End");
    m.addItem ("End marker on", true, song.endOn, [&p] { p.endEnabled = ! p.endEnabled.load(); });
    m.addItem ("End here", clickBeat > 0.0, false, [&p, clickBeat] { p.endEnabled = true; p.endPosition = clickBeat; });
    m.addItem ("End at the end of the song", [&p] { p.endPosition = -1.0; });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                     [self] (int) { if (self != nullptr) self->repaint(); });
}

//==============================================================================
// Mouse and keys
void TimelineView::mouseMove (const juce::MouseEvent& e)
{
    const auto h = hitAt (e.getPosition());
    if (h.row != hover.row || h.part != hover.part || h.clip != hover.clip)
    {
        hover = h;
        repaint();
    }

    juce::String tip;
    auto cursor = juce::MouseCursor::NormalCursor;
    const bool isLane = h.row >= 0 && rows[(size_t) h.row].lane >= 0;
    switch (h.part)
    {
        case Part::clipEdge:    cursor = juce::MouseCursor::LeftRightResizeCursor; tip = "Drag to change how many times the pattern repeats"; break;
        case Part::clip:
            if (isLane) { cursor = juce::MouseCursor::UpDownResizeCursor; tip = "Drag up / down to set the value for this clip. Right-click: clear"; }
            else        { cursor = juce::MouseCursor::DraggingHandCursor; tip = "Click: select. Drag: move. Double-click: pattern. Right-click: more"; }
            break;
        case Part::ghost:       cursor = juce::MouseCursor::PointingHandCursor; tip = "Add the device's current pattern at the end"; break;
        case Part::headerAdd:   cursor = juce::MouseCursor::PointingHandCursor; tip = "Show a value lane (volume, gate, velocity ...)"; break;
        case Part::headerClose: cursor = juce::MouseCursor::PointingHandCursor; tip = "Hide this lane (its values are kept)"; break;
        case Part::header:      tip = "Right-click for track options"; break;
        case Part::headerCheck: cursor = juce::MouseCursor::PointingHandCursor; tip = "Include this track in the MIDI export"; break;
        case Part::loopStart:   cursor = juce::MouseCursor::LeftRightResizeCursor; tip = "Loop start: drag to move (snaps to bars, Shift: beats). Double-click: bar 1"; break;
        case Part::loopEnd:     cursor = juce::MouseCursor::LeftRightResizeCursor; tip = "Loop end: drag to move (snaps to bars, Shift: beats). Double-click: end of the song"; break;
        case Part::loopBand:    cursor = juce::MouseCursor::DraggingHandCursor; tip = "Drag to move the loop. Right-click for loop options"; break;
        case Part::endMarker:   cursor = juce::MouseCursor::LeftRightResizeCursor; tip = "End of the song: silent from here. Drag to move. Double-click: end of the song"; break;
        case Part::ruler:       cursor = juce::MouseCursor::PointingHandCursor;
                                tip = "Click or drag to move the playhead: play starts there, or jumps there while playing "
                                      "(snaps to bars, Shift: beats). Double-click: back to bar 1. Right-click: loop and end options"; break;
        case Part::none: case Part::empty: break;
    }
    setMouseCursor (cursor);
    if (getTooltip() != tip)
        setTooltip (tip);
}

void TimelineView::mouseExit (const juce::MouseEvent&)
{
    hover = {};
    repaint();
}

void TimelineView::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    const auto h = hitAt (e.getPosition());
    drag = Drag::none;
    dragMoved = false;

    if (h.part == Part::ruler || h.part == Part::loopStart || h.part == Part::loopEnd
         || h.part == Part::loopBand || h.part == Part::endMarker)
    {
        if (e.mods.isPopupMenu())
        {
            showRulerMenu();
            return;
        }
        if (h.part == Part::ruler)
        {
            drag = Drag::playhead;
            dragCue = snap (beatAt (e.x), e.mods.isShiftDown());
            if (! proc.transportPlaying.load())
                proc.cuePosition = dragCue;
            repaint();
        }
        else
        {
            const auto song = proc.currentSong();
            drag = Drag::marker;
            dragMarker = h.part;
            dragLoopStart = song.loopStart;
            dragLoopEnd = song.loopEndBeats();
            dragBeat = beatAt (e.x);
            repaint();
        }
        return;
    }
    if (h.row < 0)
        return;

    const auto& r = rows[(size_t) h.row];
    auto& d = *r.device;

    if (h.part == Part::headerCheck)
    {
        if (exported (d)) exportOff.push_back (&d);
        else              exportOff.erase (std::remove (exportOff.begin(), exportOff.end(), &d), exportOff.end());
        repaint();
        if (onExportChanged) onExportChanged();
        return;
    }

    if (e.mods.isPopupMenu())
    {
        if (h.part == Part::header || h.part == Part::headerAdd)  showTrackMenu (d);
        else if (r.lane >= 0 && h.part != Part::headerClose)      showLaneMenu (r, h.part == Part::clip ? h.clip : -1);
        else if (h.part == Part::clip || h.part == Part::clipEdge)
        {
            selDevice = &d;
            selClip = h.clip;
            repaint();
            showClipMenu (d, h.clip);
        }
        return;
    }

    switch (h.part)
    {
        case Part::headerAdd:   showAddLaneMenu (d); return;
        case Part::headerClose:
        {
            auto& l = d.track.shownLanes;
            l.erase (std::remove (l.begin(), l.end(), r.lane), l.end());
            buildRows();
            return;
        }
        case Part::ghost:       appendCurrent (d); return;
        case Part::clipEdge:
            selDevice = &d;
            selClip = h.clip;
            drag = Drag::resize;
            break;
        case Part::clip:
            if (r.lane >= 0)
            {
                const auto& param = d.getParams()[(size_t) r.lane];
                if (param.toggle)
                {
                    const auto clips = d.track.getClips();
                    const float v = clips[(size_t) h.clip].values[(size_t) r.lane];
                    const float next = timeline::isSet (v) && v >= 0.5f ? 0.0f : 1.0f;
                    edit (d, [clip = h.clip, lane = r.lane, next] (auto& c) { c[(size_t) clip].values[(size_t) lane] = next; });
                    return;
                }
                drag = Drag::value;
                setValueFromMouse (r, h.clip, e.y);
            }
            else
            {
                selDevice = &d;
                selClip = h.clip;
                drag = Drag::move;
                dragTarget = -1;
                selectOnDevice (d, d.track.patternOf (h.clip));
            }
            break;
        case Part::header: case Part::headerCheck:
        case Part::none:
        case Part::ruler:
        case Part::loopStart:
        case Part::loopEnd:
        case Part::loopBand:
        case Part::endMarker:
        case Part::empty:
            selClip = -1;
            break;
    }
    dragRow = h.row;
    dragClip = h.clip;
    repaint();
}

double TimelineView::snap (double beat, bool fine) const
{
    const double unit = fine ? 1.0 : bar();
    return juce::jmax (0.0, std::round (beat / unit) * unit);
}

void TimelineView::movePlayhead (double beat)
{
    beat = juce::jmax (0.0, beat);
    proc.cuePosition = beat;
    if (proc.transportPlaying.load())
        proc.seekRequest = beat;
    repaint();
}

void TimelineView::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::playhead)
    {
        dragCue = snap (beatAt (e.x), e.mods.isShiftDown());
        if (! proc.transportPlaying.load())
            proc.cuePosition = dragCue;
        repaint();
        return;
    }
    if (drag == Drag::marker)
    {
        const bool fine = e.mods.isShiftDown();
        const double unit = fine ? 1.0 : bar();
        const double beat = snap (beatAt (e.x), fine);
        switch (dragMarker)
        {
            case Part::loopStart:
                proc.loopStart = juce::jmin (beat, dragLoopEnd - unit);
                proc.loopEnd = dragLoopEnd;                       // fixed from now on
                break;
            case Part::loopEnd:
                proc.loopStart = dragLoopStart;
                proc.loopEnd = juce::jmax (beat, dragLoopStart + unit);
                break;
            case Part::loopBand:
            {
                const double shift = juce::jmax (-dragLoopStart, snap (beatAt (e.x) - dragBeat, fine));
                proc.loopStart = dragLoopStart + shift;
                proc.loopEnd = dragLoopEnd + shift;
                break;
            }
            case Part::endMarker:
                proc.endPosition = juce::jmax (unit, beat);
                break;
            case Part::none: case Part::header: case Part::headerAdd: case Part::headerClose: case Part::headerCheck: case Part::ruler:
            case Part::clip: case Part::clipEdge: case Part::ghost: case Part::empty:
                break;
        }
        repaint();
        if (onScrollChanged) onScrollChanged();
        return;
    }

    if (drag == Drag::none || dragRow < 0 || dragRow >= (int) rows.size())
        return;
    const auto& r = rows[(size_t) dragRow];
    auto& d = *r.device;
    if (dragClip < 0 || dragClip >= d.track.size())
        return;

    if (drag == Drag::value)
    {
        setValueFromMouse (r, dragClip, e.y);
        return;
    }

    const auto starts = clipStarts (d);
    const double beat = beatAt (e.x);

    if (drag == Drag::resize)
    {
        const double one = (starts[(size_t) dragClip + 1] - starts[(size_t) dragClip]) / d.track.repeatsOf (dragClip);
        const int reps = juce::jlimit (1, timeline::kMaxRepeats, (int) std::round ((beat - starts[(size_t) dragClip]) / one));
        if (reps != d.track.repeatsOf (dragClip))
            edit (d, [clip = dragClip, reps] (auto& c) { c[(size_t) clip].repeats = reps; });
        return;
    }

    // Move: find the gap nearest to the mouse
    if (e.getDistanceFromDragStart() > 4)
        dragMoved = true;
    const int n = (int) starts.size() - 1;
    int target = n;
    for (int i = 0; i < n; ++i)
        if (beat < (starts[(size_t) i] + starts[(size_t) i + 1]) * 0.5) { target = i; break; }
    dragTarget = target;
    repaint();
}

void TimelineView::mouseUp (const juce::MouseEvent&)
{
    if (drag == Drag::playhead)
        movePlayhead (dragCue);   // while playing: jump on release, not on every drag step
    if (drag == Drag::move && dragMoved && dragRow >= 0 && dragRow < (int) rows.size())
    {
        auto& d = *rows[(size_t) dragRow].device;
        const int from = dragClip, to = dragTarget;
        if (from >= 0 && from < d.track.size() && to >= 0 && to != from && to != from + 1)
        {
            edit (d, [from, to] (auto& c)
            {
                const auto moved = c[(size_t) from];
                c.erase (c.begin() + from);
                c.insert (c.begin() + (to > from ? to - 1 : to), moved);
            });
            selClip = to > from ? to - 1 : to;
        }
    }
    drag = Drag::none;
    dragMarker = Part::none;
    dragMoved = false;
    repaint();
}

void TimelineView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto h = hitAt (e.getPosition());
    switch (h.part)
    {
        case Part::loopStart: proc.loopStart = 0.0;   repaint(); return;
        case Part::loopEnd:   proc.loopEnd = -1.0;    repaint(); return;   // follows the song end again
        case Part::endMarker: proc.endPosition = -1.0; repaint(); return;
        case Part::ruler:     movePlayhead (0.0);      return;
        case Part::none: case Part::header: case Part::headerAdd: case Part::headerClose: case Part::headerCheck:
        case Part::loopBand: case Part::clip: case Part::clipEdge: case Part::ghost: case Part::empty:
            break;
    }
    if (h.row < 0)
        return;
    const auto& r = rows[(size_t) h.row];
    if (r.lane < 0 && h.part == Part::clip)
        showPatternMenu (*r.device, h.clip);
    else if (r.lane >= 0 && h.part == Part::clip)
        edit (*r.device, [clip = h.clip, lane = r.lane] (auto& c) { c[(size_t) clip].values[(size_t) lane] = timeline::kUnset; });
    else if (r.lane < 0 && h.part == Part::empty)
        appendCurrent (*r.device);
}

void TimelineView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        setZoom (proc.timelineZoom * (w.deltaY > 0 ? 1.15f : 1.0f / 1.15f), e.x);
        return;
    }
    const float dx = e.mods.isShiftDown() ? w.deltaY : w.deltaX;
    const float dy = e.mods.isShiftDown() ? 0.0f : w.deltaY;
    setScroll (scrollX - (int) (dx * 400.0f), scrollY - (int) (dy * 300.0f));
}

bool TimelineView::keyPressed (const juce::KeyPress& k)
{
    if (selDevice == nullptr || selClip < 0 || selClip >= selDevice->track.size())
        return false;
    auto& d = *selDevice;
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey)
    {
        edit (d, [clip = selClip] (auto& c) { c.erase (c.begin() + clip); });
        selClip = juce::jmin (selClip, d.track.size() - 1);
        return true;
    }
    if (k == juce::KeyPress ('d', juce::ModifierKeys::commandModifier, 0) && d.track.size() < timeline::kMaxClips)
    {
        edit (d, [clip = selClip] (auto& c) { c.insert (c.begin() + clip + 1, c[(size_t) clip]); });
        ++selClip;
        return true;
    }
    if (k == juce::KeyPress::leftKey)  { selClip = juce::jmax (0, selClip - 1); repaint(); return true; }
    if (k == juce::KeyPress::rightKey) { selClip = juce::jmin (d.track.size() - 1, selClip + 1); repaint(); return true; }
    return false;
}

//==============================================================================
TimelinePanel::TimelinePanel (SuperPatternProcessor& p) : proc (p), view (p)
{
    addAndMakeVisible (view);
    view.onScrollChanged = [this] { updateScrollBars(); };

    for (auto* sb : { &hbar, &vbar })
    {
        sb->addListener (this);
        sb->setAutoHide (false);
        addAndMakeVisible (*sb);
    }

    loopBtn.setClickingTogglesState (true);
    loopBtn.setColour (juce::TextButton::buttonOnColourId, col::accent.withAlpha (0.8f));
    loopBtn.setTooltip ("Loop between the loop markers in the ruler (drag them). Off: the song plays straight through.");
    loopBtn.onClick = [this] { proc.timelineLoop = loopBtn.getToggleState(); };
    addAndMakeVisible (loopBtn);

    repeatSlider.setSliderStyle (juce::Slider::IncDecButtons);
    repeatSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 40, 22);
    repeatSlider.setRange (0, 99, 1);
    repeatSlider.setColour (juce::Slider::textBoxBackgroundColourId, col::panelHi);
    repeatSlider.setColour (juce::Slider::textBoxTextColourId, col::text);
    repeatSlider.setColour (juce::Slider::textBoxOutlineColourId, col::panelHi);
    repeatSlider.textFromValueFunction = [] (double v) { return v < 0.5 ? utf8 ("\xe2\x88\x9e") : utf8 ("\xc3\x97") + juce::String ((int) v); };
    repeatSlider.valueFromTextFunction = [] (const juce::String& t)
    {
        const auto digits = t.retainCharacters ("0123456789");
        return digits.isEmpty() ? 0.0 : (double) juce::jlimit (0, 99, digits.getIntValue());
    };
    repeatSlider.setTooltip (utf8 ("How many times the loop plays. Then the song goes on past the loop end. "
                                   "\xe2\x88\x9e = forever. Double-click to type a number (0 = forever)."));
    repeatSlider.onValueChange = [this] { proc.loopCount = (int) repeatSlider.getValue(); };
    addAndMakeVisible (repeatSlider);

    hostBtn.setClickingTogglesState (true);
    hostBtn.setColour (juce::TextButton::buttonOnColourId, col::warm.withAlpha (0.75f));
    hostBtn.setTooltip ("Fit the loop to the host: when the host plays a loop (cycle) range, the loop plays as many times "
                        "as fit before the host loops back (at most REPEAT). Hosts don't report the song length, and "
                        "MIDI clock reports nothing, so without a host loop range the song plays as set. Off: ignore the host.");
    hostBtn.onClick = [this] { proc.fitToHost = hostBtn.getToggleState(); };
    addAndMakeVisible (hostBtn);

    endBtn.setClickingTogglesState (true);
    endBtn.setColour (juce::TextButton::buttonOnColourId, col::bypass);
    endBtn.setTooltip ("End marker: the song stops (silence) when it gets there. Drag the red flag in the ruler. "
                       "Off: after the song every track keeps playing its last clip.");
    endBtn.onClick = [this] { proc.endEnabled = endBtn.getToggleState(); };
    addAndMakeVisible (endBtn);

    followBtn.setClickingTogglesState (true);
    followBtn.setToggleState (true, juce::dontSendNotification);
    followBtn.setColour (juce::TextButton::buttonOnColourId, col::accent.withAlpha (0.8f));
    followBtn.setTooltip ("Scroll with the playhead");
    followBtn.onClick = [this] { view.followPlayhead = followBtn.getToggleState(); };
    addAndMakeVisible (followBtn);

    zoomOutBtn.setButtonText (utf8 ("\xe2\x88\x92"));
    zoomInBtn.setButtonText ("+");
    zoomOutBtn.setTooltip ("Zoom out (Cmd / Ctrl + mouse wheel)");
    zoomInBtn.setTooltip ("Zoom in (Cmd / Ctrl + mouse wheel)");
    fitBtn.setTooltip ("Show the whole song");
    zoomOutBtn.onClick = [this] { view.setZoom (view.getZoom() / 1.4f, TimelineView::headerWidth); };
    zoomInBtn.onClick  = [this] { view.setZoom (view.getZoom() * 1.4f, TimelineView::headerWidth); };
    fitBtn.onClick     = [this] { view.zoomToFit(); };
    for (auto* b : { &zoomOutBtn, &zoomInBtn, &fitBtn })
        addAndMakeVisible (*b);

    // MIDI export
    exportBtn.setClickingTogglesState (true);
    exportBtn.setColour (juce::TextButton::buttonOnColourId, col::warm.withAlpha (0.8f));
    exportBtn.setTooltip ("Export the song as MIDI: tick the tracks, then drag the file out or save it");
    exportBtn.onClick = [this] { view.setExportMode (exportBtn.getToggleState()); };
    addAndMakeVisible (exportBtn);

    for (auto* b : { &oneFileBtn, &perTrackBtn })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (4711);
        b->setColour (juce::TextButton::buttonOnColourId, col::soft);
        addChildComponent (*b);
    }
    oneFileBtn.setConnectedEdges (juce::Button::ConnectedOnRight);
    perTrackBtn.setConnectedEdges (juce::Button::ConnectedOnLeft);
    oneFileBtn.setToggleState (true, juce::dontSendNotification);
    oneFileBtn.setTooltip ("One MIDI file with a track per device");
    perTrackBtn.setTooltip ("A MIDI file per device, named after it");
    oneFileBtn.onClick  = [this] { exportOneFile = oneFileBtn.getToggleState(); updateExportControls(); };
    perTrackBtn.onClick = [this] { exportOneFile = ! perTrackBtn.getToggleState(); updateExportControls(); };

    dragArea.makeFiles = [this]
    {
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("SuperPattern MIDI");
        folder.deleteRecursively();
        return writeExport (exportOneFile ? folder.getChildFile (exportFileName()) : folder);
    };
    addChildComponent (dragArea);

    saveBtn.setButtonText (utf8 ("SAVE\xe2\x80\xa6"));
    saveBtn.onClick = [this] { saveExport(); };
    addChildComponent (saveBtn);

    view.onExportChanged = [this] { updateExportControls(); resized(); };
    updateExportControls();

    infoLbl.setJustificationType (juce::Justification::centredRight);
    infoLbl.setFont (juce::FontOptions (12.0f));
    infoLbl.setColour (juce::Label::textColourId, col::dim);
    addAndMakeVisible (infoLbl);
}

//==============================================================================
// MIDI export
void SongDragArea::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = isEnabled();
    g.setColour (col::panelHi);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour ((on ? col::warm : col::dim).withAlpha (0.7f));
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
    g.setColour (on ? col::text : col::dim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("DRAG", getLocalBounds(), juce::Justification::centred);
}

void SongDragArea::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6 || ! makeFiles)
        return;
    dragging = true;
    const auto files = makeFiles();
    if (! files.isEmpty())
        juce::DragAndDropContainer::performExternalDragDropOfFiles (files, false, this);
}

juce::String TimelinePanel::exportFileName() const
{
    auto name = proc.getProjectFile().getFileNameWithoutExtension();
    if (name.isEmpty())
        name = "SuperPattern song";
    return juce::File::createLegalFileName (name) + ".mid";
}

juce::StringArray TimelinePanel::writeExport (const juce::File& where) const
{
    juce::StringArray paths;
    const auto devices = view.exportDevices();
    if (devices.empty())
        return paths;
    const auto settings = proc.songExportSettings();
    if (exportOneFile)
    {
        if (songexport::writeOneFile (devices, settings, where))
            paths.add (where.getFullPathName());
    }
    else
    {
        for (const auto& f : songexport::writeSeparateFiles (devices, settings, where))
            paths.add (f.getFullPathName());
    }
    return paths;
}

void TimelinePanel::saveExport()
{
    juce::Component::SafePointer<TimelinePanel> self (this);
    const auto music = juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    if (exportOneFile)
    {
        chooser = std::make_unique<juce::FileChooser> ("Export the song as MIDI", music.getChildFile (exportFileName()), "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
                              [self] (const juce::FileChooser& fc)
                              {
                                  const auto f = fc.getResult();
                                  if (self != nullptr && f != juce::File())
                                      self->writeExport (f.withFileExtension ("mid"));
                              });
    }
    else
    {
        chooser = std::make_unique<juce::FileChooser> ("Choose a folder for the MIDI files (one per track; files with the same names are replaced)", music);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [self] (const juce::FileChooser& fc)
                              {
                                  const auto f = fc.getResult();
                                  if (self != nullptr && f.isDirectory())
                                      self->writeExport (f);
                              });
    }
}

void TimelinePanel::updateExportControls()
{
    const bool on = view.isExportMode();
    exportBtn.setToggleState (on, juce::dontSendNotification);
    for (juce::Component* c : { (juce::Component*) &oneFileBtn, (juce::Component*) &perTrackBtn, (juce::Component*) &dragArea, (juce::Component*) &saveBtn })
        c->setVisible (on);

    const int n = (int) view.exportDevices().size();
    dragArea.setEnabled (n > 0);
    saveBtn.setEnabled (n > 0);
    const auto what = exportOneFile ? juce::String ("one MIDI file") : juce::String (n) + (n == 1 ? " MIDI file" : " MIDI files");
    dragArea.setTooltip ("Drag " + what + " of the song out (onto a DAW track, the desktop ...)");
    saveBtn.setTooltip ("Save " + what + " of the song");
    dragArea.repaint();
}

void TimelinePanel::refresh()
{
    loopBtn.setToggleState (proc.timelineLoop.load(), juce::dontSendNotification);
    endBtn.setToggleState (proc.endEnabled.load(), juce::dontSendNotification);
    hostBtn.setToggleState (proc.fitToHost.load(), juce::dontSendNotification);
    {
        const auto song = proc.currentSong();
        const bool fitted = proc.fitToHost.load() && proc.hostLoopEnd.load() > 0.0 && song.looping();
        const auto text = fitted ? "HOST " + utf8 ("\xc3\x97") + juce::String (song.loopCount) : juce::String ("HOST");
        if (hostBtn.getButtonText() != text)
            hostBtn.setButtonText (text);
        // Lit while it fits the loop; faint while on but the host reports no loop range
        const auto on = col::warm.withAlpha (fitted ? 0.8f : 0.3f);
        if (hostBtn.findColour (juce::TextButton::buttonOnColourId) != on)
            hostBtn.setColour (juce::TextButton::buttonOnColourId, on);
    }
    if (! repeatSlider.isMouseButtonDown() && (int) repeatSlider.getValue() != proc.loopCount.load())
        repeatSlider.setValue (proc.loopCount.load(), juce::dontSendNotification);
    repeatSlider.setEnabled (proc.timelineLoop.load());
    view.refresh();

    const double bar = proc.barBeats();
    const double len = proc.songLength();
    auto bars = [] (double v) { return juce::String (v, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd ("."); };
    juce::String s = "Song: " + bars (len / bar) + " bars";
    const double pos = proc.songPosition.load();
    const int pass = proc.loopPass.load();
    if (pos >= 0.0 && proc.songEnded.load())
        s << utf8 ("   \xe2\x96\xa0 ended");
    else if (pos < 0.0 && proc.cuePosition.load() > 0.0)
    {
        const double cue = proc.cuePosition.load();
        s << utf8 ("   \xe2\x96\xb7 from bar ") << (int) (cue / bar) + 1 << "." << (int) std::fmod (cue, bar) + 1;
    }
    else if (pos >= 0.0)
    {
        const int passes = proc.currentSong().loopCount;
        if (pass > 0 && proc.timelineLoop.load())
            s << "   loop " << pass << (passes > 0 ? " / " + juce::String (passes) : juce::String());
        s << utf8 ("   \xe2\x96\xb6 bar ") << (int) (pos / bar) + 1 << "." << (int) std::fmod (pos, bar) + 1;
    }
    if (view.isExportMode())
    {
        const auto settings = proc.songExportSettings();
        const int n = (int) view.exportDevices().size();
        s = "Export: " + juce::String (n) + " of " + juce::String (view.numTracks()) + " tracks, "
            + bars (songexport::lengthBeats (settings.song) / bar) + " bars";
        if (proc.timelineLoop.load() && proc.currentSong().looping() && proc.currentSong().loopCount == 0)
            s << utf8 (" (\xe2\x88\x9e loop: once)");
    }
    infoLbl.setText (s, juce::dontSendNotification);
}

void TimelinePanel::paint (juce::Graphics& g)
{
    g.fillAll (col::toolbar);

    // Grip
    g.setColour (col::panelHi);
    g.fillRect (0, 0, getWidth(), 1);
    g.setColour (draggingGrip ? col::accent : col::dim.withAlpha (0.7f));
    const int cx = getWidth() / 2;
    for (int i = 0; i < 2; ++i)
        g.fillRoundedRectangle ((float) cx - 22.0f, 2.5f + (float) i * 3.0f, 44.0f, 1.5f, 0.75f);

    g.setColour (col::text);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("TIMELINE", 14, gripHeight, 100, barHeight, juce::Justification::centredLeft);
    group::paint (g, groups);
}

void TimelinePanel::resized()
{
    auto r = getLocalBounds().withTrimmedTop (gripHeight);
    auto bar = r.removeFromTop (barHeight).reduced (8, 0).withTrimmedTop (2).withTrimmedBottom (5);
    bar.removeFromLeft (100);
    groups.clear();

    auto loop = group::take (bar, 54 + 4 + 92 + 4 + 78, "LOOP", groups);
    loopBtn.setBounds (loop.removeFromLeft (54));
    loop.removeFromLeft (4);
    repeatSlider.setBounds (loop.removeFromLeft (92));
    loop.removeFromLeft (4);
    hostBtn.setBounds (loop);

    endBtn.setBounds (group::take (bar, 50, "SONG", groups));

    auto viewBox = group::take (bar, 66 + 6 + 26 + 2 + 26 + 4 + 40, "VIEW", groups);
    followBtn.setBounds (viewBox.removeFromLeft (66));
    viewBox.removeFromLeft (6);
    zoomOutBtn.setBounds (viewBox.removeFromLeft (26));
    viewBox.removeFromLeft (2);
    zoomInBtn.setBounds (viewBox.removeFromLeft (26));
    viewBox.removeFromLeft (4);
    fitBtn.setBounds (viewBox);

    const bool exporting = view.isExportMode();
    auto ex = group::take (bar, exporting ? 66 + 6 + 70 + 78 + 6 + 62 + 4 + 62 : 66, "MIDI EXPORT", groups);
    exportBtn.setBounds (ex.removeFromLeft (66));
    if (exporting)
    {
        ex.removeFromLeft (6);
        oneFileBtn.setBounds (ex.removeFromLeft (70));
        perTrackBtn.setBounds (ex.removeFromLeft (78));
        ex.removeFromLeft (6);
        dragArea.setBounds (ex.removeFromLeft (62));
        ex.removeFromLeft (4);
        saveBtn.setBounds (ex.removeFromLeft (62));
    }

    infoLbl.setBounds (bar.withTrimmedTop (group::titleHeight));

    const int sb = 10;
    hbar.setBounds (r.getX() + TimelineView::headerWidth, r.getBottom() - sb, r.getWidth() - TimelineView::headerWidth - sb, sb);
    vbar.setBounds (r.getRight() - sb, r.getY() + TimelineView::rulerHeight, sb, r.getHeight() - TimelineView::rulerHeight - sb);
    view.setBounds (r.withTrimmedRight (sb).withTrimmedBottom (sb));
    updateScrollBars();
}

void TimelinePanel::updateScrollBars()
{
    view.syncWithRack();    // shown again after devices were removed: drop them first
    const int gridW = view.getWidth() - TimelineView::headerWidth;
    const int gridH = view.getHeight() - TimelineView::rulerHeight;
    hbar.setRangeLimits (0.0, juce::jmax (gridW, view.getContentWidth()), juce::dontSendNotification);
    hbar.setCurrentRange (view.getScrollX(), gridW, juce::dontSendNotification);
    vbar.setRangeLimits (0.0, juce::jmax (gridH, view.getContentHeight()), juce::dontSendNotification);
    vbar.setCurrentRange (view.getScrollY(), gridH, juce::dontSendNotification);
}

void TimelinePanel::scrollBarMoved (juce::ScrollBar* sb, double start)
{
    if (sb == &hbar) view.setScroll ((int) start, view.getScrollY());
    else             view.setScroll (view.getScrollX(), (int) start);
}

void TimelinePanel::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (e.y < gripHeight ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
}

void TimelinePanel::mouseDown (const juce::MouseEvent& e)
{
    draggingGrip = e.y < gripHeight;
    dragStartHeight = getHeight();
    dragStartScreenY = e.getScreenY();
    repaint();
}

void TimelinePanel::mouseDrag (const juce::MouseEvent& e)
{
    // Screen coordinates: the panel itself moves while it is resized.
    if (draggingGrip && onHeightDragged)
        onHeightDragged (dragStartHeight - (e.getScreenY() - dragStartScreenY));
}

void TimelinePanel::mouseUp (const juce::MouseEvent&)
{
    draggingGrip = false;
    repaint();
}
} // namespace sp::ui
