// Remote control of the Karvan Drum (see Control/Remote.h).
//
// A pattern is a style (a rhythmic cycle of one tradition) played by five parts. Setting the style,
// section, cycles, complexity or seed writes every part again with the generator; the AI can then
// change single strokes, instruments and which parts play, the same as the panel.
#include "../KarvanKit.h"

namespace sp
{
using namespace karvan;
using namespace control;

namespace
{
const juce::StringArray resolutionNames (kResolutionNames, kNumResolutions);
const juce::StringArray sectionNames (kSectionNames, kNumSections);
const juce::StringArray roleIds (kRoleIds, kParts);

const char* kStrokeHelp =
    "One letter per step. D = dum (low, centre of the head), T = tek (high, the edge), K = ka (the other hand), "
    "S = slap, P = pop / open tone (peleng on the tombak, tin on the tabla), J = shake (rings, jingles), "
    "X Y Z = extra sounds an instrument names (the tombak's taragh, rat, khert; silent until the kit gives them a note), "
    "B = dum + tek together (dha), H = dum + pop together (dhin), R = roll (riz; each '-' after it makes it longer; a recorded "
    "roll in the kit plays instead), F = flam (a grace note, then tek; or the kit's recorded flam), - = the roll goes on, . = rest. A small letter is a ghost note: soft, "
    "and the device setting `ornaments` decides how many of them play. Each instrument names these sounds its own "
    "way (list_device_types -> reference.instruments).";

const char* kSectionHelp =
    "What the pattern is for in a song. Groove: the rhythm with light ornaments, every second cycle varied. "
    "Variation: busier, with slaps and short rolls. Fill: the last cycle ends in a fill the way the tradition does it "
    "(tek-ka stream, a riz roll, a tihai for Indian talas, mallet hits and a roll for Balkan drums). Break: the bare "
    "cycle on the drum, the others stop, a pickup leads back. Intro: percussion first, the drums come in. "
    "Ending: everyone stops together on one stroke.";

int parseStyle (const juce::var& v)
{
    const int i = findStyle (v.toString());
    if (i >= 0) return i;
    juce::StringArray ids;
    for (int s = 0; s < kNumStyles; ++s) ids.add (kStyles[s].id);
    return asChoice (v, ids, "style");
}

int parseInstrument (const juce::var& v, int role, const juce::String& what)
{
    const auto s = v.toString().trim();
    if (v.isVoid() || s.isEmpty() || s.equalsIgnoreCase ("none"))
        return -1;
    const int i = findInstrument (s);
    juce::StringArray allowed;
    for (int k = 0; k < kNumInstruments; ++k)
        if (kInstruments[k].role == role) allowed.add (kInstruments[k].id);
    if (i < 0 || kInstruments[i].role != role)
        fail (what + ": \"" + s + "\" is not a " + juce::String (kRoleNames[role]).toLowerCase() + ". Use one of: "
              + allowed.joinIntoString (", ") + " (or \"none\")");
    return i;
}

int parseRole (const juce::String& key, const juce::String& what)
{
    const int r = roleIds.indexOf (key.trim().toLowerCase());
    if (r < 0)
        fail (what + ": unknown part \"" + key + "\". Use one of: " + roleIds.joinIntoString (", "));
    return r;
}

juce::String strokesOf (const PatternData& d, int r)
{
    return juce::String (d.strokes[r], (size_t) d.totalSteps());
}

/** The fields that only change how the pattern plays (no new generation). */
FieldList playFields (PatternData& d)
{
    FieldList f;
    f.addChoice ("resolution", d.resolution, resolutionNames,
                 "Step size (T = triplets). The style sets it; a different one plays the same strokes faster or slower")
     .addFloat ("swing", d.swing, 0.0, 1.0, "Delay of every second step (the Gulf styles swing by themselves)")
     .addCustom ("instruments", Obj().add ("type", "object")
                     .add ("description", "Instrument of each part: {\"drum\": \"tombak\", \"frame\": \"daf\", \"metal\": \"none\" ...}. "
                                          "Only instruments of that part's kind (reference.instruments -> role). The strokes stay; "
                                          "a sound the instrument doesn't have falls back to the closest one."),
        [&d]
        {
            Obj o;
            for (int r = 0; r < kParts; ++r)
                o.add (kRoleIds[r], d.instruments[r] >= 0 ? juce::var (kInstruments[d.instruments[r]].id) : juce::var ("none"));
            return o.var();
        },
        [&d] (const juce::var& v)
        {
            if (! v.isObject()) fail ("instruments: expected an object like {\"drum\": \"darbuka\"}");
            forEachKey (v, [&d] (const juce::String& key, const juce::var& value)
            {
                const int r = parseRole (key, "instruments");
                d.instruments[r] = parseInstrument (value, r, "instruments." + key);
            });
        })
     .addCustom ("play", Obj().add ("type", "object")
                     .add ("description", "Which parts play: {\"drum\": true, \"bass\": false ...}. A part without an instrument is silent anyway. "
                                          "The action `ensemble` sets common choices (full, drums, percussion, one part alone)."),
        [&d]
        {
            Obj o;
            for (int r = 0; r < kParts; ++r) o.add (kRoleIds[r], d.on[r]);
            return o.var();
        },
        [&d] (const juce::var& v)
        {
            if (! v.isObject()) fail ("play: expected an object like {\"drum\": true, \"hands\": false}");
            forEachKey (v, [&d] (const juce::String& key, const juce::var& value)
            {
                d.on[parseRole (key, "play")] = asBool (value, "play." + key);
            });
        })
     .addCustom ("strokes", Obj().add ("type", "object")
                     .add ("description", juce::String ("The strokes of each part over the whole pattern (all cycles): {\"drum\": \"D.T...T.D...T...\"}. ")
                                          + "A shorter text is filled with rests. " + kStrokeHelp),
        [&d]
        {
            Obj o;
            for (int r = 0; r < kParts; ++r) o.add (kRoleIds[r], strokesOf (d, r));
            return o.var();
        },
        [&d] (const juce::var& v)
        {
            if (! v.isObject()) fail ("strokes: expected an object like {\"drum\": \"D.T...T.\"}");
            forEachKey (v, [&d] (const juce::String& key, const juce::var& value)
            {
                const int r = parseRole (key, "strokes");
                const auto s = value.toString();
                if (s.length() > d.totalSteps())
                    fail ("strokes." + key + ": " + juce::String (s.length()) + " letters, but the pattern has "
                          + juce::String (d.totalSteps()) + " steps (length x cycles)");
                for (int i = 0; i < s.length(); ++i)
                    if (! isStroke (s[i]))
                        fail ("strokes." + key + ": \"" + juce::String::charToString (s[i]) + "\" at position " + juce::String (i)
                              + " is not a stroke. Use " + juce::String (kStrokeLetters) + " (small letters = ghost notes)");
                for (int i = 0; i < d.totalSteps(); ++i)
                    d.strokes[r][i] = i < s.length() ? (char) s[i] : '.';
            });
        });
    return f;
}

/** The fields the generator writes the pattern from. */
FieldList generatorFields (PatternData& d)
{
    juce::StringArray ids;
    for (int s = 0; s < kNumStyles; ++s) ids.add (kStyles[s].id);
    FieldList f;
    f.addCustom ("style", Obj().add ("type", "string").add ("enum", arrayOf (ids))
                     .add ("description", "The rhythm (id or name). Setting it takes the style's cycle, step size, swing and instruments "
                                          "(every part plays again) and writes the pattern. list_device_types -> reference.styles lists "
                                          "them by region with meter, tempo and instruments."),
        [&d] { return juce::var (kStyles[juce::jlimit (0, kNumStyles - 1, d.style)].id); },
        [&d] (const juce::var& v) { KarvanDrum::applyStyle (d, parseStyle (v)); })
     .addChoice ("section", d.section, sectionNames, kSectionHelp)
     .addOneOf ("cycles", d.cycles, { 1, 2, 4 }, "How many times the cycle is written out (later cycles are varied). "
                                                 "Long cycles allow fewer: length x cycles is at most 64 steps")
     .addFloat ("complexity", d.complexity, 0.0, 1.0, "0 = the cycle exactly as written. Higher adds the tradition's ornaments (ghost strokes, the ka before a dum, slaps, rolls; Persian: every beat played from 0.5, then the steps in between) and longer fills")
     .addInt ("seed", d.seed, 0, 99999999, "The generator's random seed: the same settings and seed always give the same pattern");
    return f;
}
} // namespace

//==============================================================================
FieldList KarvanDrum::settingsFields()
{
    auto f = Device::settingsFields();
    f.addBool ("muted", muted, "Mute: silent, the transport keeps running")
     .addInt ("velocity", velocity, 1, 127, "Velocity of a normal dum (other sounds and ghost notes are softer)")
     .addFloat ("accent", accent, 0.0, 1.0, "How much the first step of each beat group and of the cycle stands out (0 = every stroke as written, the default)")
     .addFloat ("ornaments", ornaments, 0.0, 1.0, "How many ghost notes (small letters) play: 0 = only the main strokes, 1 = all")
     .addFloat ("humanize", humanize, 0.0, 1.0, "Small changes of timing and velocity, the same on every pass (0 = exactly as written, the default)")
     .addInt ("roll", roll, 4, 16, "Roll speed: strokes per beat (8 = 32nd notes)")
     .addBool ("splitChannels", splitChannels, "Each part on its own MIDI channel: drum = channel, bass = channel + 1, frame + 2, metal + 3, hands + 4")
     .addCustom ("levels", Obj().add ("type", "object").add ("description", "Volume of each part, 0-1: {\"drum\": 1, \"metal\": 0.6}"),
        [this]
        {
            Obj o;
            for (int r = 0; r < kParts; ++r) o.add (kRoleIds[r], std::round (levels[(size_t) r].load() * 1000.0) / 1000.0);
            return o.var();
        },
        [this] (const juce::var& v)
        {
            if (! v.isObject()) fail ("levels: expected an object like {\"drum\": 0.8}");
            forEachKey (v, [this] (const juce::String& key, const juce::var& value)
            {
                const double x = asNumber (value, "levels." + key);
                if (x < 0.0 || x > 1.0) fail ("levels." + key + ": must be between 0 and 1");
                levels[(size_t) parseRole (key, "levels")] = (float) x;
            });
        })
     .addCustom ("noteMap", Obj().add ("type", "object")
                     .add ("description", "The kit: the MIDI note of each sound of an instrument, to match your sampler's pads or keys: "
                                          "{\"tombak\": {\"dum\": [\"D3\", \"D#3\"], \"Peleng\": \"E3\", \"taragh\": null}}. A sound takes one note, "
                                          "a list of up to 4 (alternates: tom1, tom2 ... played in turn), or null (none). Sounds: dum, tek, ka, slap, "
                                          "pop, shake, roll and flam (a recorded roll / flam: R and F play it instead of single strokes), x, y, z "
                                          "(extra sounds an instrument names, e.g. the tombak's taragh, rat, khert), or the instrument's own names. "
                                          "Reading lists the instruments of the shown pattern. Defaults follow General MIDI percussion. "
                                          "{\"reset\": true} goes back to them. The actions import_mpc_program, load_kit and save_kit work with files."),
        [this]
        {
            Obj o;
            const auto d = snapshot (selectedPattern.load());
            for (int r = 0; r < kParts; ++r)
            {
                const int i = d.instruments[r];
                if (i < 0) continue;
                Obj n;
                for (int a = 0; a < kArticulations; ++a)
                {
                    if (soundName (i, a).isEmpty()) continue;
                    const auto v = soundNotes (i, a);
                    juce::Array<juce::var> list;
                    for (int x : v) list.add (x);
                    n.add (kArticulationIds[a], v.empty() ? juce::var() : v.size() == 1 ? juce::var (v[0]) : juce::var (list));
                }
                o.add (kInstruments[i].id, n);
            }
            return o.var();
        },
        [this] (const juce::var& v)
        {
            if (! v.isObject()) fail ("noteMap: expected an object like {\"tombak\": {\"dum\": \"C1\"}}");
            const juce::StringArray artIds (kArticulationIds, kArticulations);
            forEachKey (v, [&] (const juce::String& key, const juce::var& value)
            {
                if (key == "reset") { if (asBool (value, "noteMap.reset")) resetNotes(); return; }
                const int i = findInstrument (key);
                if (i < 0) fail ("noteMap: unknown instrument \"" + key + "\" (see reference.instruments)");
                forEachKey (value, [&] (const juce::String& art, const juce::var& note)
                {
                    // A sound by its id (dum, tek ...) or by the instrument's own name for it (Peleng, Na ...).
                    int a = -1;
                    for (int x = 0; x < kArticulations && a < 0; ++x)
                        if (soundName (i, x).isNotEmpty() && art.equalsIgnoreCase (soundName (i, x)))
                            a = x;
                    if (a < 0)
                        a = asChoice (art, artIds, "noteMap." + key);
                    if (soundName (i, a).isEmpty())
                        fail ("noteMap." + key + "." + art + ": the " + juce::String (kInstruments[i].name) + " has no such sound");
                    std::vector<int> list;
                    const auto what = "noteMap." + key + "." + art;
                    if (note.isArray())
                    {
                        if (note.size() > kAlternates) fail (what + ": at most " + juce::String (kAlternates) + " notes");
                        for (int x = 0; x < note.size(); ++x) list.push_back (parseNote (note[x], what));
                    }
                    else if (! note.isVoid() && ! note.toString().equalsIgnoreCase ("none"))
                        list.push_back (parseNote (note, what));
                    setSoundNotes (i, a, list);
                });
            });
        })
     .addReadOnly ("currentStep", [this] { return juce::var (currentStep.load()); }, "integer", "Step being played right now, -1 when stopped")
     .addCustom ("selectedPattern", prop ("string", "The pattern shown and played when the timeline is off: A1-D8 or 0-31 (while playing it switches when the playing loop ends)"),
        [this] { return juce::var (timeline::patternName (selectedPattern.load())); },
        [this] (const juce::var& v) { requestPattern (parsePattern (v, kPatterns, "selectedPattern")); });
    return f;
}

juce::var KarvanDrum::describePattern()
{
    PatternData d;
    auto schema = generatorFields (d).schema();
    auto* o = schema.getDynamicObject();
    forEachKey (playFields (d).schema(), [o] (const juce::String& k, const juce::var& v) { o->setProperty (k, v); });
    return schema;
}

juce::var KarvanDrum::describeExtra()
{
    juce::Array<juce::var> regions, styles, instruments;
    for (int r = 0; r < kNumRegions; ++r)
    {
        juce::Array<juce::var> groups;
        for (auto* g : kRegions[r].groups) if (g != nullptr && g[0] != 0) groups.add (g);
        regions.add (Obj().add ("id", kRegions[r].id).add ("name", kRegions[r].name).add ("groups", groups).add ("rules", kRegions[r].help));
    }
    for (int s = 0; s < kNumStyles; ++s)
    {
        const auto& st = kStyles[s];
        Obj inst;
        for (int r = 0; r < kParts; ++r)
            if (st.instruments[r][0] != 0) inst.add (kRoleIds[r], st.instruments[r]);
        styles.add (Obj().add ("id", st.id).add ("name", st.name).add ("region", kRegions[st.region].id)
                         .add ("group", kRegions[st.region].groups[st.group]).add ("meter", st.meter)
                         .add ("grouping", st.grouping).add ("resolution", resolutionNames[st.resolution])
                         .add ("cycle", st.skeleton).add ("tempo", juce::Array<juce::var> { st.tempoLo, st.tempoHi })
                         .add ("instruments", inst).add ("description", st.help));
    }
    for (int i = 0; i < kNumInstruments; ++i)
    {
        const auto& in = kInstruments[i];
        Obj sounds;
        for (int a = 0; a < kArticulations; ++a)
            if (soundName (i, a).isNotEmpty()) sounds.add (kArticulationIds[a], soundName (i, a));
        instruments.add (Obj().add ("id", in.id).add ("name", in.name).add ("role", kRoleIds[in.role]).add ("origin", in.origin).add ("sounds", sounds));
    }
    return Obj().add ("strokes", kStrokeHelp).add ("sections", kSectionHelp)
                .add ("parts", "drum (hand drum: tombak, darbuka, tabla ...), bass (dohol, davul, tapan, dhol ...), frame (daf, riq, def ...), "
                               "metal (senj, zang, zil, manjira ...), hands (claps, snaps, spoons, sticks)")
                .add ("regions", regions).add ("styles", styles).add ("instruments", instruments);
}

juce::var KarvanDrum::getPattern (int p)
{
    auto d = snapshot (p);
    auto v = generatorFields (d).toVar();
    auto* o = v.getDynamicObject();
    forEachKey (playFields (d).toVar(), [o] (const juce::String& k, const juce::var& x) { o->setProperty (k, x); });
    const auto& st = kStyles[d.style];
    o->setProperty ("pattern", timeline::patternName (p));
    o->setProperty ("styleName", st.name);
    o->setProperty ("region", kRegions[st.region].name);
    o->setProperty ("meter", st.meter);
    o->setProperty ("grouping", d.groupingText());
    o->setProperty ("length", d.length);
    o->setProperty ("totalSteps", d.totalSteps());
    o->setProperty ("beats", patternBeats (p));
    return v;
}

void KarvanDrum::setPattern (int p, const juce::var& patch)
{
    auto d = snapshot (p);
    const auto gen = generatorFields (d);
    const auto play = playFields (d);
    if (! patch.isObject())
        fail ("Expected an object with pattern values");

    // The style first (it resets the rest), then the generator values, then one generation;
    // the values that only change how it plays (and hand-written strokes) come last.
    if (hasKey (patch, "style"))
        applyStyle (d, parseStyle (getKey (patch, "style")));
    const juce::StringArray readOnly { "pattern", "styleName", "region", "meter", "grouping", "length", "totalSteps", "beats" };
    bool writeAgain = hasKey (patch, "style");
    forEachKey (patch, [&] (const juce::String& key, const juce::var&) { writeAgain = writeAgain || gen.keys().contains (key); });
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

bool KarvanDrum::isPatternUsed (int p) const
{
    return ! snapshot (p).isEmpty();
}

std::vector<Action> KarvanDrum::actions()
{
    return {
        { "generate", "Automatic: write the pattern again with a new seed. Optional arguments change the section, complexity or cycles first",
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
        { "vary", "Change a few ornaments of the drum and frame drum (ghost notes, slaps, short rolls); the cycle itself stays", {},
          [this] (int p, const juce::var&) { vary (p, juce::Random::getSystemRandom()); } },
        { "ensemble", "Which parts play",
          Obj().add ("preset", prop ("string", "full, drums (drum + bass), percussion (frame, metal, hands), or one part alone: drum, bass, frame, metal, hands")),
          [this] (int p, const juce::var& a)
          {
              const auto s = getKey (a, "preset").toString().trim().toLowerCase();
              if (! (s == "full" || s == "drums" || s == "percussion" || roleIds.contains (s)))
                  fail ("preset: use full, drums, percussion, drum, bass, frame, metal or hands");
              setEnsemble (p, s);
          } },
        { "import_mpc_program", "Kit: read an MPC program (.xpm, or a .xty / .xtd track of MPC 3) and give its samples to an instrument's sounds by "
                                "their names (tombak_tom1 -> Tom, peleng -> Peleng, riz -> the recorded roll ...). Several samples of one sound "
                                "become alternates. Returns what was matched and the samples it could not place (set those with noteMap). "
                                "The pattern is not changed.",
          Obj().add ("file", prop ("string", "Full path of the .xpm, .xty or .xtd file"))
               .add ("instrument", prop ("string", "Instrument id (tombak, daf ...) or a part (drum, frame ...) of the pattern")),
          [this] (int p, const juce::var& a)
          {
              const auto path = getKey (a, "file").toString();
              if (path.isEmpty() || ! juce::File::isAbsolutePath (path)) fail ("file: give the full path of an .xpm, .xty or .xtd file");
              auto which = getKey (a, "instrument").toString().trim();
              int inst = findInstrument (which);
              if (inst < 0 && roleIds.contains (which.toLowerCase()))
                  inst = snapshot (p).instruments[roleIds.indexOf (which.toLowerCase())];
              if (inst < 0) fail ("instrument: unknown \"" + which + "\" (an instrument id, or drum / bass / frame / metal / hands)");
              juce::String error;
              const auto samples = readMpcProgram (juce::File (path), error);
              if (samples.empty()) fail (error);
              const auto m = matchSamples (inst, samples);
              for (int s = 0; s < kArticulations; ++s)
                  if (! m.notes[(size_t) s].empty())
                      setSoundNotes (inst, s, m.notes[(size_t) s]);
              if (m.matched == 0)
                  fail ("None of the " + juce::String ((int) samples.size()) + " sample names says which sound it is. Set them with noteMap.");
          } },
        { "load_kit", "Kit: load a .karvankit file (the notes of every sound); instruments it doesn't name play nothing (a kit saved by SuperPattern) or keep theirs (a file without \"others\": \"silent\"). The pattern is not changed.",
          Obj().add ("file", prop ("string", "Full path of the .karvankit file")),
          [this] (int, const juce::var& a)
          {
              const juce::File f (getKey (a, "file").toString());
              if (! f.existsAsFile()) fail ("file: no such file");
              auto k = kit();
              juce::String error;
              if (! kitFromJson (juce::JSON::parse (f), k, error)) fail (error);
              setKit (k);
          } },
        { "save_kit", "Kit: save the notes of every sound as a .karvankit file, to load in other projects. The pattern is not changed.",
          Obj().add ("file", prop ("string", "Full path of the .karvankit file to write"))
               .add ("name", prop ("string", "A name for the kit")),
          [this] (int, const juce::var& a)
          {
              const auto path = getKey (a, "file").toString();
              if (path.isEmpty() || ! juce::File::isAbsolutePath (path)) fail ("file: give a full path");
              const juce::File f (path);
              if (! f.replaceWithText (juce::JSON::toString (kitToJson (kit(), getKey (a, "name").toString()))))
                  fail ("Can't write " + path);
          } },
        { "clear", "Make every part rests (style, instruments and settings stay)", {},
          [this] (int p, const juce::var&) { clearPattern (p); } },
        { "shift", "Rotate every part by some steps",
          Obj().add ("direction", prop ("integer", "+1 one step right, -1 one step left (default 1)")),
          [this] (int p, const juce::var& a) { shiftPattern (p, hasKey (a, "direction") ? asInt (getKey (a, "direction"), "direction") : 1); } } };
}
} // namespace sp
