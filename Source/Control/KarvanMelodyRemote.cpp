// Remote control of Karvan Melody (see Control/Remote.h).
//
// A pattern is a style (the rhythm, shared with Karvan Drum) and a mode (dastgah, maqam, makam,
// raga ...) played by four parts. Setting the style, mode, section, cycles, complexity or seed writes
// every part again with the generator; the AI can then change single notes, the same as the panel.
// Notes are scale degrees, so they always stay in the mode (quarter tones included).
#include "../KarvanMelody.h"
#include "../KarvanPhrases.h"

namespace sp
{
using namespace karvan;
using namespace karvan::mel;
using namespace control;

namespace
{
const juce::StringArray resolutionNames (kResolutionNames, kNumResolutions);
const juce::StringArray sectionNames (kSectionNames, kNumSections);
const juce::StringArray roleIds (kRoleIds, kParts);
const juce::StringArray keyNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

const char* kNotesHelp =
    "One token per step, separated by spaces. A number is a scale degree of the mode: 0 = the tonic, 1 = the next degree, "
    "7 = the tonic an octave up in a 7-note mode, -1 = the degree below the tonic. After the number: ~ = soft, * = chord "
    "(the degree with the mode's 3rd and 5th above; for the accompaniment), and one ornament letter: g = grace note "
    "(kan, tahrir), t = trill, m = mordent, s = slide (meend, glissando; a pitch bend), r = tremolo (the riz of santur, tar, oud), "
    "l = chromatic (played a semitone under the degree above: the chromatic lower neighbour of dance songs, Baba Karam's G# under A). "
    "- = the note before goes on, . = rest. Example: \"0 . 1 2t - - 4~ 3s 2 - - - . . . .\". "
    "Degrees follow the mode, so quarter tones (koron, half-flats) come by themselves.";

int parseStyle (const juce::var& v)
{
    const int i = findStyle (v.toString());
    if (i >= 0) return i;
    juce::StringArray ids;
    for (int s = 0; s < kNumStyles; ++s) ids.add (kStyles[s].id);
    return asChoice (v, ids, "style");
}

int parseMode (const juce::var& v)
{
    const int i = findMode (v.toString());
    if (i >= 0) return i;
    juce::StringArray ids;
    for (int m = 0; m < kNumModes; ++m) ids.add (kModes[m].id);
    return asChoice (v, ids, "mode");
}

int parseRole (const juce::String& key, const juce::String& what)
{
    const int r = roleIds.indexOf (key.trim().toLowerCase());
    if (r < 0)
        fail (what + ": unknown part \"" + key + "\". Use one of: " + roleIds.joinIntoString (", "));
    return r;
}

int parseInstrument (const juce::var& v, int role, const juce::String& what)
{
    const auto s = v.toString().trim();
    if (v.isVoid() || s.isEmpty() || s.equalsIgnoreCase ("none"))
        return -1;
    const int i = findInstrument (s);
    juce::StringArray allowed;
    for (int k = 0; k < kNumInstruments; ++k)
        if ((kInstruments[k].roles >> role & 1u) != 0) allowed.add (kInstruments[k].id);
    if (i < 0 || (kInstruments[i].roles >> role & 1u) == 0)
        fail (what + ": \"" + s + "\" can't play the " + juce::String (kRoleNames[role]).toLowerCase() + ". Use one of: "
              + allowed.joinIntoString (", ") + " (or \"none\")");
    return i;
}

juce::String notesOf (const PatternData& d, int r)
{
    juce::StringArray t;
    for (int i = 0; i < d.totalSteps(); ++i)
    {
        const char ev = d.events[r][i];
        if (! isOnset (ev)) { t.add (juce::String::charToString (ev == '-' ? '-' : '.')); continue; }
        juce::String s (d.degrees[r][i]);
        if (ev == 'n' || ev == 'c') s << "~";
        if (ev == 'C' || ev == 'c') s << "*";
        if (d.ornaments[r][i] != '.') s << juce::String::charToString (d.ornaments[r][i]);
        t.add (s);
    }
    return t.joinIntoString (" ");
}

void setNotes (PatternData& d, int r, const juce::String& text, const juce::String& what)
{
    const auto tokens = juce::StringArray::fromTokens (text, " ,", {});
    if (tokens.size() > d.totalSteps())
        fail (what + ": " + juce::String (tokens.size()) + " steps, but the pattern has " + juce::String (d.totalSteps())
              + " (length x cycles)");
    for (int i = 0; i < kMaxSteps; ++i)
    {
        d.events[r][i] = '.';
        d.ornaments[r][i] = '.';
    }
    for (int i = 0; i < tokens.size(); ++i)
    {
        const auto t = tokens[i].trim();
        if (t == "." || t == "-") { d.events[r][i] = t[0] == '-' ? '-' : '.'; continue; }
        int k = 0;
        if (t[k] == '-' || t[k] == '+') ++k;
        while (k < t.length() && juce::CharacterFunctions::isDigit (t[k])) ++k;
        if (k == 0 || (k == 1 && (t[0] == '-' || t[0] == '+')))
            fail (what + ": \"" + t + "\" at step " + juce::String (i) + " is not a note. " + kNotesHelp);
        const int degree = t.substring (0, k).getIntValue();
        if (degree < -21 || degree > 35)
            fail (what + ": degree " + juce::String (degree) + " at step " + juce::String (i) + " is out of range (-21 to 35)");
        bool soft = false, chord = false;
        char orn = '.';
        for (int j = k; j < t.length(); ++j)
        {
            const auto c = t[j];
            if (c == '~') soft = true;
            else if (c == '*') chord = true;
            else if (c < 128 && c != '.' && isOrnament ((char) c)) orn = (char) c;
            else fail (what + ": \"" + t + "\" at step " + juce::String (i) + ": unknown mark \"" + juce::String::charToString (c)
                       + "\". Use ~ (soft), * (chord) or an ornament letter g t m s r l");
        }
        d.events[r][i] = chord ? (soft ? 'c' : 'C') : (soft ? 'n' : 'N');
        d.degrees[r][i] = degree;
        d.ornaments[r][i] = orn;
    }
}

FieldList generatorFields (PatternData& d)
{
    juce::StringArray styles, modes;
    for (int s = 0; s < kNumStyles; ++s) styles.add (kStyles[s].id);
    for (int m = 0; m < kNumModes; ++m) modes.add (kModes[m].id);
    FieldList f;
    f.addCustom ("style", Obj().add ("type", "string").add ("enum", arrayOf (styles))
                     .add ("description", "The rhythm (id or name), the same styles as karvan-drum. A style of another tradition (region and group) "
                                          "also brings that tradition's mode and instruments; within the same group they stay. Writes the pattern."),
        [&d] { return juce::var (kStyles[juce::jlimit (0, kNumStyles - 1, d.style)].id); },
        [&d] (const juce::var& v)
        {
            const int s = parseStyle (v);
            KarvanMelody::applyStyle (d, s, ! KarvanMelody::sameTradition (s, d.style));
        })
     .addCustom ("mode", Obj().add ("type", "string").add ("enum", arrayOf (modes))
                     .add ("description", "The mode the notes come from (id or name): a Persian dastgah or avaz (shur, homayun, segah, "
                                          "chahargah, mahur, dashti ...), an Arabic maqam (bayati, rast, hijaz, saba ...), a Turkish makam, "
                                          "a Greek dromos, a mugham, a maqom or a raga. reference.modes lists them with their cents. Writes the pattern."),
        [&d] { return juce::var (kModes[juce::jlimit (0, kNumModes - 1, d.mode)].id); },
        [&d] (const juce::var& v) { d.mode = parseMode (v); })
     .addChoice ("section", d.section, sectionNames,
                 "What the pattern is for. Groove: phrases that ask and answer. Variation: busier, higher. Fill: the last cycle ends in a "
                 "run that lands home. Break: one long note, a run back in. Intro: accompaniment and drone first, then the lead with long "
                 "sliding notes (like a taqsim or alap). Ending: a cadence to the stop note, everyone together, then silence.")
     .addOneOf ("cycles", d.cycles, { 1, 2, 4 }, "How many times the cycle is written out (phrases ask and answer across them). Long cycles allow fewer")
     .addFloat ("complexity", d.complexity, 0.0, 1.0, "How busy the generator plays: more notes, ornaments and sequences. Modes with learned phrases: below 0.3 the lead moves in quarters, above in eighths; ornaments grow with it")
     .addInt ("seed", d.seed, 0, 99999999, "The generator's random seed: the same settings and seed always give the same melody");
    return f;
}

FieldList playFields (PatternData& d)
{
    FieldList f;
    f.addChoice ("resolution", d.resolution, resolutionNames, "Step size (T = triplets); the style sets it")
     .addFloat ("swing", d.swing, 0.0, 1.0, "Delay of every second step")
     .addCustom ("instruments", Obj().add ("type", "object")
                     .add ("description", "Instrument of each part: {\"lead\": \"tar\", \"second\": \"kamancheh\", \"accomp\": \"santur\", \"bass\": \"none\"}. "
                                          "Each sets the register (and whether it can play the tremolo); reference.instruments says which part each can play."),
        [&d]
        {
            Obj o;
            for (int r = 0; r < kParts; ++r)
                o.add (kRoleIds[r], d.instruments[r] >= 0 ? juce::var (kInstruments[d.instruments[r]].id) : juce::var ("none"));
            return o.var();
        },
        [&d] (const juce::var& v)
        {
            if (! v.isObject()) fail ("instruments: expected an object like {\"lead\": \"oud\"}");
            forEachKey (v, [&d] (const juce::String& key, const juce::var& value)
            {
                const int r = parseRole (key, "instruments");
                d.instruments[r] = parseInstrument (value, r, "instruments." + key);
            });
        })
     .addCustom ("play", Obj().add ("type", "object").add ("description", "Which parts play: {\"lead\": true, \"bass\": false}"),
        [&d]
        {
            Obj o;
            for (int r = 0; r < kParts; ++r) o.add (kRoleIds[r], d.on[r]);
            return o.var();
        },
        [&d] (const juce::var& v)
        {
            if (! v.isObject()) fail ("play: expected an object like {\"bass\": false}");
            forEachKey (v, [&d] (const juce::String& key, const juce::var& value) { d.on[parseRole (key, "play")] = asBool (value, "play." + key); });
        })
     .addCustom ("notes", Obj().add ("type", "object")
                     .add ("description", juce::String ("The notes of each part over the whole pattern (all cycles): {\"lead\": \"0 . 1 2t - -\"}. ") + kNotesHelp),
        [&d]
        {
            Obj o;
            for (int r = 0; r < kParts; ++r) o.add (kRoleIds[r], notesOf (d, r));
            return o.var();
        },
        [&d] (const juce::var& v)
        {
            if (! v.isObject()) fail ("notes: expected an object like {\"lead\": \"0 1 2 -\"}");
            forEachKey (v, [&d] (const juce::String& key, const juce::var& value)
            {
                setNotes (d, parseRole (key, "notes"), value.toString(), "notes." + key);
            });
        });
    return f;
}
} // namespace

//==============================================================================
FieldList KarvanMelody::settingsFields()
{
    auto f = Device::settingsFields();
    f.addBool ("muted", muted, "Mute: silent, the transport keeps running")
     .addChoice ("key", key, keyNames, "The tonic of the mode (e.g. G for Shur on the tar, D for Bayati)")
     .addInt ("octave", octave, -2, 2, "Register of every part, in octaves")
     .addInt ("velocity", velocity, 1, 127, "Velocity of a normal note (soft notes play at 62%)")
     .addFloat ("ornaments", ornaments, 0.0, 1.0, "How many of the written ornaments play: 0 = plain notes, 1 = all")
     .addFloat ("humanize", humanize, 0.0, 1.0, "Small changes of timing and velocity, the same on every pass")
     .addFloat ("gate", gate, 0.1, 1.0, "Note length, a fraction of the time to the next note (1 = legato)")
     .addInt ("speed", speed, 4, 24, "Notes per beat of trills and tremolos")
     .addBool ("microtones", microtones, "Quarter tones (koron, half-flats, commas) as pitch bend before each note. Off: the nearest semitone "
                                         "(for synths that ignore pitch bend)")
     .addInt ("bendRange", bendRange, 1, 24, "The pitch bend range of your synth in semitones (most use 2); must match for correct quarter tones")
     .addBool ("splitChannels", splitChannels, "Each part on its own MIDI channel: lead = channel, second + 1, accompaniment + 2, bass + 3. "
                                              "Needed for quarter tones (pitch bend is per channel)")
     .addCustom ("levels", Obj().add ("type", "object").add ("description", "Volume of each part, 0-1: {\"lead\": 1, \"accomp\": 0.6}"),
        [this]
        {
            Obj o;
            for (int r = 0; r < kParts; ++r) o.add (kRoleIds[r], std::round (levels[(size_t) r].load() * 1000.0) / 1000.0);
            return o.var();
        },
        [this] (const juce::var& v)
        {
            if (! v.isObject()) fail ("levels: expected an object like {\"lead\": 0.8}");
            forEachKey (v, [this] (const juce::String& k, const juce::var& value)
            {
                const double x = asNumber (value, "levels." + k);
                if (x < 0.0 || x > 1.0) fail ("levels." + k + ": must be between 0 and 1");
                levels[(size_t) parseRole (k, "levels")] = (float) x;
            });
        })
     .addCustom ("octaves", Obj().add ("type", "object").add ("description", "Octave of each part on top of its instrument's register, -2 to 2: {\"bass\": -1}"),
        [this]
        {
            Obj o;
            for (int r = 0; r < kParts; ++r) o.add (kRoleIds[r], octaves[(size_t) r].load());
            return o.var();
        },
        [this] (const juce::var& v)
        {
            if (! v.isObject()) fail ("octaves: expected an object like {\"bass\": -1}");
            forEachKey (v, [this] (const juce::String& k, const juce::var& value)
            {
                const int x = asInt (value, "octaves." + k);
                if (x < -2 || x > 2) fail ("octaves." + k + ": must be between -2 and 2");
                octaves[(size_t) parseRole (k, "octaves")] = x;
            });
        })
     .addReadOnly ("currentStep", [this] { return juce::var (currentStep.load()); }, "integer", "Step being played right now, -1 when stopped")
     .addCustom ("selectedPattern", prop ("string", "The pattern shown and played when the timeline is off: A1-D8 or 0-31 (while playing it switches when the playing loop ends)"),
        [this] { return juce::var (timeline::patternName (selectedPattern.load())); },
        [this] (const juce::var& v) { requestPattern (parsePattern (v, kPatterns, "selectedPattern")); });
    return f;
}

juce::var KarvanMelody::describePattern()
{
    PatternData d;
    auto schema = generatorFields (d).schema();
    auto* o = schema.getDynamicObject();
    forEachKey (playFields (d).schema(), [o] (const juce::String& k, const juce::var& v) { o->setProperty (k, v); });
    return schema;
}

juce::var KarvanMelody::describeExtra()
{
    juce::Array<juce::var> modes, instruments, styles;
    for (int m = 0; m < kNumModes; ++m)
    {
        const auto& md = kModes[m];
        juce::Array<juce::var> cents;
        for (int i = 0; i < md.count; ++i) cents.add (md.cents[i]);
        auto mode = Obj().add ("id", md.id).add ("name", md.name).add ("region", kRegions[md.region].id).add ("family", md.family)
                         .add ("cents", cents).add ("shahed", md.shahed).add ("ist", md.ist)
                         .add ("seyir", md.seyir == 0 ? "rising" : md.seyir == 1 ? "falling" : "around the middle").add ("description", md.help)
                         .add ("learned", phraseModel (md.id) != nullptr);
        // A degree that sounds higher going up than coming down (the next note decides when it plays).
        if (md.moving >= 0)
            mode.add ("moving", Obj().add ("degree", md.moving).add ("up", md.up).add ("down", md.down));
        modes.add (mode);
    }
    for (int i = 0; i < kNumInstruments; ++i)
    {
        const auto& in = kInstruments[i];
        juce::Array<juce::var> parts;
        for (int r = 0; r < kParts; ++r) if ((in.roles >> r & 1u) != 0) parts.add (kRoleIds[r]);
        instruments.add (Obj().add ("id", in.id).add ("name", in.name).add ("parts", parts).add ("origin", in.origin)
                              .add ("range", control::noteName (in.lo) + "-" + control::noteName (in.hi))
                              .add ("tremolo", in.tremolo).add ("drone", in.drone));
    }
    for (int s = 0; s < kNumStyles; ++s)
    {
        auto style = Obj().add ("id", kStyles[s].id).add ("name", kStyles[s].name).add ("region", kRegions[kStyles[s].region].id).add ("meter", kStyles[s].meter);
        // Persian styles: how the learned lead plays (song: motifs from dance songs; radif: classical phrases).
        if (const auto* learned = mel::styleModel (kStyles[s].id))
            style.add ("lead", learned->song ? "song" : "radif");
        styles.add (style);
    }
    return Obj().add ("notes", kNotesHelp)
                .add ("parts", "lead (the melody), second (plays the lead's melody its own way: heterophony, or answers it), accomp "
                               "(ostinato on the cycle, chords on the off-beats, or a sustained echo), bass (bass line, or a drone)")
                .add ("rules", "Phrases ask (end on the shahed / ghammaz / vadi) and answer (end on the ist / qarar / Sa). The line moves "
                               "mostly by step, leans on the shahed on the beat, ragas leave out degrees going up or down, dance traditions "
                               "repeat motifs a degree higher or lower. Ornaments by tradition: Persian tahrir, trill and riz; Arabic and "
                               "Turkish grace notes, mordents and slides; Indian meend and kan.")
                .add ("modes", modes).add ("instruments", instruments).add ("styles", styles)
                .add ("learnedFrom", kLearnedFrom);
}

juce::var KarvanMelody::getPattern (int p)
{
    auto d = snapshot (p);
    auto v = generatorFields (d).toVar();
    auto* o = v.getDynamicObject();
    forEachKey (playFields (d).toVar(), [o] (const juce::String& k, const juce::var& x) { o->setProperty (k, x); });
    const auto& st = kStyles[d.style];
    const auto s = setup();
    juce::Array<juce::var> scale;
    for (int i = 0; i <= kModes[d.mode].count; ++i)
        scale.add (pitchName (pitchOf (d, s, 0, i)));
    o->setProperty ("pattern", timeline::patternName (p));
    o->setProperty ("styleName", st.name);
    o->setProperty ("modeName", kModes[d.mode].name);
    o->setProperty ("meter", st.meter);
    o->setProperty ("grouping", d.groupingText());
    o->setProperty ("length", d.length);
    o->setProperty ("totalSteps", d.totalSteps());
    o->setProperty ("beats", patternBeats (p));
    o->setProperty ("scale", scale);
    return v;
}

void KarvanMelody::setPattern (int p, const juce::var& patch)
{
    auto d = snapshot (p);
    const auto gen = generatorFields (d);
    const auto play = playFields (d);
    if (! patch.isObject())
        fail ("Expected an object with pattern values");

    if (hasKey (patch, "style"))
    {
        const int s = parseStyle (getKey (patch, "style"));
        applyStyle (d, s, ! sameTradition (s, d.style));
    }
    const juce::StringArray readOnly { "pattern", "styleName", "modeName", "meter", "grouping", "length", "totalSteps", "beats", "scale" };
    bool writeAgain = false;
    forEachKey (patch, [&] (const juce::String& name, const juce::var&) { writeAgain = writeAgain || gen.keys().contains (name); });
    auto skipForGenerator = play.keys();
    skipForGenerator.addArray (readOnly);
    skipForGenerator.add ("style");
    gen.apply (patch, skipForGenerator);
    if (writeAgain)
        generate (d);
    auto skipForPlay = gen.keys();
    skipForPlay.addArray (readOnly);
    play.apply (patch, skipForPlay);
    restore (p, d);
}

bool KarvanMelody::isPatternUsed (int p) const
{
    return ! snapshot (p).isEmpty();
}

std::vector<Action> KarvanMelody::actions()
{
    return {
        { "generate", "Automatic: write the melody again with a new seed. Optional arguments change the section, complexity or cycles first",
          Obj().add ("section", prop ("string", "Groove, Variation, Fill, Break, Intro or Ending"))
               .add ("complexity", prop ("number", "0-1"))
               .add ("cycles", prop ("integer", "1, 2 or 4")),
          [this] (int p, const juce::var& a)
          {
              auto& pat = patterns[(size_t) p];
              if (hasKey (a, "section"))    pat.section = asChoice (getKey (a, "section"), sectionNames, "section");
              if (hasKey (a, "complexity")) pat.complexity = (float) juce::jlimit (0.0, 1.0, asNumber (getKey (a, "complexity"), "complexity"));
              if (hasKey (a, "cycles"))
              {
                  const int c = asInt (getKey (a, "cycles"), "cycles");
                  if (c != 1 && c != 2 && c != 4) fail ("cycles: must be 1, 2 or 4");
                  pat.cycles = c;
              }
              generateNew (p, juce::Random::getSystemRandom());
          } },
        { "vary", "Change a few notes and ornaments of the lead and second voice; the phrase ends stay", {},
          [this] (int p, const juce::var&) { vary (p, juce::Random::getSystemRandom()); } },
        { "transpose", "Move every note by scale degrees (stays in the mode)",
          Obj().add ("degrees", prop ("integer", "e.g. 1 = one degree up, -7 = an octave down in a 7-note mode")),
          [this] (int p, const juce::var& a)
          {
              if (! hasKey (a, "degrees")) fail ("transpose: give \"degrees\"");
              transpose (p, asInt (getKey (a, "degrees"), "degrees"));
          } },
        { "clear", "Make every part rests (style, mode and instruments stay)", {},
          [this] (int p, const juce::var&) { clearPattern (p); } },
        { "shift", "Rotate every part by some steps",
          Obj().add ("direction", prop ("integer", "+1 one step right, -1 one step left (default 1)")),
          [this] (int p, const juce::var& a) { shiftPattern (p, hasKey (a, "direction") ? asInt (getKey (a, "direction"), "direction") : 1); } } };
}
} // namespace sp
