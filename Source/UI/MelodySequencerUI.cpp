#include "MelodySequencerUI.h"

namespace sp::ui
{
using namespace melody;

static PatternData patternClipboard;     // shared by all melody sequencers
static bool patternClipboardValid = false;
static int  harmonyClipboard[kMaxBars] {};
static bool harmonyClipboardValid = false;

static int wrapInt (int v, int m) { return m <= 0 ? 0 : ((v % m) + m) % m; }

static int stepsPerBarOf (const Pattern& p)
{
    return kStepsPerBar[juce::jlimit (0, kNumResolutions - 1, p.resolution.load())];
}

//==============================================================================
// RhythmRing
void RhythmRing::paint (juce::Graphics& g)
{
    const auto d = seq.snapshot (seq.selectedPattern.load());
    const int n = d.ring == 32 ? 32 : 16;
    const int playing = seq.currentRing.load();

    auto area = getLocalBounds().toFloat().reduced (2.0f);
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    const auto c = area.getCentre();
    const float outer = size * 0.5f;
    const float thick = size * 0.13f;
    const float gap = n == 32 ? 0.035f : 0.06f;

    for (int i = 0; i < n; ++i)
    {
        const float a0 = juce::MathConstants<float>::twoPi * (float) i / (float) n + gap;
        const float a1 = juce::MathConstants<float>::twoPi * (float) (i + 1) / (float) n - gap;
        const bool hit = MelodySequencer::isHit (d, i);
        const bool tie = MelodySequencer::isTie (d, i);
        const bool tied = tie && ! hit;          // a hit on the same step wins over the tie

        juce::Colour colour;
        float r, w;
        if (kind == Kind::Rhythm)
        {
            colour = hit ? col::melody : col::stepOff;
            r = hit ? outer - thick * 0.5f : outer - 3.0f;
            w = hit ? thick : 4.0f;
        }
        else
        {
            // Ties ring: pink = bend here, faded pink = overridden by a rhythm note, thin violet = rhythm note.
            colour = tied ? col::tie : tie ? col::tie.withAlpha (0.3f) : hit ? col::melody.withAlpha (0.6f) : col::stepOff;
            r = tie ? outer - thick * 0.5f : outer - 3.0f;
            w = tie ? thick : hit ? 6.0f : 4.0f;
        }
        if (i == playing)
            colour = (kind == Kind::Rhythm ? hit : tie) ? juce::Colours::white : col::dim;

        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r, r, 0.0f, a0, a1, true);
        g.setColour (colour);
        g.strokePath (arc, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

        // Ties also show as a thin mark on the rhythm ring.
        if (kind == Kind::Rhythm && tied)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / (float) n;
            juce::Point<float> p0 (c.x + (outer - thick - 4) * std::sin (a), c.y - (outer - thick - 4) * std::cos (a));
            juce::Point<float> p1 (c.x + (outer - thick - 10) * std::sin (a), c.y - (outer - thick - 10) * std::cos (a));
            g.setColour (col::tie);
            g.drawLine ({ p0, p1 }, 2.0f);
        }
    }

    const float inner = outer - thick - 12.0f;
    g.setColour (col::panelHi);
    g.fillEllipse (juce::Rectangle<float> (inner * 2, inner * 2).withCentre (c));

    const int value = kind == Kind::Rhythm ? juce::jlimit (0, n, d.hits) : juce::jlimit (0, n, d.ties);
    g.setColour (kind == Kind::Ties ? col::tie : col::text);
    g.setFont (juce::FontOptions (inner * 0.8f, juce::Font::bold));
    const auto text = kind == Kind::Ties && value == 0 ? juce::String ("OFF") : juce::String (value);
    g.drawText (text, juce::Rectangle<float> (inner * 2, inner).withCentre ({ c.x, c.y - inner * 0.12f }), juce::Justification::centred);
    g.setColour (col::dim);
    g.setFont (juce::FontOptions (10.0f));
    g.drawText (kind == Kind::Rhythm ? "of " + juce::String (n) : juce::String ("ties"),
                juce::Rectangle<float> (inner * 2, 12).withCentre ({ c.x, c.y + inner * 0.5f }), juce::Justification::centred);
}

void RhythmRing::setCount (int v)
{
    auto& p = pattern();
    if (kind == Kind::Rhythm)
        p.hits = juce::jlimit (0, p.ring.load(), v);
    else
        p.ties = juce::jlimit (0, p.ring.load(), v);
    repaint();
    if (onChange) onChange();
}

void RhythmRing::setRotation (int v)
{
    auto& p = pattern();
    if (kind == Kind::Rhythm) p.rotate = wrapInt (v, p.ring.load());
    else                      p.tieRotate = wrapInt (v, p.ring.load());
    repaint();
    if (onChange) onChange();
}

void RhythmRing::mouseDown (const juce::MouseEvent&)
{
    auto& p = pattern();
    startCount    = kind == Kind::Rhythm ? p.hits.load() : p.ties.load();
    startRotation = kind == Kind::Rhythm ? p.rotate.load() : p.tieRotate.load();
}

void RhythmRing::mouseDrag (const juce::MouseEvent& e)
{
    // Up/down changes the count, sideways turns the ring.
    const int dy = -e.getDistanceFromDragStartY();
    const int dx = e.getDistanceFromDragStartX();
    auto& p = pattern();
    const int count = startCount + dy / 8;
    const int rot   = startRotation + dx / 14;
    if (count != (kind == Kind::Rhythm ? p.hits.load() : p.ties.load())) setCount (count);
    if (rot != (kind == Kind::Rhythm ? p.rotate.load() : p.tieRotate.load()) && std::abs (dx) > 6) setRotation (rot);
}

void RhythmRing::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    wheelAccum += w.deltaY * (w.isReversed ? -1.0f : 1.0f) * 8.0f;
    const int steps = (int) wheelAccum;
    if (steps == 0) return;
    wheelAccum -= (float) steps;
    auto& p = pattern();
    setCount ((kind == Kind::Rhythm ? p.hits.load() : p.ties.load()) + steps);
}

void RhythmRing::mouseDoubleClick (const juce::MouseEvent&)
{
    setRotation (0);
}

//==============================================================================
// HarmonyStrip
juce::Rectangle<float> HarmonyStrip::blockBounds (int bar) const
{
    const int bars = juce::jmax (1, pattern().bars.load());
    const float w = (float) getWidth() / (float) bars;
    return { (float) bar * w + 2.0f, 1.0f, w - 4.0f, (float) getHeight() - 2.0f };
}

int HarmonyStrip::barAt (float x) const
{
    const int bars = juce::jmax (1, pattern().bars.load());
    return juce::jlimit (0, bars - 1, (int) (x / ((float) getWidth() / (float) bars)));
}

void HarmonyStrip::paint (juce::Graphics& g)
{
    auto& p = pattern();
    const int bars = juce::jmax (1, p.bars.load());
    const auto ton = seq.tonality();
    const int cur = seq.currentStep.load();
    const int playingBar = cur >= 0 ? cur / stepsPerBarOf (p) : -1;

    for (int b = 0; b < bars; ++b)
    {
        auto r = blockBounds (b);
        const int degree = p.chords[(size_t) b].load();
        const bool isDragged = moved && ! vertical && b == dragBar;
        const bool isDrop = moved && ! vertical && b == dropBar && dropBar != dragBar;

        g.setColour (isDrop ? col::melody.withAlpha (0.45f) : degree == 0 ? col::melodyLo.brighter (0.15f) : col::melodyLo);
        g.fillRoundedRectangle (r, 5.0f);
        if (b == playingBar || isDragged)
        {
            g.setColour (isDragged ? col::melody : juce::Colours::white.withAlpha (0.85f));
            g.drawRoundedRectangle (r.reduced (1.0f), 5.0f, 2.0f);
        }

        auto text = r.reduced (8.0f, 0.0f);
        g.setColour (col::text);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (MelodySequencer::chordName (ton, degree), text, juce::Justification::centredLeft);
        g.setColour (col::melody);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (MelodySequencer::romanName (ton, degree), text, juce::Justification::centredRight);
    }
}

void HarmonyStrip::preview (int degree)
{
    if (! proc.previewOnNoteChange.load() || seq.isPlaying.load()) return;
    const auto ton = seq.tonality();
    if (ton.mode >= kAtonal) return;
    for (int i : { 0, 2, 4 })
        proc.previewNote (seq.channel.load(), MelodySequencer::pitchOfPosition (ton, 7 + degree + i), 80);
}

void HarmonyStrip::mouseDown (const juce::MouseEvent& e)
{
    dragBar = barAt (e.position.x);
    dropBar = dragBar;
    startDegree = pattern().chords[(size_t) dragBar].load();
    moved = false;
}

void HarmonyStrip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragBar < 0) return;
    if (! moved)
    {
        if (e.getDistanceFromDragStart() < 5) return;
        moved = true;
        vertical = std::abs (e.getDistanceFromDragStartY()) > std::abs (e.getDistanceFromDragStartX());
    }

    if (vertical)
    {
        const int degree = wrapInt (startDegree - e.getDistanceFromDragStartY() / 12, 7);
        auto& slot = pattern().chords[(size_t) dragBar];
        if (slot.load() != degree)
        {
            slot = degree;
            preview (degree);
        }
    }
    else
        dropBar = barAt (e.position.x);
    repaint();
}

void HarmonyStrip::mouseUp (const juce::MouseEvent&)
{
    auto& p = pattern();
    if (dragBar >= 0 && ! moved)
    {
        // Click: pick a chord from the list.
        const auto ton = seq.tonality();
        const int bar = dragBar;
        juce::PopupMenu m;
        m.addSectionHeader ("Bar " + juce::String (bar + 1));
        for (int deg = 0; deg < 7; ++deg)
            m.addItem (MelodySequencer::romanName (ton, deg) + "   " + MelodySequencer::chordName (ton, deg), true,
                       p.chords[(size_t) bar].load() == deg,
                       [this, bar, deg] { pattern().chords[(size_t) bar] = deg; preview (deg); repaint(); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this)
                           .withTargetScreenArea (localAreaToGlobal (blockBounds (bar).toNearestInt())));
    }
    else if (moved && ! vertical && dropBar >= 0 && dropBar != dragBar)
    {
        // Drag and drop: swap the two chords.
        const int a = p.chords[(size_t) dragBar].load();
        p.chords[(size_t) dragBar] = p.chords[(size_t) dropBar].load();
        p.chords[(size_t) dropBar] = a;
    }
    dragBar = dropBar = -1;
    moved = false;
    repaint();
}

//==============================================================================
// PitchPad
juce::Rectangle<float> PitchPad::grid() const
{
    return getLocalBounds().toFloat().withTrimmedLeft (34.0f).reduced (0.0f, 2.0f);
}

void PitchPad::paint (juce::Graphics& g)
{
    const auto d = seq.snapshot (seq.selectedPattern.load());
    const auto ton = seq.tonality();
    const int len = MelodySequencer::loopSteps (d);
    const int spb = kStepsPerBar[juce::jlimit (0, kNumResolutions - 1, d.resolution)];
    const int positions = MelodySequencer::numPositions (ton);
    const bool atonal = ton.mode >= kAtonal;
    const auto r = grid();
    const float rowH = r.getHeight() / (float) positions;
    const float colW = r.getWidth() / (float) len;
    auto rowY = [&] (int pos) { return r.getBottom() - (float) (pos + 1) * rowH; };

    g.setColour (col::bg.brighter (0.03f));
    g.fillRoundedRectangle (r, 4.0f);

    // Rows: chord tones of each bar lit, roots darker (like guide lines).
    for (int b = 0; b * spb < len; ++b)
    {
        const int degree = d.chords[b % juce::jmax (1, d.bars)];
        const float x0 = r.getX() + (float) (b * spb) * colW;
        const float w = (float) spb * colW;
        for (int pos = 0; pos < positions; ++pos)
        {
            const bool root = atonal ? pos % 12 == 0 : pos % 7 == 0;
            if (! atonal && MelodySequencer::isChordTone (ton, degree, pos))
            {
                g.setColour (col::melodyLo.withAlpha (pos % 7 == degree ? 0.9f : 0.55f));
                g.fillRect (x0, rowY (pos) + 0.5f, w, rowH - 1.0f);
            }
            if (root)
            {
                g.setColour (col::stepOff);
                g.fillRect (x0, rowY (pos) + rowH - 1.0f, w, 1.0f);
            }
        }
    }

    // Beat and bar lines
    for (int k = 0; k <= len; k += juce::jmax (1, spb / 4))
    {
        g.setColour (k % spb == 0 ? col::dim.withAlpha (0.55f) : col::stepOff.withAlpha (0.6f));
        g.fillRect (r.getX() + (float) k * colW - 0.5f, r.getY(), 1.0f, r.getHeight());
    }

    // Note names of the roots on the left
    g.setFont (juce::FontOptions (10.0f));
    for (int pos = 0; pos < positions; pos += atonal ? 12 : 7)
    {
        g.setColour (col::dim);
        g.drawText (juce::MidiMessage::getMidiNoteName (MelodySequencer::pitchOfPosition (ton, pos), true, true, 3),
                    juce::Rectangle<float> (0, rowY (pos) - 4.0f, 30.0f, rowH + 8.0f), juce::Justification::centredRight);
    }

    // The drawn contour
    juce::Path line;
    bool open = false;
    for (int k = 0; k < len; ++k)
    {
        const float v = d.contour[k];
        if (v < 0.0f) { open = false; continue; }
        const float y = r.getBottom() - rowH * 0.5f - v * (r.getHeight() - rowH);
        const float x = r.getX() + (float) k * colW;
        if (! open) { line.startNewSubPath (x, y); open = true; }
        else          line.lineTo (x, y);
        line.lineTo (x + colW, y);
    }
    g.setColour (col::melody.withAlpha (0.35f));
    g.strokePath (line, juce::PathStrokeType (2.0f));

    // The notes that come out: a rhythm note (violet) is held through its ties, and at each
    // tie its pitch slides (pink) to the new note, like a finger gliding on a string.
    auto rowOf = [&] (int pitch)        // nearest row (a clamped bend can fall between rows)
    {
        int best = 0;
        for (int pos = 1; pos < positions; ++pos)
            if (std::abs (MelodySequencer::pitchOfPosition (ton, pos) - pitch)
                < std::abs (MelodySequencer::pitchOfPosition (ton, best) - pitch)) best = pos;
        return best;
    };
    const int range = juce::jlimit (1, 48, seq.bendRange.load());
    const double glide = seq.glide.load();
    const float radius = juce::jmin (3.0f, rowH * 0.4f);
    for (int k = 0; k < len; ++k)
    {
        const auto n = MelodySequencer::noteAt (d, ton, k, seq.gate.load(), 100, 0);
        if (n.pitch < 0) continue;

        const double end = k + n.lengthSteps;
        double segStart = k;
        int segPitch = n.pitch;
        auto drawSegment = [&] (double from, double to, int pitch, bool bent)
        {
            auto box = juce::Rectangle<float> (r.getX() + (float) from * colW, rowY (rowOf (pitch)),
                                               (float) (to - from) * colW, rowH).getIntersection (r).reduced (0.5f, 0.0f);
            g.setColour (bent ? col::tie : col::melody);
            g.fillRoundedRectangle (box, radius);
        };
        for (int j = k + 1; j < (int) std::ceil (end); ++j)
        {
            const auto bend = MelodySequencer::bendAt (d, ton, j);
            if (! bend.valid || bend.from == bend.to) continue;
            const int target = n.pitch + juce::jlimit (-range, range, bend.to);
            drawSegment (segStart, j, segPitch, segStart > k);

            // The slide itself
            const double glideEnd = j + juce::jmin (glide, bend.nextEventSteps * 0.9);
            const float y0 = rowY (rowOf (segPitch)) + rowH * 0.5f, y1 = rowY (rowOf (target)) + rowH * 0.5f;
            const float x0 = r.getX() + (float) j * colW, x1 = r.getX() + (float) glideEnd * colW;
            if (x0 < r.getRight())
            {
                g.setColour (col::tie);
                g.drawLine (x0, y0, juce::jmin (x1, r.getRight()), y1, juce::jmax (2.0f, rowH * 0.5f));
            }
            segStart = glideEnd;
            segPitch = target;
        }
        if (end > segStart)
            drawSegment (segStart, end, segPitch, segStart > k);
    }

    const int cur = seq.currentStep.load();
    if (cur >= 0 && cur < len)
    {
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRect (r.getX() + (float) cur * colW, r.getY(), juce::jmax (2.0f, colW), r.getHeight());
    }

    g.setColour (col::stepOff);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}

void PitchPad::drawTo (juce::Point<float> pt, bool erase)
{
    auto& p = pattern();
    const auto d = seq.snapshot (seq.selectedPattern.load());
    const auto ton = seq.tonality();
    const int len = MelodySequencer::loopSteps (d);
    const int positions = MelodySequencer::numPositions (ton);
    const auto r = grid();
    const float rowH = r.getHeight() / (float) positions;

    const int step = juce::jlimit (0, len - 1, (int) ((pt.x - r.getX()) / (r.getWidth() / (float) len)));
    float value = juce::jlimit (0.0f, 1.0f, (r.getBottom() - rowH * 0.5f - pt.y) / (r.getHeight() - rowH));
    if (erase) value = kRest;

    // Fill the steps between the last and this position so fast drags leave no holes.
    const int from = lastStep < 0 ? step : lastStep;
    const int lo = juce::jmin (from, step), hi = juce::jmax (from, step);
    for (int k = lo; k <= hi; ++k)
    {
        float v = value;
        if (! erase && lastStep >= 0 && hi > lo && lastValue >= 0.0f)
        {
            const float f = (float) (k - from) / (float) (step - from);
            v = lastValue + (value - lastValue) * f;
        }
        p.contour[(size_t) k] = v;
    }
    lastStep = step;
    lastValue = value;
    repaint();

    if (! erase && proc.previewOnNoteChange.load() && ! seq.isPlaying.load())
    {
        const int pitch = MelodySequencer::pitchAt (seq.snapshot (seq.selectedPattern.load()), ton, step);
        if (pitch >= 0 && pitch != lastPreview)
            proc.previewNote (seq.channel.load(), pitch, 90);
        lastPreview = pitch;
    }
}

void PitchPad::mouseDown (const juce::MouseEvent& e)
{
    lastStep = -1;
    lastPreview = -1;
    drawTo (e.position, e.mods.isAltDown() || e.mods.isPopupMenu());
}

void PitchPad::mouseDrag (const juce::MouseEvent& e)
{
    drawTo (e.position, e.mods.isAltDown() || e.mods.isPopupMenu());
}

//==============================================================================
// FileDragArea
void FileDragArea::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (col::panelHi);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (col::melody.withAlpha (0.6f));
    g.drawRoundedRectangle (r.reduced (1.0f), 4.0f, 1.0f);
    g.setColour (col::text);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("Drag MIDI", getLocalBounds(), juce::Justification::centred);
}

void FileDragArea::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6)
        return;
    dragging = true;
    const auto f = makeFile();
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

//==============================================================================
// Body
MelodySequencerBody::MelodySequencerBody (SuperPatternProcessor& p, MelodySequencer& d)
    : proc (p), seq (d),
      rhythmRing (d, RhythmRing::Kind::Rhythm), tiesRing (d, RhythmRing::Kind::Ties),
      harmony (p, d), pad (p, d),
      dragArea ([this]
      {
          const int pi = seq.selectedPattern.load();
          auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (fileName (pi));
          return seq.writeMidiFile (pi, proc.currentBpm.load(), f);
      })
{
    auto onLooks = [this] { refresh (blinkState); };

    muteBtn.setClickingTogglesState (true);
    muteBtn.setColour (juce::TextButton::buttonOnColourId, col::melody);
    muteBtn.setTooltip ("Pattern playback on/off (mutes the pattern, the sequencer keeps running)");
    muteBtn.onClick = [this] { seq.muted = ! muteBtn.getToggleState(); };
    addAndMakeVisible (muteBtn);

    styleLabel (patLbl, "PATTERN");   // the box title shows it
    for (int i = 0; i < kPerBank; ++i)
    {
        patternBtns[i].setButtonText (juce::String (i + 1));
        patternBtns[i].setColour (juce::TextButton::buttonOnColourId, col::melody);
        patternBtns[i].onClick = [this, i] { seq.requestPattern (bank * kPerBank + i); refresh (blinkState); };
        addAndMakeVisible (patternBtns[i]);
    }
    for (int i = 0; i < kBanks; ++i)
    {
        bankBtns[i].setButtonText (juce::String::charToString ((juce::juce_wchar) ('A' + i)));
        bankBtns[i].setColour (juce::TextButton::buttonOnColourId, col::warm);
        bankBtns[i].onClick = [this, i] { bank = i; refresh (blinkState); };
        addAndMakeVisible (bankBtns[i]);
    }
    bank = seq.selectedPattern.load() / kPerBank;

    // Rings
    rhythmRing.setTooltip ("Rhythm: drag up/down for more or fewer notes, sideways to turn the pattern. "
                           "Mouse wheel works too. Double-click: back to the start.");
    tiesRing.setTooltip ("Ties: drag up/down for more or fewer ties, sideways to move them. At a tie the "
                         "sounding note is held and bends to the melody's next pitch. A rhythm note on the same step wins.");
    rhythmRing.onChange = [this] { tiesRing.repaint(); pad.repaint(); };
    tiesRing.onChange   = [this] { rhythmRing.repaint(); pad.repaint(); };
    addAndMakeVisible (rhythmRing);
    addAndMakeVisible (tiesRing);
    styleLabel (rhythmLbl, "RHYTHM");  addAndMakeVisible (rhythmLbl);
    styleLabel (tiesLbl, "TIES");      addAndMakeVisible (tiesLbl);

    // Loop
    styleLabel (loopLbl, "BARS");      addAndMakeVisible (loopLbl);
    for (int i = 0; i < 4; ++i)
    {
        barBtns[i].setButtonText (juce::String (kBarChoices[i]));
        barBtns[i].setColour (juce::TextButton::buttonOnColourId, col::melody);
        barBtns[i].onClick = [this, i, onLooks] { pattern().bars = kBarChoices[i]; onLooks(); };
        addAndMakeVisible (barBtns[i]);
    }
    styleLabel (ringLbl, "RING");      addAndMakeVisible (ringLbl);
    for (int i = 0; i < 2; ++i)
    {
        const int size = i == 0 ? 16 : 32;
        ringBtns[i].setButtonText (juce::String (size));
        ringBtns[i].setColour (juce::TextButton::buttonOnColourId, col::melody);
        ringBtns[i].setTooltip (juce::String (size) + " steps in the rhythm ring");
        ringBtns[i].onClick = [this, size, onLooks]
        {
            auto& pt = pattern();
            const int old = pt.ring.load();
            if (old == size) return;
            pt.hits = juce::jlimit (0, size, pt.hits.load() * size / old);   // keep the density
            pt.ties = juce::jlimit (0, size, pt.ties.load() * size / old);
            pt.tieRotate = pt.tieRotate.load() % size;
            pt.rotate = pt.rotate.load() % size;
            pt.ring = size;
            onLooks();
        };
        addAndMakeVisible (ringBtns[i]);
    }
    styleLabel (resLbl, "STEP");       addAndMakeVisible (resLbl);
    for (int i = 0; i < kNumResolutions; ++i)
        resolutionBox.addItem (kResolutionNames[i], i + 1);
    resolutionBox.onChange = [this, onLooks] { pattern().resolution = resolutionBox.getSelectedId() - 1; onLooks(); };
    addAndMakeVisible (resolutionBox);

    // Tonality
    styleLabel (tonalityLbl, "TONALITY");
    tonalityLbl.setJustificationType (juce::Justification::centredLeft);
    for (int k = 0; k < 12; ++k)
        keyBox.addItem (juce::MidiMessage::getMidiNoteName (k, true, false, 3), k + 1);
    keyBox.onChange = [this, onLooks] { seq.key = keyBox.getSelectedId() - 1; octaveSlider.updateText(); onLooks(); };
    addAndMakeVisible (keyBox);
    styleLabel (keyLbl, "KEY");        addAndMakeVisible (keyLbl);

    octaveSlider.setSliderStyle (juce::Slider::IncDecButtons);
    octaveSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, true, 70, 22);
    octaveSlider.setRange (-1, 5, 1);
    octaveSlider.setTooltip ("Where the three-octave range starts");
    octaveSlider.textFromValueFunction = [this] (double v)
    {
        const int low = juce::jlimit (0, 127 - kRangeOct * 12, ((int) v + 2) * 12 + seq.key.load());
        return juce::MidiMessage::getMidiNoteName (low, true, true, 3) + "-"
             + juce::MidiMessage::getMidiNoteName (low + kRangeOct * 12, true, true, 3);
    };
    octaveSlider.onValueChange = [this, onLooks] { seq.octave = (int) octaveSlider.getValue(); onLooks(); };
    addAndMakeVisible (octaveSlider);
    styleLabel (octLbl, "RANGE");      addAndMakeVisible (octLbl);

    for (int i = 0; i <= kNumModes; ++i)
    {
        auto& b = modeBtns[i];
        b.setButtonText (i == kAtonal ? juce::String ("Atonal") : juce::String (kModeShort[i]));
        b.setTooltip (i == kAtonal ? juce::String ("Atonal: all twelve notes, no chords")
                                   : juce::String (kModeNames[i]) + (i < 7 ? " (diatonic)" : " (colour)"));
        b.setColour (juce::TextButton::buttonOnColourId, i == kAtonal ? col::warm : col::melody);
        b.onClick = [this, i, onLooks] { seq.mode = i; onLooks(); };
        addAndMakeVisible (b);
    }

    // Arpeggio and harmony
    styleLabel (arpLbl, "ARPEGGIO");
    for (int i = 0; i < kMaxArp; ++i)
    {
        arpBtns[i].setButtonText (i == 0 ? juce::String ("Off") : juce::String (i + 1));
        arpBtns[i].setColour (juce::TextButton::buttonOnColourId, col::melody);
        arpBtns[i].setTooltip (i == 0 ? juce::String ("One note per hit, straight from the melody")
                                      : "Each hit plays the next of " + juce::String (i + 1) + " chord notes");
        arpBtns[i].onClick = [this, i, onLooks] { pattern().arpNotes = i + 1; onLooks(); };
        addAndMakeVisible (arpBtns[i]);
    }
    for (int i = 0; i < kNumArp; ++i)
        arpModeBox.addItem (kArpNames[i], i + 1);
    arpModeBox.onChange = [this, onLooks] { pattern().arpMode = arpModeBox.getSelectedId() - 1; onLooks(); };
    addAndMakeVisible (arpModeBox);
    styleLabel (harmonyLbl, "NOTES FROM");  addAndMakeVisible (harmonyLbl);

    // These sit on the metal boxes: brighter than the usual label colour.
    for (auto* l : { &keyLbl, &octLbl, &harmonyLbl })
        l->setColour (juce::Label::textColourId, col::text.withAlpha (0.85f));
    for (int i = 0; i < kNumHarmony; ++i)
        harmonyBox.addItem (kHarmonyNames[i], i + 1);
    harmonyBox.onChange = [this, onLooks] { pattern().harmony = harmonyBox.getSelectedId() - 1; onLooks(); };
    addAndMakeVisible (harmonyBox);

    // Harmony row + pad
    styleLabel (harmonyRowLbl, "HARMONY");
    harmonyRowLbl.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (harmonyRowLbl);
    addAndMakeVisible (harmony);
    addAndMakeVisible (pad);
    newHarmonyBtn.setTooltip ("Make a new chord progression from the tonality");
    newHarmonyBtn.onClick = [this, onLooks] { seq.newHarmony (seq.selectedPattern.load(), rng); onLooks(); };
    addAndMakeVisible (newHarmonyBtn);
    newMelodyBtn.setTooltip ("Make a new melody line. Draw on the pad to change it (Alt or right-drag erases).");
    newMelodyBtn.onClick = [this, onLooks] { seq.newMelody (seq.selectedPattern.load(), rng); onLooks(); };
    addAndMakeVisible (newMelodyBtn);
    pad.setTooltip ("Drag to draw the melody. Alt or right-drag: silence. Violet = played note, "
                    "pink = the same note bent to a new pitch at a tie.");

    // Ties bend with pitch bend: the glide time and the synth's bend range.
    styleLabel (glideLbl, "GLIDE");
    addAndMakeVisible (glideLbl);
    glideSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    glideSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 18);
    glideSlider.setRange (0, 200, 5);
    glideSlider.setTextValueSuffix ("%");
    glideSlider.setColour (juce::Slider::trackColourId, col::tie);
    glideSlider.setColour (juce::Slider::thumbColourId, col::tie);
    glideSlider.setTooltip ("How long a tie takes to slide to the new pitch, in % of a step (0 = jump)");
    glideSlider.onValueChange = [this] { seq.glide = (float) glideSlider.getValue() / 100.0f; pad.repaint(); };
    addAndMakeVisible (glideSlider);

    styleLabel (bendLbl, "BEND RANGE");
    addAndMakeVisible (bendLbl);
    bendSlider.setSliderStyle (juce::Slider::IncDecButtons);
    bendSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 44, 22);
    bendSlider.setRange (1, 48, 1);
    bendSlider.textFromValueFunction = [] (double v) { return utf8 ("\xc2\xb1") + juce::String ((int) v); };
    bendSlider.valueFromTextFunction = [] (const juce::String& t) { return (double) t.retainCharacters ("0123456789").getIntValue(); };
    bendSlider.setTooltip ("Pitch bend range in semitones. Set your synth to the same range, or ties bend to the wrong note.");
    bendSlider.onValueChange = [this] { seq.bendRange = (int) bendSlider.getValue(); pad.repaint(); };
    addAndMakeVisible (bendSlider);

    // Feel
    auto setupSlider = [this] (juce::Slider& s, juce::Label& l, const char* name, double lo, double hi, const juce::String& suffix)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 18);
        s.setRange (lo, hi, 1);
        s.setTextValueSuffix (suffix);
        s.setColour (juce::Slider::trackColourId, col::melody);
        s.setColour (juce::Slider::thumbColourId, col::melody);
        addAndMakeVisible (s);
        styleLabel (l, name);
        l.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (l);
    };
    setupSlider (gateSlider, gateLbl, "GATE", 5, 95, "%");
    setupSlider (velSlider, velLbl, "VELOCITY", 1, 127, "");
    setupSlider (accentSlider, accentLbl, "ACCENT", 0, 60, "");
    setupSlider (swingSlider, swingLbl, "SWING", 0, 100, "%");
    gateSlider.onValueChange   = [this] { seq.gate = (float) gateSlider.getValue() / 100.0f; pad.repaint(); };
    velSlider.onValueChange    = [this] { seq.velocity = (int) velSlider.getValue(); };
    accentSlider.onValueChange = [this] { seq.accent = (int) accentSlider.getValue(); };
    swingSlider.onValueChange  = [this] { seq.swing = (float) swingSlider.getValue() / 100.0f; };
    accentSlider.setTooltip ("Extra velocity for notes on the beat");

    editBtn.onClick = [this] { showEditMenu(); };
    addAndMakeVisible (editBtn);
    exportBtn.onClick = [this]
    {
        const int pi = seq.selectedPattern.load();
        chooser = std::make_unique<juce::FileChooser> ("Save pattern as MIDI",
            juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile (fileName (pi)), "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this, pi] (const juce::FileChooser& fc)
                              {
                                  auto f = fc.getResult();
                                  if (f != juce::File())
                                      seq.writeMidiFile (pi, proc.currentBpm.load(), f.withFileExtension ("mid"));
                              });
    };
    addAndMakeVisible (exportBtn);
    addAndMakeVisible (dragArea);

    gateSlider.setValue (seq.gate.load() * 100.0, juce::dontSendNotification);
    velSlider.setValue (seq.velocity.load(), juce::dontSendNotification);
    accentSlider.setValue (seq.accent.load(), juce::dontSendNotification);
    swingSlider.setValue (seq.swing.load() * 100.0, juce::dontSendNotification);
    glideSlider.setValue (seq.glide.load() * 100.0, juce::dontSendNotification);
    bendSlider.setValue (seq.bendRange.load(), juce::dontSendNotification);
    refresh (0);
}

juce::String MelodySequencerBody::patternName (int p) const
{
    return juce::String::charToString ((juce::juce_wchar) ('A' + p / kPerBank)) + juce::String (p % kPerBank + 1);
}

juce::String MelodySequencerBody::fileName (int p) const
{
    return juce::File::createLegalFileName (seq.name).replaceCharacter (' ', '_') + "_" + patternName (p) + ".mid";
}

void MelodySequencerBody::refresh (int blink)
{
    blinkState = blink;
    const int p = seq.selectedPattern.load();
    const int pending = seq.pendingPattern.load();
    auto& pat = pattern();

    muteBtn.setToggleState (! seq.muted.load(), juce::dontSendNotification);
    for (int i = 0; i < kPerBank; ++i)
    {
        const int idx = bank * kPerBank + i;
        const bool isPending = idx == pending && (blink / 8) % 2 == 0;
        patternBtns[i].setToggleState (idx == p || isPending, juce::dontSendNotification);
    }
    for (int i = 0; i < kBanks; ++i)
        bankBtns[i].setToggleState (i == bank, juce::dontSendNotification);

    for (int i = 0; i < 4; ++i)
        barBtns[i].setToggleState (pat.bars.load() == kBarChoices[i], juce::dontSendNotification);
    ringBtns[0].setToggleState (pat.ring.load() != 32, juce::dontSendNotification);
    ringBtns[1].setToggleState (pat.ring.load() == 32, juce::dontSendNotification);
    resolutionBox.setSelectedId (pat.resolution.load() + 1, juce::dontSendNotification);

    keyBox.setSelectedId (seq.key.load() + 1, juce::dontSendNotification);
    octaveSlider.setValue (seq.octave.load(), juce::dontSendNotification);
    octaveSlider.updateText();
    for (int i = 0; i <= kNumModes; ++i)
        modeBtns[i].setToggleState (seq.mode.load() == i, juce::dontSendNotification);

    for (int i = 0; i < kMaxArp; ++i)
        arpBtns[i].setToggleState (pat.arpNotes.load() == i + 1, juce::dontSendNotification);
    arpModeBox.setSelectedId (pat.arpMode.load() + 1, juce::dontSendNotification);
    arpModeBox.setEnabled (pat.arpNotes.load() > 1);
    harmonyBox.setSelectedId (pat.harmony.load() + 1, juce::dontSendNotification);
    harmonyBox.setEnabled (seq.mode.load() != kAtonal);

    rhythmRing.repaint();
    tiesRing.repaint();
    harmony.repaint();
    pad.repaint();
}

void MelodySequencerBody::paintSummary (juce::Graphics& g, juce::Rectangle<int> area)
{
    const int p = seq.selectedPattern.load();
    auto& pat = seq.patterns[(size_t) p];
    const auto ton = seq.tonality();

    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.setColour (col::melody);
    g.drawText (patternName (p), area.removeFromLeft (30), juce::Justification::centredLeft);

    const auto key = juce::MidiMessage::getMidiNoteName (ton.key, true, false, 3);
    const auto modeName = ton.mode >= kAtonal ? juce::String ("atonal") : juce::String (kModeNames[ton.mode]);
    juce::String info = key + " " + modeName + "  " + juce::String (pat.bars.load()) + " bar"
                      + (pat.bars.load() > 1 ? "s" : "") + "  " + juce::String (pat.hits.load()) + "/" + juce::String (pat.ring.load());
    if (pat.ties.load() > 0)     info << "  " << pat.ties.load() << " ties";
    if (pat.arpNotes.load() > 1) info << "  arp " << pat.arpNotes.load();
    if (seq.muted.load())        info << "  muted";
    g.setFont (juce::FontOptions (11.0f));
    g.setColour (col::dim);
    g.drawText (info, area.removeFromLeft (250), juce::Justification::centredLeft);

    // Chords of the loop, the playing one lit
    const int cur = seq.currentStep.load();
    const int playingBar = cur >= 0 ? cur / stepsPerBarOf (pat) : -1;
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    for (int b = 0; b < pat.bars.load() && area.getWidth() > 40; ++b)
    {
        auto r = area.removeFromLeft (52).reduced (2, 7).toFloat();
        g.setColour (b == playingBar ? col::melody : col::melodyLo);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (b == playingBar ? col::bg : col::text);
        g.drawText (MelodySequencer::chordName (ton, pat.chords[(size_t) b].load()), r, juce::Justification::centred);
    }
}

void MelodySequencerBody::showEditMenu()
{
    juce::PopupMenu m;
    const int p = seq.selectedPattern.load();
    m.addSectionHeader ("Pattern " + patternName (p));
    m.addItem ("Copy Pattern",  [this, p] { patternClipboard = seq.snapshot (p); patternClipboardValid = true; });
    m.addItem ("Paste Pattern", patternClipboardValid, false, [this, p] { seq.restore (p, patternClipboard); refresh (blinkState); });
    m.addItem ("Shift Left",  [this, p] { seq.shiftPattern (p, -1); refresh (blinkState); });
    m.addItem ("Shift Right", [this, p] { seq.shiftPattern (p, +1); refresh (blinkState); });
    m.addItem ("Random Rhythm", [this, p]
    {
        auto& pt = seq.patterns[(size_t) p];
        const int ring = pt.ring.load();
        pt.hits = 2 + rng.nextInt (ring / 2);
        pt.rotate = rng.nextInt (4);
        pt.ties = rng.nextInt (ring / 2);
        pt.tieRotate = rng.nextInt (ring);
        refresh (blinkState);
    });
    m.addSectionHeader ("Harmony");
    m.addItem ("New Harmony",   [this, p] { seq.newHarmony (p, rng); refresh (blinkState); });
    m.addItem ("Copy Harmony",  [this, p]
    {
        for (int i = 0; i < kMaxBars; ++i) harmonyClipboard[i] = seq.patterns[(size_t) p].chords[(size_t) i].load();
        harmonyClipboardValid = true;
    });
    m.addItem ("Paste Harmony", harmonyClipboardValid, false, [this, p]
    {
        for (int i = 0; i < kMaxBars; ++i) seq.patterns[(size_t) p].chords[(size_t) i] = harmonyClipboard[i];
        refresh (blinkState);
    });
    m.addSectionHeader ("Melody");
    m.addItem ("New Melody",   [this, p] { seq.newMelody (p, rng); refresh (blinkState); });
    m.addItem ("Clear Melody (silence)", [this, p] { seq.clearMelody (p); refresh (blinkState); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (editBtn));
}

void MelodySequencerBody::paint (juce::Graphics& g)
{
    g.setColour (col::panelHi.withAlpha (0.35f));
    g.fillRoundedRectangle (juce::Rectangle<float> (8, 8, (float) getWidth() - 16, 130), 6.0f);
    inset::paint (g, boxes, col::melody);
}

void MelodySequencerBody::resized()
{
    // A few related controls sit in inset boxes: PATTERN, TONALITY and ARPEGGIO.
    boxes.clear();
    const int top = 14, boxY = 12, boxH = 122;
    auto addBox = [&] (int x, int w, const char* title, inset::Surface surface = inset::Surface::dark)
    {
        boxes.push_back ({ { x, boxY, w, boxH }, title, surface });
        return inset::content (boxes.back().bounds);
    };

    auto pat = addBox (14, 2 * inset::pad + 80 + 8 + 126, "PATTERN");
    muteBtn.setBounds (pat.getX(), pat.getY(), 80, 26);
    const int px = pat.getX() + 88, py = pat.getY();
    for (int i = 0; i < kPerBank; ++i)
        patternBtns[i].setBounds (px + (i % 4) * 32, py + (i / 4) * 30, 30, 28);
    for (int i = 0; i < kBanks; ++i)
        bankBtns[i].setBounds (px + i * 32, py + 62, 30, 22);

    int x = 250;
    rhythmRing.setBounds (x, top - 2, 104, 104);
    rhythmLbl.setBounds (x, top + 104, 104, 14);
    x += 114;
    tiesRing.setBounds (x, top - 2, 104, 104);
    tiesLbl.setBounds (x, top + 104, 104, 14);
    x += 120;

    loopLbl.setBounds (x, top - 4, 124, 14);
    for (int i = 0; i < 4; ++i)
        barBtns[i].setBounds (x + i * 31, top + 12, 29, 26);
    ringLbl.setBounds (x, top + 42, 124, 14);
    for (int i = 0; i < 2; ++i)
        ringBtns[i].setBounds (x + i * 62, top + 58, 60, 24);
    resLbl.setBounds (x, top + 86, 40, 24);
    resolutionBox.setBounds (x + 42, top + 86, 82, 24);
    x += 136;

    const int mw = 45;
    auto ton = addBox (x, 2 * inset::pad + 7 * mw - 3, "TONALITY", inset::Surface::aluminium);
    const int tx = ton.getX(), ty0 = ton.getY() + 1;
    keyLbl.setBounds (tx, ty0, 30, 24);
    keyBox.setBounds (tx + 32, ty0, 64, 24);
    octLbl.setBounds (tx + 104, ty0, 44, 24);
    octaveSlider.setBounds (tx + 150, ty0, ton.getRight() - tx - 150, 24);
    for (int i = 0; i < 7; ++i)
        modeBtns[i].setBounds (tx + i * mw, ty0 + 32, mw - 3, 26);
    for (int i = 7; i <= kNumModes; ++i)
        modeBtns[i].setBounds (tx + (i - 7) * mw, ty0 + 62, i == kAtonal ? mw + 9 : mw - 3, 26);
    x += 2 * inset::pad + 7 * mw - 3 + 12;

    auto arp = addBox (x, 2 * inset::pad + 158, "ARPEGGIO", inset::Surface::graphite);
    const int ax = arp.getX(), ay = arp.getY() + 1;
    arpBtns[0].setBounds (ax, ay, 33, 26);
    for (int i = 1; i < kMaxArp; ++i)
        arpBtns[i].setBounds (ax + 4 + i * 31, ay, 29, 26);
    arpModeBox.setBounds (ax, ay + 32, 158, 24);
    harmonyLbl.setBounds (ax, ay + 58, 158, 14);
    harmonyBox.setBounds (ax, ay + 74, 158, 24);

    // Harmony strip and pad share their x axis so the chords sit above their bars.
    const int hy = 148;
    const int gridX = 16 + 36 + 34;                  // pad left + note-name gutter
    const int rightX = getWidth() - 16 - 110;
    harmonyRowLbl.setBounds (16, hy, 70, 32);
    harmony.setBounds (gridX, hy, rightX - 8 - gridX, 32);
    newHarmonyBtn.setBounds (rightX, hy + 2, 110, 28);

    const int ty = getHeight() - 38;
    pad.setBounds (16 + 36, hy + 40, rightX - 8 - (16 + 36), ty - hy - 48);
    newMelodyBtn.setBounds (rightX, hy + 42, 110, 28);
    glideLbl.setBounds (rightX, hy + 78, 110, 14);
    glideSlider.setBounds (rightX, hy + 92, 110, 22);
    bendLbl.setBounds (rightX, hy + 120, 110, 14);
    bendSlider.setBounds (rightX, hy + 134, 110, 24);

    editBtn.setBounds (16, ty, 80, 28);
    exportBtn.setBounds (102, ty, 86, 28);
    dragArea.setBounds (194, ty, 96, 28);

    struct Row { juce::Slider* s; juce::Label* l; };
    const Row rows[] = { { &gateSlider, &gateLbl }, { &velSlider, &velLbl }, { &accentSlider, &accentLbl }, { &swingSlider, &swingLbl } };
    int sx = 300;
    const int sw = (getWidth() - 16 - sx) / 4;
    for (auto& row : rows)
    {
        row.l->setBounds (sx, ty, 64, 28);
        row.s->setBounds (sx + 66, ty + 2, sw - 72, 24);
        sx += sw;
    }
}
} // namespace sp::ui
