// Remote control of the Mono Pattern Sequencer (see Control/Remote.h).
//
// A pattern is a list of steps. Each step has a note, a velocity (0 = no note), a tie (hold into
// the next step) and a curve value (0-127, null = nothing drawn) that goes out as a CC, pitch
// bend or aftertouch.
#include "../MonoSequencer.h"
#include "../MelodySequencer.h"   // the scale names

namespace sp
{
using namespace mono;
using namespace control;

namespace
{
const juce::StringArray resolutionNames (kResolutionNames, kNumResolutions);
const juce::StringArray directionNames (kDirectionNames, kNumDirections);
const juce::StringArray curveDestNames (kCurveDestNames, kNumCurveDests);
const juce::StringArray keyNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

juce::StringArray scaleNames()
{
    juce::StringArray n { "Chromatic" };
    n.addArray (juce::StringArray (melody::kModeNames, melody::kNumModes));
    return n;
}

void applyStep (PatternData& d, int index, const juce::var& step)
{
    if (! step.isObject())
        fail ("steps: each step must be an object like {\"note\": 60, \"velocity\": 100}");
    forEachKey (step, [&] (const juce::String& key, const juce::var& v)
    {
        if (key == "index" || key == "noteName")
            return;
        if (key == "note")          d.note[index] = parseNote (v, "note");
        else if (key == "velocity")
        {
            const int x = asInt (v, key);
            if (x < 0 || x > 127) fail ("velocity: must be 0-127, 0 = no note (got " + juce::String (x) + ")");
            d.gate[index] = x;
        }
        else if (key == "tie")      d.tie[index] = asBool (v, key);
        else if (key == "curve")
        {
            if (v.isVoid()) { d.curve[index] = kEmpty; return; }
            const int x = asInt (v, key);
            if (x < 0 || x > 127) fail ("curve: must be 0-127, or null for nothing (got " + juce::String (x) + ")");
            d.curve[index] = x;
        }
        else
            fail ("steps[]: unknown key \"" + key + "\". Use note, velocity, tie, curve");
    });
}

FieldList patternFields (PatternData& d)
{
    FieldList f;
    f.addInt ("length", d.length, 1, kMaxSteps, "Number of steps (1-32)")
     .addChoice ("resolution", d.resolution, resolutionNames, "Step size")
     .addChoice ("direction", d.direction, directionNames, "Play order of the steps")
     .addBool ("shuffle", d.shuffle, "Delay every 2nd step (how much: the device setting shuffleAmount)");

    const auto stepSchema = objectSchema (Obj()
        .add ("index", prop ("integer", "Step number from 0. Leave out to use the position in the list."))
        .add ("note", prop ("integer", "MIDI note 0-127 or a name like C3 (middle C = C3 = 60)"))
        .add ("velocity", prop ("integer", "1-127, or 0 for no note on this step"))
        .add ("tie", prop ("boolean", "Hold this note into the next step (legato; same pitch = one long note)"))
        .add ("curve", prop ("integer", "0-127 sent as the curve (CC / pitch bend / aftertouch), null = nothing drawn")));

    f.addCustom ("steps", Obj().add ("type", "array").add ("items", stepSchema)
                     .add ("description", "The steps. Reading gives every step up to length. Writing only changes the steps you list "
                                          "(by \"index\", or by position when there is no index)."),
        [&d]
        {
            juce::Array<juce::var> a;
            for (int i = 0; i < d.length; ++i)
                a.add (Obj().add ("index", i).add ("note", d.note[i]).add ("noteName", noteName (d.note[i]))
                            .add ("velocity", d.gate[i]).add ("tie", d.tie[i])
                            .add ("curve", d.curve[i] < 0 ? juce::var() : juce::var (d.curve[i])));
            return juce::var (a);
        },
        [&d] (const juce::var& v)
        {
            if (! v.isArray() || v.size() > kMaxSteps)
                fail ("steps: expected a list of at most " + juce::String (kMaxSteps) + " steps");
            for (int i = 0; i < v.size(); ++i)
            {
                const int at = hasKey (v[i], "index") ? asInt (getKey (v[i], "index"), "index") : i;
                if (at < 0 || at >= kMaxSteps)
                    fail ("steps: index " + juce::String (at) + " is outside 0-" + juce::String (kMaxSteps - 1));
                applyStep (d, at, v[i]);
            }
        });
    return f;
}
} // namespace

//==============================================================================
FieldList MonoSequencer::settingsFields()
{
    auto f = Device::settingsFields();
    f.addBool ("muted", muted, "Mute: silent, the transport keeps running")
     .addFloat ("gate", gate, 0.05, 0.95, "Length of an untied note as a fraction of a step")
     .addFloat ("shuffleAmount", shuffleAmount, 0.0, 1.0, "How far every 2nd step is delayed in patterns with shuffle on (0-1)")
     .addInt ("transpose", transpose, -24, 24, "Semitones added to every note on output")
     .addChoice ("key", key, keyNames, "Root note of the scale (used by randomize / alter)")
     .addChoice ("scale", scale, scaleNames(), "Scale (used by randomize / alter)")
     .addInt ("viewOctave", viewOctave, 0, kOctaves - 1, "Octave the panel's note lane shows, 0 = C1 ... 4 = C5 (randomize writes notes around it)")
     .addChoice ("curveDest", curveDest, curveDestNames, "Where the curve lane goes: Off, CC, Pitch bend or Aftertouch")
     .addInt ("curveCC", curveCC, 0, 119, "Controller number when the curve goes to CC (74 = filter cutoff)")
     .addBool ("bipolar", bipolar, "The curve is centred: a CC value of 64 / pitch bend 0 is the middle")
     .addBool ("curveSmooth", curveSmooth, "Glide between curve values instead of jumping")
     .addReadOnly ("currentStep", [this] { return juce::var (currentStep.load()); }, "integer", "Step being played right now, -1 when stopped")
     .addReadOnly ("lastNote", [this] { return juce::var (lastNote.load()); }, "integer", "Last note played, -1 for none")
     .addCustom ("selectedPattern", prop ("string", "The pattern shown and played when the timeline is off: A1-D8 or 0-31 (while playing it switches at the next bar)"),
        [this] { return juce::var (timeline::patternName (selectedPattern.load())); },
        [this] (const juce::var& v) { requestPattern (parsePattern (v, kPatterns, "selectedPattern")); });
    return f;
}

juce::var MonoSequencer::describePattern()
{
    PatternData d;
    return patternFields (d).schema();
}

juce::var MonoSequencer::getPattern (int p)
{
    auto d = snapshot (p);
    auto v = patternFields (d).toVar();
    v.getDynamicObject()->setProperty ("pattern", timeline::patternName (p));
    return v;
}

void MonoSequencer::setPattern (int p, const juce::var& patch)
{
    auto d = snapshot (p);
    patternFields (d).apply (patch, { "pattern" });
    restore (p, d);
}

bool MonoSequencer::isPatternUsed (int p) const
{
    return ! snapshot (p).isEmpty();
}

std::vector<Action> MonoSequencer::actions()
{
    return {
        { "clear", "Empty the pattern (length, resolution, direction and shuffle stay)", {}, [this] (int p, const juce::var&) { clearPattern (p); } },
        { "shift", "Rotate the steps",
          Obj().add ("direction", prop ("integer", "+1 one step right, -1 one step left (default 1)")),
          [this] (int p, const juce::var& a) { shiftSteps (p, hasKey (a, "direction") ? asInt (getKey (a, "direction"), "direction") : 1); } },
        { "transpose", "Move every note by some semitones (the curve stays)",
          Obj().add ("semitones", prop ("integer", "Semitones, positive up (required)")),
          [this] (int p, const juce::var& a)
          {
              if (! hasKey (a, "semitones")) fail ("transpose needs \"semitones\"");
              transposePattern (p, asInt (getKey (a, "semitones"), "semitones"));
          } },
        { "reverse", "Play the steps backwards", {}, [this] (int p, const juce::var&) { reversePattern (p); } },
        { "double", "Copy steps 1..n to n+1..2n (needs length <= 16)", {},
          [this] (int p, const juce::var&)
          {
              if (snapshot (p).length * 2 > kMaxSteps)
                  fail ("double: the pattern is already longer than " + juce::String (kMaxSteps / 2) + " steps");
              doublePattern (p);
          } },
        { "randomize", "Write a random line (uses the key and scale)", {}, [this] (int p, const juce::var&) { randomizePattern (p, juce::Random::getSystemRandom()); } },
        { "alter", "Change a few notes, velocities and ties (an empty pattern stays empty)", {},
          [this] (int p, const juce::var&) { alterPattern (p, juce::Random::getSystemRandom()); } } };
}
} // namespace sp
