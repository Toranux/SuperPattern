#include "Device.h"

namespace sp
{
namespace timeline
{
juce::String Param::format (float v) const
{
    if (! isSet (v))
        return "-";
    if (toggle)
        return v >= 0.5f ? "On" : "Off";
    if (! valueNames.isEmpty())
        return valueNames[juce::roundToInt (clamp (v) - lo)];
    const float shown = clamp (v) * displayScale;
    const bool whole = step * displayScale >= 0.999f;
    return (whole ? juce::String (juce::roundToInt (shown)) : juce::String (shown, 2)) + suffix;
}

const Param& volumeParam()
{
    static const Param p { "volume", "Volume (CC 7)", 0.0f, 127.0f, 1.0f, 1.0f, {}, false, {} };
    return p;
}

double Song::timeOf (double pos, int pass) const
{
    pos = juce::jmax (0.0, pos);
    if (! looping())
        return pos;
    const double a = loopStart, b = loopEndBeats(), len = b - a;
    if (pos < a)
        return pos;
    if (pos < b)
    {
        if (loopCount > 0)
            pass = juce::jmin (pass, loopCount);
        return pass <= 1 ? pos : b + (pass - 2) * len + (pos - a);
    }
    if (loopCount <= 0)
        return pos;
    return pos + (loopCount - 1) * len;
}

int Song::passesWithin (double total) const
{
    if (! looping())
        return 0;
    const double a = loopStart, b = loopEndBeats(), len = b - a;
    const double tail = juce::jmax (0.0, (endOn ? endBeats() : lengthBeats) - b);
    const double n = std::floor ((total - a - tail) / len + 1.0e-9);
    return (int) juce::jlimit (1.0, 9999.0, n);
}

juce::String patternName (int p)
{
    if (p < 0)
        return "Rest";
    return juce::String::charToString ((juce::juce_wchar) ('A' + p / 8)) + juce::String (p % 8 + 1);
}

Song::Place Song::place (double t) const
{
    Place p;
    p.pos = juce::jmax (0.0, t);

    if (looping())
    {
        const double a = loopStart, b = loopEndBeats(), len = b - a;
        if (p.pos < b)
        {
            p.linearFor = b - p.pos;
            p.pass = p.pos >= a ? 1 : 0;
        }
        else
        {
            const double off = p.pos - b;
            const double jumps = loopCount > 0 ? (double) (loopCount - 1) : 1.0e12;
            if (off >= jumps * len - 1.0e-9)
            {
                p.pos = p.pos - jumps * len;      // all passes done: go on past the loop end
            }
            else
            {
                double k = std::floor (off / len);
                double within = off - k * len;
                if (within >= len - 1.0e-9) { k += 1.0; within = 0.0; }
                p.pos = a + within;
                p.linearFor = len - within;
                p.pass = (int) juce::jmin (1.0e6, k + 2.0);
            }
        }
    }

    if (endOn)
    {
        const double e = endBeats();
        if (p.pos >= e - 1.0e-9)
        {
            p.ended = true;
            p.pos = e;
        }
        else
        {
            p.linearFor = juce::jmin (p.linearFor, e - p.pos);
        }
    }
    return p;
}

std::vector<Clip> Track::getClips() const
{
    std::vector<Clip> clips ((size_t) size());
    for (size_t i = 0; i < clips.size(); ++i)
    {
        clips[i].pattern = patternOf ((int) i);
        clips[i].repeats = repeatsOf ((int) i);
        for (size_t p = 0; p < (size_t) kMaxParams; ++p)
            clips[i].values[p] = values[i][p].load();
    }
    return clips;
}

void Track::setClips (const std::vector<Clip>& clips)
{
    const int n = juce::jmin (kMaxClips, (int) clips.size());
    // Entries first, then the count, so the audio thread never reads an unwritten clip.
    for (int i = 0; i < n; ++i)
    {
        const auto& c = clips[(size_t) i];
        pattern[(size_t) i] = c.pattern;
        repeats[(size_t) i] = juce::jlimit (1, kMaxRepeats, c.repeats);
        for (size_t p = 0; p < (size_t) kMaxParams; ++p)
            values[(size_t) i][p] = c.values[p];
    }
    count = n;
}
} // namespace timeline

//==============================================================================
const std::vector<timeline::Param>& Device::getParams() const
{
    static const std::vector<timeline::Param> params { timeline::volumeParam() };
    return params;
}

double Device::clipBeats (int clip, double barBeats) const
{
    const int p = track.patternOf (clip);
    const double one = p >= 0 && p < numPatterns() ? patternBeats (p) : barBeats;
    return juce::jmax (1.0 / 64.0, one) * track.repeatsOf (clip);
}

double Device::trackBeats (double barBeats) const
{
    double total = 0.0;
    for (int i = 0, n = track.size(); i < n; ++i)
        total += clipBeats (i, barBeats);
    return total;
}

void Device::clearAutomation()
{
    for (auto& a : automation)
        a.store (timeline::kUnset, std::memory_order_relaxed);
}

void Device::resetTimeline (juce::MidiBuffer& out)
{
    clearAutomation();
    if (sentVolume >= 0 && sentVolume != 100)
        out.addEvent (juce::MidiMessage::controllerEvent (juce::jlimit (1, 16, channel.load()), 7, 100), 0);
    sentVolume = -1;
}

void Device::renderTimeline (const Block& b, juce::MidiBuffer& out, const timeline::Song& song)
{
    using namespace timeline;

    const int n = track.size();
    if (n == 0 || numPatterns() == 0)
    {
        // Nothing arranged: the device plays its current pattern as usual.
        clearAutomation();
        render (b, out);
        return;
    }

    if (b.justStarted)
        sentVolume = -1;

    const int ch = juce::jlimit (1, 16, channel.load());

    // Half-open segments [pos, segEnd) that meet exactly, so no step is lost or played twice
    // when a clip starts right at a block boundary. A segment ends at a clip boundary, at a
    // loop jump, at the end marker or at the end of the block.
    double pos = b.fromPpq;
    for (int guard = 0; guard < 64 && pos < b.toPpq; ++guard)
    {
        const auto place = song.place (pos);
        if (place.ended)
            break;                                   // the song is over: silence
        const double songPos = place.pos;

        // Which clip plays at songPos?
        int clip = -1;
        double start = 0.0, len = 0.0;
        for (int i = 0; i < n; ++i)
        {
            len = clipBeats (i, song.barBeats);
            if (songPos < start + len - 1.0e-9) { clip = i; break; }
            start += len;
        }

        double segEnd = juce::jmin (b.toPpq, pos + place.linearFor);
        if (clip >= 0)
        {
            segEnd = juce::jmin (segEnd, pos + (start + len - songPos));
        }
        else
        {
            // After the end of this track (other tracks are longer): the last clip keeps going.
            clip = n - 1;
            start -= clipBeats (clip, song.barBeats);
        }
        const double origin = pos - (songPos - start);   // transport time of the clip's first step
        if (segEnd <= pos)
            break;

        for (size_t p = 0; p < (size_t) kMaxParams; ++p)
            automation[p].store (track.valueOf (clip, (int) p), std::memory_order_relaxed);

        const float vol = track.valueOf (clip, kVolume);
        if (isSet (vol))
        {
            const int v = juce::jlimit (0, 127, juce::roundToInt (vol));
            if (v != sentVolume)
            {
                out.addEvent (juce::MidiMessage::controllerEvent (ch, 7, v), b.offsetFor (pos));
                sentVolume = v;
            }
        }

        const int pattern = track.patternOf (clip);
        if (pattern >= 0 && pattern < numPatterns())
        {
            followTimeline (pattern);
            renderPattern (pattern, pos, segEnd, origin, b, out);
        }
        pos = segEnd;
    }
}

//==============================================================================
void Device::saveTrack (juce::XmlElement& e) const
{
    const auto clips = track.getClips();
    if (clips.empty() && track.shownLanes.empty())
        return;

    const auto& params = getParams();
    auto* t = e.createNewChildElement ("Track");

    juce::StringArray lanes;
    for (int l : track.shownLanes)
        if (l >= 0 && l < (int) params.size())
            lanes.add (params[(size_t) l].id);
    if (! lanes.isEmpty())
        t->setAttribute ("lanes", lanes.joinIntoString (","));

    for (const auto& c : clips)
    {
        auto* ce = t->createNewChildElement ("Clip");
        ce->setAttribute ("pattern", c.pattern);
        ce->setAttribute ("repeats", c.repeats);
        for (size_t p = 0; p < params.size() && p < (size_t) timeline::kMaxParams; ++p)
            if (timeline::isSet (c.values[p]))
                ce->setAttribute (params[p].id, (double) c.values[p]);
    }
}

void Device::loadTrack (const juce::XmlElement& e)
{
    std::vector<timeline::Clip> clips;
    track.shownLanes.clear();

    if (auto* t = e.getChildByName ("Track"))
    {
        const auto& params = getParams();
        auto indexOf = [&] (const juce::String& id)
        {
            for (size_t i = 0; i < params.size(); ++i)
                if (params[i].id == id) return (int) i;
            return -1;
        };

        juce::StringArray lanes;
        lanes.addTokens (t->getStringAttribute ("lanes"), ",", {});
        for (auto& id : lanes)
        {
            const int i = indexOf (id.trim());
            if (i >= 0 && std::find (track.shownLanes.begin(), track.shownLanes.end(), i) == track.shownLanes.end())
                track.shownLanes.push_back (i);
        }

        const int patterns = numPatterns();
        for (auto* ce : t->getChildWithTagNameIterator ("Clip"))
        {
            if ((int) clips.size() >= timeline::kMaxClips)
                break;
            timeline::Clip c;
            c.pattern = ce->getIntAttribute ("pattern", 0);
            if (c.pattern < 0 || c.pattern >= patterns)
                c.pattern = timeline::kRest;
            c.repeats = juce::jlimit (1, timeline::kMaxRepeats, ce->getIntAttribute ("repeats", 1));
            for (size_t p = 0; p < params.size() && p < (size_t) timeline::kMaxParams; ++p)
                if (ce->hasAttribute (params[p].id))
                    c.values[p] = params[p].clamp ((float) ce->getDoubleAttribute (params[p].id));
            clips.push_back (c);
        }
    }
    track.setClips (clips);
}
} // namespace sp
