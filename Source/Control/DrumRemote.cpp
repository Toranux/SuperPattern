// Remote control of the Drum Pattern Sequencer (see Control/Remote.h).
//
// A pattern is shown as one text row per lane, one character per step:
//   levels  ".123"  off, soft, medium, hard        ("x" is accepted for hard)
//   flams   ".1"    a flam on that step
//   ties    ".1"    the step continues the note before it (the hit gets longer)
#include "../DrumSequencer.h"

namespace sp
{
using namespace drum;
using namespace control;

namespace
{
const juce::StringArray resolutionNames (kResolutionNames, kNumResolutions);
const juce::StringArray levelNames { "off", "soft", "medium", "hard" };

int laneOf (const juce::var& v)
{
    const int lane = asInt (v, "lane");
    if (lane < 0 || lane >= kLanes)
        fail ("lane: must be 0-" + juce::String (kLanes - 1));
    return lane;
}

/** One character per step: `on` says what counts as set. */
template <typename Set>
void readRow (const juce::String& row, const juce::String& what, Set&& set)
{
    for (int s = 0; s < kMaxSteps; ++s)
        set (s, s < row.length() ? row[s] : '.');
    if (row.length() > kMaxSteps)
        fail (what + ": at most " + juce::String (kMaxSteps) + " characters");
}

uint8_t levelFromChar (juce::juce_wchar c, int step)
{
    switch (c)
    {
        case '.': case '-': case '0': case ' ': return Off;
        case '1': return Soft;
        case '2': return Medium;
        case '3': case 'x': case 'X': return Hard;
        default: fail ("levels: unknown character '" + juce::String::charToString (c) + "' at step " + juce::String (step)
                       + ". Use . 1 2 3 (off, soft, medium, hard)");
    }
}

bool flagFromChar (juce::juce_wchar c, const juce::String& what, int step)
{
    switch (c)
    {
        case '.': case '-': case '0': case ' ': return false;
        case '1': case 'x': case 'X': return true;
        default: fail (what + ": unknown character '" + juce::String::charToString (c) + "' at step " + juce::String (step) + ". Use . and 1");
    }
}

juce::String levelRow (const PatternData& d, int lane)
{
    juce::String r;
    for (int s = 0; s < d.length; ++s)
        r << (d.level[lane][s] == Off ? juce::String (".") : juce::String ((int) d.level[lane][s]));
    return r;
}

juce::String flagRow (const bool* flags, int length)
{
    juce::String r;
    for (int s = 0; s < length; ++s)
        r << (flags[s] ? "1" : ".");
    return r;
}

void applyLane (PatternData& d, const juce::var& entry)
{
    if (! entry.isObject())
        fail ("lanes: each entry must be an object like {\"lane\": 0, \"levels\": \"3...3...\"}");
    if (! hasKey (entry, "lane"))
        fail ("lanes: every entry needs a \"lane\" (0-" + juce::String (kLanes - 1) + ")");
    const int l = laneOf (getKey (entry, "lane"));

    forEachKey (entry, [&] (const juce::String& key, const juce::var& value)
    {
        if (key == "lane" || key == "note" || key == "noteName")
            return;                                         // note: set it with the device setting laneNotes
        if (key == "clear")
        {
            if (asBool (value, key))
                for (int s = 0; s < kMaxSteps; ++s) { d.level[l][s] = Off; d.flam[l][s] = false; d.tie[l][s] = false; }
        }
        else if (key == "levels")
            readRow (value.toString(), key, [&] (int s, juce::juce_wchar c) { d.level[l][s] = levelFromChar (c, s); });
        else if (key == "flams")
            readRow (value.toString(), key, [&] (int s, juce::juce_wchar c) { d.flam[l][s] = flagFromChar (c, key, s); });
        else if (key == "ties")
        {
            if (value.isString())
                readRow (value.toString(), key, [&] (int s, juce::juce_wchar c) { d.tie[l][s] = flagFromChar (c, key, s); });
        }
        else if (key != "hits")
            fail ("lanes[]: unknown key \"" + key + "\". Use lane, levels, flams, ties, clear, hits");
    });

    // Individual hits come last, so they can adjust a row that was set in the same call.
    const auto hits = getKey (entry, "hits");
    if (hits.isVoid())
        return;
    if (! hits.isArray())
        fail ("hits: expected a list like [{\"step\": 0, \"level\": 3}]");
    for (auto& h : *hits.getArray())
    {
        if (! hasKey (h, "step"))
            fail ("hits: every hit needs a \"step\"");
        const int s = asInt (getKey (h, "step"), "step");
        if (s < 0 || s >= d.length)
            fail ("hits: step " + juce::String (s) + " is outside the pattern (length " + juce::String (d.length) + ", steps count from 0)");
        d.level[l][s] = hasKey (h, "level") ? (uint8_t) asChoice (getKey (h, "level"), levelNames, "level") : (uint8_t) Medium;
        d.flam[l][s] = hasKey (h, "flam") && asBool (getKey (h, "flam"), "flam");
        d.tie[l][s] = false;
        const int ties = hasKey (h, "ties") ? asInt (getKey (h, "ties"), "ties") : 0;
        if (ties < 0 || s + ties >= d.length)
            fail ("hits: step " + juce::String (s) + " with " + juce::String (ties) + " tied steps runs past the end of the pattern");
        for (int k = 1; k <= ties; ++k)
        {
            d.level[l][s + k] = Off;
            d.flam[l][s + k] = false;
            d.tie[l][s + k] = true;
        }
    }
}

FieldList patternFields (PatternData& d)
{
    FieldList f;
    f.addInt ("length", d.length, 1, kMaxSteps, "Number of steps (1-64)")
     .addChoice ("resolution", d.resolution, resolutionNames, "Step size")
     .addBool ("shuffle", d.shuffle, "Delay every 2nd step (how much: the device setting shuffleAmount)");

    const auto laneSchema = Obj()
        .add ("type", "object")
        .add ("properties", Obj()
            .add ("lane", prop ("integer", "Lane 0-9"))
            .add ("levels", prop ("string", "One character per step: . off, 1 soft, 2 medium, 3 hard. Replaces the whole row."))
            .add ("flams", prop ("string", "One character per step: . or 1 (flam). Replaces the whole row."))
            .add ("ties", prop ("string", "One character per step: . or 1 (the step holds the note before it). Replaces the whole row."))
            .add ("clear", prop ("boolean", "Empty this lane first"))
            .add ("hits", Obj().add ("type", "array").add ("description", "Set single steps (applied last)")
                .add ("items", objectSchema (Obj()
                    .add ("step", prop ("integer", "Step number, from 0"))
                    .add ("level", prop ("string", "soft | medium | hard (or 1-3), default medium"))
                    .add ("flam", prop ("boolean", "Flam"))
                    .add ("ties", prop ("integer", "Hold the note over this many following steps")), { "step" }))));

    f.addCustom ("lanes", Obj().add ("type", "array").add ("items", laneSchema)
                     .add ("description", "The drum rows. Reading gives all 10 lanes; writing only changes the lanes you list."),
        [&d]
        {
            juce::Array<juce::var> lanes;
            for (int l = 0; l < kLanes; ++l)
                lanes.add (Obj().add ("lane", l)
                                .add ("levels", levelRow (d, l))
                                .add ("flams", flagRow (d.flam[l], d.length))
                                .add ("ties", flagRow (d.tie[l], d.length)));
            return juce::var (lanes);
        },
        [&d] (const juce::var& v)
        {
            if (! v.isArray())
                fail ("lanes: expected a list of lanes");
            for (auto& entry : *v.getArray())
                applyLane (d, entry);
        });
    return f;
}
} // namespace

//==============================================================================
FieldList DrumSequencer::settingsFields()
{
    auto f = Device::settingsFields();
    f.addBool ("muted", muted, "Mute: silent, the transport keeps running")
     .addFloat ("shuffleAmount", shuffleAmount, 0.0, 1.0, "How far every 2nd step is delayed in patterns with shuffle on (0-1)")
     .addFloat ("flamMs", flamMs, 1.0, 80.0, "Time between the two hits of a flam, in milliseconds")
     .addFloat ("gate", gate, 0.05, 1.0, "Length of a hit as a fraction of a step (ties add whole steps)")
     .addInt ("velSoft", velSoft, 1, 127, "MIDI velocity of a soft hit (level 1)")
     .addInt ("velMed", velMed, 1, 127, "MIDI velocity of a medium hit (level 2)")
     .addInt ("velHard", velHard, 1, 127, "MIDI velocity of a hard hit (level 3)")
     .addReadOnly ("currentStep", [this] { return juce::var (currentStep.load()); }, "integer", "Step being played right now, -1 when stopped")
     .addCustom ("laneNotes",
        Obj().add ("type", "array").add ("items", Obj().add ("type", juce::Array<juce::var> { "integer", "string" }))
             .add ("description", "MIDI note of each of the 10 lanes (0-127 or a name like C1). Defaults: kick C1, snare D1, closed hat F#1, "
                                  "open hat A#1, clap D#1, low tom F1, mid tom A1, crash C#2, ride D#2, rim C#1. "
                                  "Write a list of up to 10; use null to leave a lane as it is."),
        [this]
        {
            juce::Array<juce::var> a;
            for (auto& n : notes) a.add (n.load());
            return juce::var (a);
        },
        [this] (const juce::var& v)
        {
            if (! v.isArray() || v.size() < 1 || v.size() > kLanes)
                fail ("laneNotes: expected a list of 1-" + juce::String (kLanes) + " notes");
            for (int l = 0; l < v.size(); ++l)
                if (! v[l].isVoid())
                    notes[(size_t) l] = parseNote (v[l], "laneNotes[" + juce::String (l) + "]");
        })
     .addCustom ("selectedPattern", prop ("string", "The pattern shown and played when the timeline is off: A1-D8 or 0-31 (while playing it switches at the next bar)"),
        [this] { return juce::var (timeline::patternName (selectedPattern.load())); },
        [this] (const juce::var& v) { requestPattern (parsePattern (v, kPatterns, "selectedPattern")); });
    return f;
}

juce::var DrumSequencer::describePattern()
{
    PatternData d;
    return patternFields (d).schema();
}

juce::var DrumSequencer::getPattern (int p)
{
    auto d = snapshot (p);
    auto v = patternFields (d).toVar();
    v.getDynamicObject()->setProperty ("pattern", timeline::patternName (p));
    return v;
}

void DrumSequencer::setPattern (int p, const juce::var& patch)
{
    auto d = snapshot (p);
    patternFields (d).apply (patch, { "pattern" });
    restore (p, d);
}

bool DrumSequencer::isPatternUsed (int p) const
{
    for (auto& lane : patterns[(size_t) p].steps)
        for (auto& st : lane)
            if (st.level.load() != Off)
                return true;
    return false;
}

std::vector<Action> DrumSequencer::actions()
{
    const auto laneArg = Obj().add ("lane", prop ("integer", "Only this lane (0-9). Leave out for all lanes."));
    auto lane = [] (const juce::var& a) { return hasKey (a, "lane") ? laneOf (getKey (a, "lane")) : -1; };

    return {
        { "clear", "Empty the pattern (length, resolution and shuffle stay)", {},
          [this] (int p, const juce::var&) { clearPattern (p); } },
        { "shift", "Rotate the steps one or more places (wraps around the pattern length)",
          Obj().add ("direction", prop ("integer", "Steps to move: +1 right, -1 left (default 1)"))
               .add ("lane", prop ("integer", "Only this lane (0-9). Leave out for all lanes.")),
          [this, lane] (int p, const juce::var& a)
          {
              const int dir = hasKey (a, "direction") ? asInt (getKey (a, "direction"), "direction") : 1;
              shiftPattern (p, dir, lane (a));
          } },
        { "randomize", "Fill with a random beat", laneArg, [this, lane] (int p, const juce::var& a) { randomize (p, lane (a)); } },
        { "alter", "Move the existing notes to new places (long notes stay in one piece)", laneArg,
          [this, lane] (int p, const juce::var& a) { alter (p, lane (a)); } } };
}
} // namespace sp
