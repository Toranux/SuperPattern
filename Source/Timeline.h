#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <vector>

namespace sp
{
/**
    The timeline (arrangement): every device has one track.

    A track is a row of clips played one after the other, with no gaps. A clip names a pattern
    (A1..D8, or a rest) and how many times it repeats. Its length comes from the pattern, so when
    a pattern gets longer or shorter, every clip that uses it and everything after it moves.

    A clip can also hold values for the device's parameters (gate, velocity, MIDI volume ...).
    While the clip plays they replace the values set on the device. Unset values leave the
    device as it is.
*/
namespace timeline
{
constexpr int   kMaxClips   = 256;
constexpr int   kMaxParams  = 12;
constexpr int   kMaxRepeats = 64;
constexpr int   kRest       = -1;      // pattern number of a rest clip (one bar of silence per repeat)
constexpr float kUnset      = -1.0e9f; // parameter value: use the device's own value

inline bool isSet (float v) { return v > -1.0e8f; }

/** A device parameter that clips can change. Values are stored in engine units. */
struct Param
{
    juce::String id;          // stored in projects, never change it
    juce::String name;
    float lo = 0.0f, hi = 1.0f;
    float step = 0.0f;        // 0 = continuous
    float displayScale = 1.0f;
    juce::String suffix;
    bool toggle = false;      // on / off value (0 or 1)
    juce::StringArray valueNames;   // optional names for whole values lo, lo + 1, ... (e.g. keys)

    float clamp (float v) const
    {
        v = juce::jlimit (lo, hi, v);
        return step > 0.0f ? lo + step * std::round ((v - lo) / step) : v;
    }
    float toNormal (float v) const   { return hi > lo ? (clamp (v) - lo) / (hi - lo) : 0.0f; }
    float fromNormal (float n) const { return clamp (lo + juce::jlimit (0.0f, 1.0f, n) * (hi - lo)); }
    juce::String format (float v) const;
};

/** "A1" .. "D8", or "Rest". */
juce::String patternName (int pattern);

/** Index 0 of every device's parameter list: MIDI channel volume (CC 7). */
constexpr int kVolume = 0;
const Param& volumeParam();

struct Clip
{
    Clip() { values.fill (kUnset); }
    Clip (int p, int r) : pattern (p), repeats (r) { values.fill (kUnset); }

    int pattern = 0;
    int repeats = 1;
    std::array<float, kMaxParams> values;
};

/** A device's track. Clips are edited on the message thread and read by the audio thread. */
class Track
{
public:
    int size() const { return juce::jlimit (0, kMaxClips, count.load()); }

    // Audio thread safe (no allocation)
    int   patternOf (int i) const          { return pattern[(size_t) i].load(); }
    int   repeatsOf (int i) const          { return juce::jlimit (1, kMaxRepeats, repeats[(size_t) i].load()); }
    float valueOf (int i, int param) const { return values[(size_t) i][(size_t) param].load(); }

    // Message thread
    std::vector<Clip> getClips() const;
    void setClips (const std::vector<Clip>&);

    /** Parameter lanes shown under the track (indices into the device's parameter list). */
    std::vector<int> shownLanes;

private:
    std::atomic<int> count { 0 };
    std::array<std::atomic<int>, kMaxClips> pattern {};
    std::array<std::atomic<int>, kMaxClips> repeats {};
    std::array<std::array<std::atomic<float>, kMaxParams>, kMaxClips> values {};
};

/** Song settings the audio thread needs to place a block on the timeline.

    The song plays from 0. With the loop on, reaching loopEnd jumps back to loopStart; after
    loopCount passes of the loop section (0 = forever) it goes on past loopEnd. With the end
    on, everything is silent from `end` on. Otherwise tracks hold their last clip after the song. */
struct Song
{
    double lengthBeats = 0.0;   // the longest track
    double barBeats = 4.0;      // length of a rest clip
    bool   loop = true;
    double loopStart = 0.0;
    double loopEnd = -1.0;      // < 0: the end of the song
    int    loopCount = 0;       // passes of the loop section, 0 = forever
    bool   endOn = false;
    double end = -1.0;          // < 0: the end of the song

    double loopEndBeats() const { return loopEnd < 0.0 ? lengthBeats : loopEnd; }
    double endBeats() const     { return end < 0.0 ? lengthBeats : end; }
    bool   looping() const      { return loop && loopEndBeats() - loopStart > 1.0e-6; }

    /** Where transport position t (beats since the start) is in the song. */
    struct Place
    {
        double pos = 0.0;          // song position
        double linearFor = 1.0e9;  // beats until the next jump (loop end, or the end)
        int    pass = 0;           // 1, 2, ... while in the loop section, 0 outside it
        bool   ended = false;      // past the end marker: silent
    };
    Place place (double t) const;

    /** The inverse of place(): the transport time at which the song reaches `pos`, in the
        given pass of the loop section. With a loop that never ends, a position after the
        loop end can't be reached; it is returned as is and place() wraps it into the loop. */
    double timeOf (double pos, int pass = 1) const;

    /** How many passes of the loop section fit when the whole song (intro, the passes, then
        the part after the loop end up to the end marker or the song end) must end by
        `total` beats. At least 1. 0 when there is no loop. */
    int passesWithin (double total) const;
};
} // namespace timeline
} // namespace sp
