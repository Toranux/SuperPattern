// Remote control of the Chord Pattern Sequencer (see Control/Remote.h).
//
// A pattern is a chord per bar (a scale degree and a chord type) and a rhythm of strokes, one letter
// per step, played by a guitar or a piano (a device setting). A style fills in the rhythm for one
// technique; the AI can then change single strokes. A reading also lists the notes of each chord.
#include "../ChordSequencer.h"
#include "../MelodySequencer.h"   // the mode names

namespace sp
{
using namespace chord;
using namespace control;

namespace
{
const juce::StringArray resolutionNames (kResolutionNames, kNumResolutions);
const juce::StringArray instrumentNames (kInstrumentNames, kNumInstruments);
const juce::StringArray typeNames (kChordTypeNames, kNumChordTypes);
const juce::StringArray keyNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
const juce::StringArray modeNames (melody::kModeNames, melody::kNumModes);

juce::StringArray styleIds()
{
    juce::StringArray ids;
    for (int i = 0; i < kNumStyles; ++i) ids.add (kStyles[i].id);
    return ids;
}

const char* kStrokeHelp =
    "One letter per step. D = down strum (all strings / the whole chord), U = up strum (top strings / right hand), "
    "X = muted chuck (guitar) or short stab (piano), M = palm mute (low strings / bass, short), R = rasgueado (four fast strums), "
    "> = rolled up (harp), < = rolled down, B = bass (root), F = alternate bass (the fifth), O = bass an octave up, "
    "T = upper part only (treble strings / right hand), P = pinch (bass + top note), 1-9 = one chord note from the bottom "
    "(past the top they climb on in octaves), - = hold the stroke before, . = rest. A small letter is soft (ghost note).";

int parseStyle (const juce::var& v)
{
    const auto ids = styleIds();
    if (v.isString())
        for (int i = 0; i < kNumStyles; ++i)
            if (v.toString().trim().equalsIgnoreCase (kStyles[i].id) || v.toString().trim().equalsIgnoreCase (kStyles[i].name))
                return i;
    return asChoice (v, ids, "style");
}

FieldList patternFields (PatternData& d)
{
    FieldList f;
    f.addOneOf ("bars", d.bars, { 1, 2, 4, 8 }, "Length of the loop in bars (4/4), one chord per bar")
     .addChoice ("resolution", d.resolution, resolutionNames, "Step size of the rhythm (T = triplets)")
     .addInt ("length", d.length, 1, kMaxSteps, "Steps in the rhythm; it repeats over the bars and starts again with the loop")
     .addBool ("sustain", d.sustain, "Let ring: notes sound on until a rest, a muted stroke, a new chord or the same note again. "
                                     "Off: each stroke ends (gate) before the next one")
     .addCustom ("rhythm", Obj().add ("type", "string").add ("maxLength", kMaxSteps)
                     .add ("description", juce::String (kStrokeHelp) + " Writing it also sets length to its number of letters."),
        [&d] { return juce::var (juce::String (d.rhythm, (size_t) juce::jlimit (1, kMaxSteps, d.length))); },
        [&d] (const juce::var& v)
        {
            const auto s = v.toString();
            if (s.isEmpty() || s.length() > kMaxSteps)
                fail ("rhythm: expected 1-" + juce::String (kMaxSteps) + " stroke letters, e.g. \"D-Du-uDu\"");
            for (int i = 0; i < s.length(); ++i)
                if (! isStroke (s[i]))
                    fail ("rhythm: \"" + juce::String::charToString (s[i]) + "\" at position " + juce::String (i)
                          + " is not a stroke. Use " + juce::String (kStrokeLetters) + " (small letters = soft)");
            for (int i = 0; i < kMaxSteps; ++i)
                d.rhythm[i] = i < s.length() ? (char) s[i] : '.';
            d.length = s.length();
        })
     .addCustom ("chords", Obj().add ("type", "array")
                     .add ("items", Obj().add ("type", juce::Array<juce::var> { "integer", "object" })
                                         .add ("description", "A scale degree 0-6, or {\"degree\": 0-6, \"type\": chord type}")
                                         .add ("properties", Obj().add ("degree", prop ("integer", "Scale degree 0-6 (0 = I, 4 = V, 5 = vi ...)"))
                                                                  .add ("type", Obj().add ("type", "string").add ("enum", arrayOf (typeNames))
                                                                                     .add ("description", "Chord type, built from the scale"))))
                     .add ("description", "Chord of each bar, up to 8. A number keeps the bar's chord type. Reading also gives "
                                          "the chord name and roman numeral (in the device's key)."),
        [&d]
        {
            juce::Array<juce::var> a;
            for (int i = 0; i < kMaxBars; ++i)
                a.add (Obj().add ("bar", i + 1).add ("degree", d.chords[i]).add ("type", typeNames[d.types[i]]));
            return juce::var (a);
        },
        [&d] (const juce::var& v)
        {
            if (! v.isArray() || v.size() < 1 || v.size() > kMaxBars)
                fail ("chords: expected 1-" + juce::String (kMaxBars) + " chords");
            for (int i = 0; i < v.size(); ++i)
            {
                const auto what = "chords[" + juce::String (i) + "]";
                const auto degree = v[i].isObject() ? getKey (v[i], "degree") : v[i];
                if (! degree.isVoid())
                {
                    const int c = asInt (degree, what);
                    if (c < 0 || c > 6)
                        fail (what + ": scale degree must be 0-6 (got " + juce::String (c) + ")");
                    d.chords[i] = c;
                }
                if (hasKey (v[i], "type"))
                    d.types[i] = asChoice (getKey (v[i], "type"), typeNames, what + ".type");
            }
        })
     .addCustom ("style", Obj().add ("type", "string").add ("enum", arrayOf (styleIds()))
                     .add ("description", "The technique the pattern was made from. Setting it writes the style's rhythm, resolution, "
                                          "length and sustain (before the other values of the same call). Ids start with g- (guitar) "
                                          "or p- (piano); list_device_types -> reference.styles lists them with their rhythm."),
        [&d] { return juce::var (kStyles[juce::jlimit (0, kNumStyles - 1, d.style)].id); },
        [&d] (const juce::var& v) { ChordSequencer::applyStyle (d, parseStyle (v)); });
    return f;
}
} // namespace

//==============================================================================
FieldList ChordSequencer::settingsFields()
{
    auto f = Device::settingsFields();
    f.addBool ("muted", muted, "Mute: silent, the transport keeps running")
     .addChoice ("instrument", instrument, instrumentNames,
                 "How chords are voiced and played: Guitar (six strings, root on the low string, strums spread over the strings) "
                 "or Piano (bass in the left hand, close chord in the right hand, chords played together)")
     .addChoice ("key", key, keyNames, "Key (root note of the scale)")
     .addChoice ("mode", mode, modeNames, "Scale / mode the chords are built from")
     .addInt ("octave", octave, -2, 2, "Register: moves every chord by octaves (0 = normal)")
     .addInt ("velocity", velocity, 1, 127, "Velocity of a normal stroke (soft strokes play at 60%)")
     .addFloat ("gate", gate, 0.05, 1.0, "Note length as a fraction of the time to the next stroke (when sustain is off)")
     .addFloat ("strum", strum, 0.0, 60.0, "Strum speed: milliseconds between two strings (guitar; a piano plays almost together)")
     .addFloat ("swing", swing, 0.0, 1.0, "Delay every 2nd step (0-1)")
     .addFloat ("humanize", humanize, 0.0, 1.0, "Small changes of timing and velocity, the same on every pass (0 = machine-tight)")
     .addReadOnly ("currentStep", [this] { return juce::var (currentStep.load()); }, "integer", "Step of the loop being played right now, -1 when stopped")
     .addReadOnly ("lastNote", [this] { return juce::var (lastNote.load()); }, "integer", "Last note played, -1 for none")
     .addCustom ("selectedPattern", prop ("string", "The pattern shown and played when the timeline is off: A1-D8 or 0-31 (while playing it switches at the next bar)"),
        [this] { return juce::var (timeline::patternName (selectedPattern.load())); },
        [this] (const juce::var& v) { requestPattern (parsePattern (v, kPatterns, "selectedPattern")); });
    return f;
}

juce::var ChordSequencer::describePattern()
{
    PatternData d;
    return patternFields (d).schema();
}

juce::var ChordSequencer::describeExtra()
{
    juce::Array<juce::var> styles;
    for (int i = 0; i < kNumStyles; ++i)
    {
        const auto& st = kStyles[i];
        styles.add (Obj().add ("id", st.id).add ("name", st.name).add ("instrument", instrumentNames[st.instrument])
                         .add ("category", kCategoryNames[st.instrument][st.category]).add ("rhythm", st.rhythm)
                         .add ("resolution", resolutionNames[st.resolution]).add ("sustain", st.sustain)
                         .add ("description", st.help));
    }
    return Obj().add ("strokes", kStrokeHelp).add ("styles", styles);
}

juce::var ChordSequencer::getPattern (int p)
{
    auto d = snapshot (p);
    auto v = patternFields (d).toVar();
    auto* o = v.getDynamicObject();
    o->setProperty ("pattern", timeline::patternName (p));
    o->setProperty ("loopSteps", loopSteps (d));
    o->setProperty ("styleName", styleName (p));

    // The chords as they sound: name, roman numeral and the notes of the voicing.
    const auto s = setup();
    auto chords = o->getProperty ("chords");
    for (int i = 0; i < kMaxBars; ++i)
    {
        const auto vc = voicing (s, d.chords[i], d.types[i]);
        juce::Array<juce::var> notes;
        for (int n = 0; n < vc.count; ++n) notes.add (noteName (vc.note[n]));
        auto* c = chords[i].getDynamicObject();
        c->setProperty ("name", chordName (s, d.chords[i], d.types[i]));
        c->setProperty ("roman", romanName (s, d.chords[i]));
        c->setProperty ("notes", notes);
    }
    return v;
}

void ChordSequencer::setPattern (int p, const juce::var& patch)
{
    auto d = snapshot (p);
    const auto fields = patternFields (d);
    if (hasKey (patch, "style"))           // the style first: the other values change it
        applyStyle (d, parseStyle (getKey (patch, "style")));
    fields.apply (patch, { "pattern", "loopSteps", "styleName", "style" });
    restore (p, d);
}

bool ChordSequencer::isPatternUsed (int p) const
{
    return ! snapshot (p).isEmpty();
}

std::vector<Action> ChordSequencer::actions()
{
    return {
        { "new_harmony", "Pick a new chord progression (mostly plain chords, a few 7ths / sus / add9)", {},
          [this] (int p, const juce::var&) { newHarmony (p, juce::Random::getSystemRandom()); } },
        { "new_pattern", "Automatic: a random style of the current instrument and a new progression", {},
          [this] (int p, const juce::var&) { newPattern (p, juce::Random::getSystemRandom()); } },
        { "vary", "Change a few strokes of the rhythm (soft / accent, holds, borrowed strokes); an empty rhythm stays empty", {},
          [this] (int p, const juce::var&) { varyRhythm (p, juce::Random::getSystemRandom()); } },
        { "clear", "Make the whole rhythm rests (chords, length and step size stay)", {},
          [this] (int p, const juce::var&) { clearPattern (p); } },
        { "shift", "Rotate the rhythm by some steps",
          Obj().add ("direction", prop ("integer", "+1 one step right, -1 one step left (default 1)")),
          [this] (int p, const juce::var& a) { shiftRhythm (p, hasKey (a, "direction") ? asInt (getKey (a, "direction"), "direction") : 1); } } };
}
} // namespace sp
