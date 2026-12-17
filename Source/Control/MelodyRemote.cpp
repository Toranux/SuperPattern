// Remote control of the Melody Pattern Sequencer (see Control/Remote.h).
//
// A melody is made from a rhythm ring (hits + ties), one chord per bar, and a drawn contour
// (0 = lowest note of the range, 1 = highest, null = rest). The engine picks the actual notes
// from the tonality and the harmony, so a reading also lists the notes that result ("notes").
#include "../MelodySequencer.h"

namespace sp
{
using namespace melody;
using namespace control;

namespace
{
const juce::StringArray resolutionNames (kResolutionNames, kNumResolutions);
const juce::StringArray arpNames (kArpNames, kNumArp);
const juce::StringArray harmonyNames (kHarmonyNames, kNumHarmony);
const juce::StringArray keyNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

juce::StringArray modeNames()
{
    juce::StringArray n (kModeNames, kNumModes);
    n.add ("Atonal");
    return n;
}

FieldList patternFields (PatternData& d)
{
    FieldList f;
    f.addOneOf ("bars", d.bars, { 1, 2, 4, 8 }, "Length of the loop in bars (4/4)")
     .addChoice ("resolution", d.resolution, resolutionNames, "Step size of the loop")
     .addOneOf ("ring", d.ring, { 16, 32 }, "Steps in the rhythm ring")
     .addInt ("hits", d.hits, 0, 32, "Notes spread evenly around the ring")
     .addInt ("rotate", d.rotate, 0, 31, "Turn the hits around the ring by this many steps")
     .addInt ("ties", d.ties, 0, 32, "Ties spread evenly around their own ring (a tie slides the held note with the pitch bend)")
     .addInt ("tieRotate", d.tieRotate, 0, 31, "Turn the ties around the ring")
     .addInt ("arpNotes", d.arpNotes, 1, kMaxArp, "Arpeggio: notes per hit (1 = no arpeggio)")
     .addChoice ("arpMode", d.arpMode, arpNames, "Arpeggio direction")
     .addChoice ("harmony", d.harmony, harmonyNames, "Which notes the contour may land on")
     .addCustom ("chords", Obj().add ("type", "array").add ("items", Obj().add ("type", "integer").add ("minimum", 0).add ("maximum", 6))
                     .add ("description", "Chord of each bar as a scale degree 0-6 (0 = I, 4 = V, 5 = vi ...). Up to 8 values, one per bar."),
        [&d]
        {
            juce::Array<juce::var> a;
            for (int c : d.chords) a.add (c);
            return juce::var (a);
        },
        [&d] (const juce::var& v)
        {
            if (! v.isArray() || v.size() < 1 || v.size() > kMaxBars)
                fail ("chords: expected 1-" + juce::String (kMaxBars) + " scale degrees (0-6)");
            for (int i = 0; i < v.size(); ++i)
            {
                const int c = asInt (v[i], "chords");
                if (c < 0 || c > 6)
                    fail ("chords[" + juce::String (i) + "]: scale degree must be 0-6 (got " + juce::String (c) + ")");
                d.chords[i] = c;
            }
        })
     .addCustom ("contour", Obj().add ("type", "array")
                     .add ("items", Obj().add ("type", juce::Array<juce::var> { "number", "null" }).add ("minimum", 0).add ("maximum", 1))
                     .add ("description", "The drawn melody, one value per step of the loop: 0 = lowest note of the range, 1 = highest, null = rest. "
                                          "Reading gives the steps of the loop (bars x steps per bar); writing may give fewer."),
        [&d]
        {
            juce::Array<juce::var> a;
            for (int i = 0; i < MelodySequencer::loopSteps (d); ++i)
                a.add (d.contour[i] < 0.0f ? juce::var() : juce::var (std::round ((double) d.contour[i] * 1000.0) / 1000.0));
            return juce::var (a);
        },
        [&d] (const juce::var& v)
        {
            if (! v.isArray() || v.size() < 1 || v.size() > kMaxLoop)
                fail ("contour: expected 1-" + juce::String (kMaxLoop) + " values (0-1, or null for a rest)");
            for (int i = 0; i < v.size(); ++i)
            {
                if (v[i].isVoid()) { d.contour[i] = kRest; continue; }
                const double c = asNumber (v[i], "contour");
                if (c < 0.0 || c > 1.0)
                    fail ("contour[" + juce::String (i) + "]: must be 0-1 or null (got " + juce::String (c) + ")");
                d.contour[i] = (float) c;
            }
        });
    return f;
}

/** The rhythm ring as text: x = hit, ~ = tie, . = nothing. */
juce::String ringText (const PatternData& d)
{
    juce::String r;
    for (int s = 0; s < (d.ring == 32 ? 32 : 16); ++s)
        r << (MelodySequencer::isHit (d, s) ? "x" : MelodySequencer::isTie (d, s) ? "~" : ".");
    return r;
}
} // namespace

//==============================================================================
FieldList MelodySequencer::settingsFields()
{
    auto f = Device::settingsFields();
    f.addBool ("muted", muted, "Mute: silent, the transport keeps running")
     .addChoice ("key", key, keyNames, "Key (root note of the scale)")
     .addChoice ("mode", mode, modeNames(), "Scale / mode, or Atonal (all 12 notes)")
     .addInt ("octave", octave, -1, 6, "Octave of the low end of the three-octave range (the low note is the key in this octave; octave 2 with key C = C2 = 48)")
     .addFloat ("gate", gate, 0.05, 0.95, "Note length as a fraction of the time to the next hit")
     .addInt ("velocity", velocity, 1, 127, "Velocity of a normal hit")
     .addInt ("accent", accent, 0, 127, "Velocity added on beats")
     .addFloat ("swing", swing, 0.0, 1.0, "Delay every 2nd step (0-1)")
     .addInt ("bendRange", bendRange, 1, 48, "Pitch bend range in semitones: must match the synth, used for tie slides")
     .addFloat ("glide", glide, 0.0, 4.0, "Length of a tie's slide, in steps")
     .addReadOnly ("currentStep", [this] { return juce::var (currentStep.load()); }, "integer", "Step of the loop being played right now, -1 when stopped")
     .addReadOnly ("lastNote", [this] { return juce::var (lastNote.load()); }, "integer", "Last note played, -1 for none")
     .addReadOnly ("lowNote", [this] { return juce::var (tonality().lowNote); }, "integer", "Lowest MIDI note of the range")
     .addCustom ("selectedPattern", prop ("string", "The pattern shown and played when the timeline is off: A1-D8 or 0-31 (while playing it switches at the next bar)"),
        [this] { return juce::var (timeline::patternName (selectedPattern.load())); },
        [this] (const juce::var& v) { requestPattern (parsePattern (v, kPatterns, "selectedPattern")); });
    return f;
}

juce::var MelodySequencer::describePattern()
{
    PatternData d;
    return patternFields (d).schema();
}

juce::var MelodySequencer::getPattern (int p)
{
    auto d = snapshot (p);
    auto v = patternFields (d).toVar();
    auto* o = v.getDynamicObject();
    o->setProperty ("pattern", timeline::patternName (p));
    o->setProperty ("loopSteps", loopSteps (d));
    o->setProperty ("rhythm", ringText (d));

    // What plays: the notes the engine derives from the rhythm, tonality, harmony and contour.
    const auto ton = tonality();
    const double stepsPerBar = loopSteps (d) / (double) d.bars;
    juce::Array<juce::var> notes;
    for (int k = 0; k < juce::jmax (loopSteps (d), d.ring == 32 ? 32 : 16); ++k)
    {
        const auto n = noteAt (d, ton, k, gate.load(), velocity.load(), accent.load());
        if (n.pitch >= 0)
            notes.add (Obj().add ("step", k).add ("bar", (int) (k / stepsPerBar) + 1).add ("pitch", n.pitch)
                            .add ("name", noteName (n.pitch)).add ("velocity", n.velocity)
                            .add ("lengthSteps", std::round (n.lengthSteps * 100.0) / 100.0));
    }
    o->setProperty ("notes", notes);
    return v;
}

void MelodySequencer::setPattern (int p, const juce::var& patch)
{
    auto d = snapshot (p);
    patternFields (d).apply (patch, { "pattern", "loopSteps", "rhythm", "notes" });
    restore (p, d);
}

bool MelodySequencer::isPatternUsed (int p) const
{
    for (auto& c : patterns[(size_t) p].contour)
        if (c.load() >= 0.0f)
            return true;
    return false;
}

std::vector<Action> MelodySequencer::actions()
{
    return {
        { "new_harmony", "Pick a new chord progression", {}, [this] (int p, const juce::var&) { newHarmony (p, juce::Random::getSystemRandom()); } },
        { "new_melody", "Draw a new random contour", {}, [this] (int p, const juce::var&) { newMelody (p, juce::Random::getSystemRandom()); } },
        { "clear_melody", "Make the whole contour rests", {}, [this] (int p, const juce::var&) { clearMelody (p); } },
        { "shift", "Move the contour and the rhythm ring by some steps",
          Obj().add ("direction", prop ("integer", "Steps to move: +1 right, -1 left (default 1)")),
          [this] (int p, const juce::var& a)
          {
              shiftPattern (p, hasKey (a, "direction") ? asInt (getKey (a, "direction"), "direction") : 1);
          } } };
}
} // namespace sp
