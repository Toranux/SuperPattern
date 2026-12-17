// Tests of the control API (what AIs use) and of its HTTP server.
// Run with ctest (cmake -DSP_BUILD_TESTS=ON).

#include "PluginProcessor.h"
#include "DrumSequencer.h"
#include "MelodySequencer.h"
#include "MonoSequencer.h"
#include "ChordSequencer.h"
#include "KarvanDrum.h"
#include "KarvanKit.h"
#include "KarvanMelody.h"
#include "Control/ControlApi.h"
#include "Control/ControlServer.h"
#include "Control/LocalHttp.h"
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <thread>

using namespace sp;
using sp::control::Api;
using sp::control::Obj;

static int failures = 0;
#define CHECK(cond) do { if (! (cond)) { ++failures; std::cerr << "FAILED: " #cond "  (" << __FILE__ << ":" << __LINE__ << ")\n"; } } while (0)

namespace
{
juce::var json (const juce::String& text)
{
    juce::var v;
    if (juce::JSON::parse (text, v).failed())
        std::cerr << "bad test JSON: " << text << "\n";
    return v;
}

juce::var call (Api& api, const juce::String& tool, const juce::String& args = "{}")
{
    return api.call (tool, json (args));
}

/** The error message of a call that must fail ("" if it did not fail). */
juce::String errorOf (Api& api, const juce::String& tool, const juce::String& args)
{
    try { api.call (tool, json (args)); }
    catch (const control::ApiError& e) { return e.message; }
    return {};
}

juce::File tempFile (const juce::String& name)
{
    return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("SuperPatternControlTests").getChildFile (name);
}

//==============================================================================
void testCatalog()
{
    SuperPatternProcessor proc;
    Api api (proc);
    const auto catalog = api.catalog();
    CHECK (catalog.isArray() && catalog.size() > 30);

    juce::StringArray names;
    for (auto& t : *catalog.getArray())
    {
        const auto name = t["name"].toString();
        CHECK (! names.contains (name));            // unique
        names.add (name);
        CHECK (t["description"].toString().isNotEmpty());
        CHECK (t["inputSchema"]["type"].toString() == "object");
        CHECK (t["annotations"]["readOnlyHint"].isBool());
    }
    // The names LoopLoopGo uses too, and SuperPattern's own.
    for (auto* must : { "get_guide", "get_status", "get_project", "batch", "play", "stop", "new_project", "open_project",
                        "save_project", "list_recent_projects", "get_settings", "update_settings", "undo", "redo", "screenshot",
                        "add_device", "set_pattern", "set_track", "export_song_midi" })
        CHECK (names.contains (must));

    CHECK (call (api, "get_guide").toString().contains ("middle C = C3 = 60"));
    CHECK (errorOf (api, "no_such_tool", "{}").contains ("Unknown tool"));
    CHECK (errorOf (api, "get_device", "[1, 2]").contains ("must be a JSON object"));    // an array is refused, not a crash
}

void testDeviceTypesDescribeEverything()
{
    SuperPatternProcessor proc;
    Api api (proc);
    const auto types = call (api, "list_device_types");
    CHECK (types.size() == (int) getDeviceTypes().size());
    for (auto& t : *types.getArray())
    {
        CHECK (t["settings"].getDynamicObject()->hasProperty ("channel"));
        CHECK (t["settings"].getDynamicObject()->hasProperty ("selectedPattern"));
        CHECK (t["pattern"].isObject());
        CHECK (t["actions"].size() > 0);
        CHECK (t["clipParameters"].size() > 1);
    }
}

void testRack()
{
    SuperPatternProcessor proc;
    Api api (proc);
    CHECK (call (api, "list_devices").size() == 0);

    const auto d = call (api, "add_device", R"({"type":"drum-pattern","name":"Kit","settings":{"channel":3}})");
    CHECK (d["name"].toString() == "Kit");
    CHECK (d["channel"].operator int() == 3);
    call (api, "add_device", R"({"type":"mono-pattern"})");
    CHECK (call (api, "list_devices").size() == 2);

    // by name (any case), by number, by number as text
    CHECK (call (api, "get_device", R"({"device":"kit"})")["index"].operator int() == 0);
    CHECK (call (api, "get_device", R"({"device":1})")["type"].toString() == "mono-pattern");
    CHECK (call (api, "get_device", R"({"device":"1"})")["type"].toString() == "mono-pattern");
    CHECK (errorOf (api, "get_device", R"({"device":"nope"})").contains ("Devices:"));
    CHECK (errorOf (api, "get_device", R"({"device":9})").contains ("No device number 9"));
    CHECK (errorOf (api, "add_device", R"({"type":"banjo"})").contains ("Types:"));

    // a failed add leaves nothing behind
    CHECK (errorOf (api, "add_device", R"({"type":"drum-pattern","settings":{"channel":99}})").contains ("between 1 and 16"));
    CHECK (call (api, "list_devices").size() == 2);

    call (api, "move_device", R"({"device":"Kit","position":1})");
    CHECK (call (api, "list_devices")[1]["name"].toString() == "Kit");

    // settings: ranges are checked, unknown names are listed
    CHECK (errorOf (api, "update_device", R"({"device":"Kit","settings":{"gate":5}})").contains ("between"));
    CHECK (errorOf (api, "update_device", R"({"device":"Kit","settings":{"volume":5}})").contains ("Valid settings"));
    call (api, "update_device", R"({"device":"Kit","settings":{"gate":0.3,"muted":true,"laneNotes":["C2",null,40]}})");
    auto* drum = dynamic_cast<DrumSequencer*> (proc.getDevices()[1]);
    CHECK (drum != nullptr);
    CHECK (std::abs (drum->gate.load() - 0.3f) < 1.0e-6f);
    CHECK (drum->muted.load());
    CHECK (drum->notes[0].load() == 48 && drum->notes[1].load() == 38 && drum->notes[2].load() == 40);

    // settings that were read can be written back; read-only ones may not change
    auto back = json (R"({"device":"Kit"})");
    back.getDynamicObject()->setProperty ("settings", call (api, "get_device", R"({"device":"Kit"})")["settings"]);
    call (api, "update_device", juce::JSON::toString (back, true));
    CHECK (errorOf (api, "update_device", R"({"device":"Kit","settings":{"playing":true}})").contains ("read only"));

    call (api, "remove_device", R"({"device":"Kit"})");
    CHECK (call (api, "list_devices").size() == 1);
}

void testDrumPatterns()
{
    SuperPatternProcessor proc;
    Api api (proc);
    call (api, "add_device", R"({"type":"drum-pattern","name":"Drums"})");
    auto* drum = dynamic_cast<DrumSequencer*> (proc.getDevices()[0]);

    const auto p = call (api, "set_pattern", R"({"device":"Drums","pattern":"B3","data":{"length":8,"resolution":"1/8","shuffle":true,
        "lanes":[{"lane":0,"levels":"3...3..."},{"lane":2,"levels":"2.2.2.2.","flams":"1......."},
                 {"lane":3,"hits":[{"step":6,"level":"hard","ties":1}]}]}})");
    CHECK (p["pattern"].toString() == "B3");
    CHECK (p["length"].operator int() == 8);
    CHECK (p["resolution"].toString() == "1/8");
    CHECK (p["lanes"][0]["levels"].toString() == "3...3...");
    CHECK (p["lanes"][2]["flams"].toString() == "1.......");
    CHECK (p["lanes"][3]["levels"].toString() == "......3.");
    CHECK (p["lanes"][3]["ties"].toString() == ".......1");

    const int b3 = 1 * 8 + 2;
    const auto d = drum->snapshot (b3);
    CHECK (d.length == 8 && d.shuffle && d.resolution == 4);
    CHECK (d.level[0][0] == 3 && d.level[0][4] == 3 && d.level[0][1] == 0);
    CHECK (d.flam[2][0] && d.tie[3][7] && d.level[3][7] == 0);

    // a partial write leaves the rest alone
    call (api, "set_pattern", R"({"device":"Drums","pattern":"B3","data":{"lanes":[{"lane":0,"hits":[{"step":2,"level":1}]}]}})");
    CHECK (drum->snapshot (b3).level[0][2] == 1 && drum->snapshot (b3).level[0][0] == 3);

    // helpful errors
    CHECK (errorOf (api, "set_pattern", R"({"device":"Drums","pattern":"B3","data":{"lanes":[{"lane":0,"levels":"3?.."}]}})").contains ("unknown character"));
    CHECK (errorOf (api, "set_pattern", R"({"device":"Drums","pattern":"B3","data":{"lanes":[{"lane":0,"hits":[{"step":20}]}]}})").contains ("outside the pattern"));
    CHECK (errorOf (api, "set_pattern", R"({"device":"Drums","pattern":"E1","data":{}})").contains ("no such pattern"));
    CHECK (errorOf (api, "set_pattern", R"({"device":"Drums","pattern":"A1","data":{"lenght":4}})").contains ("Valid settings"));
    CHECK (errorOf (api, "set_pattern", R"({"device":"Drums","pattern":"A1","data":{"resolution":"1/3"}})").contains ("Use one of"));

    // copy, actions, listing
    call (api, "copy_pattern", R"({"device":"Drums","from":"B3","to":"C1"})");
    CHECK (drum->snapshot (16).level[0][4] == 3 && drum->snapshot (16).length == 8);
    call (api, "pattern_action", R"({"device":"Drums","pattern":"C1","action":"clear"})");
    CHECK (! drum->isPatternUsed (16));
    call (api, "pattern_action", R"({"device":"Drums","pattern":"B3","action":"shift","arguments":{"direction":1}})");
    CHECK (drum->snapshot (b3).level[0][1] == 3);
    CHECK (errorOf (api, "pattern_action", R"({"device":"Drums","pattern":"B3","action":"explode"})").contains ("Actions:"));
    CHECK (call (api, "list_patterns", R"({"device":"Drums","usedOnly":true})").size() == 1);

    call (api, "select_pattern", R"({"device":"Drums","pattern":"B3"})");
    CHECK (drum->selectedPattern.load() == b3);
    CHECK (call (api, "get_pattern", R"({"device":"Drums"})")["pattern"].toString() == "B3");

    // a pattern read can be written back unchanged
    const auto before = call (api, "get_pattern", R"({"device":"Drums","pattern":"B3"})");
    auto args = json (R"({"device":"Drums","pattern":"D8"})");
    args.getDynamicObject()->setProperty ("data", before);
    call (api, "set_pattern", juce::JSON::toString (args, true));
    CHECK (drum->snapshot (31).level[0][1] == 3);
}

void testMelody()
{
    SuperPatternProcessor proc;
    Api api (proc);
    call (api, "add_device", R"({"type":"melody-pattern","name":"Lead","settings":{"key":"A","mode":"Minor","octave":2}})");
    auto* mel = dynamic_cast<MelodySequencer*> (proc.getDevices()[0]);
    CHECK (mel->key.load() == 9 && mel->mode.load() == 5);

    const auto p = call (api, "set_pattern", R"({"device":"Lead","pattern":"A1","data":{"bars":2,"resolution":"1/16","ring":16,"hits":4,"rotate":0,
        "ties":0,"arpNotes":1,"harmony":"Whole scale","chords":[0,4],
        "contour":[0.1,0.2,0.3,0.4,0.5,0.6,0.7,0.8,0.9,1.0,0.5,null,0.5,0.5,0.5,0.5]}})");
    CHECK (p["bars"].operator int() == 2);
    CHECK (p["loopSteps"].operator int() == 32);
    CHECK (p["rhythm"].toString().length() == 16);
    CHECK (p["notes"].size() > 0);
    CHECK (p["notes"][0]["name"].toString().isNotEmpty());
    CHECK (p["chords"][1].operator int() == 4);
    CHECK (p["harmony"].toString() == "Whole scale");

    CHECK (errorOf (api, "set_pattern", R"({"device":"Lead","pattern":"A1","data":{"bars":3}})").contains ("one of 1, 2, 4, 8"));
    CHECK (errorOf (api, "set_pattern", R"({"device":"Lead","pattern":"A1","data":{"contour":[2]}})").contains ("0-1"));
    CHECK (errorOf (api, "set_pattern", R"({"device":"Lead","pattern":"A1","data":{"chords":[9]}})").contains ("0-6"));

    call (api, "pattern_action", R"({"device":"Lead","pattern":"A2","action":"clear_melody"})");
    CHECK (! mel->isPatternUsed (1));
    call (api, "pattern_action", R"({"device":"Lead","pattern":"A2","action":"new_melody"})");
    CHECK (mel->isPatternUsed (1));
}

void testMono()
{
    SuperPatternProcessor proc;
    Api api (proc);
    call (api, "add_device", R"({"type":"mono-pattern","name":"Bass","settings":{"curveDest":"Pitch bend","scale":"Dorian","key":"D"}})");
    auto* mono = dynamic_cast<MonoSequencer*> (proc.getDevices()[0]);
    CHECK (mono->curveDest.load() == 2 && mono->scale.load() == 2 && mono->key.load() == 2);

    const auto p = call (api, "set_pattern", R"({"device":"Bass","pattern":"A1","data":{"length":4,"direction":"Ping-pong",
        "steps":[{"note":"C1","velocity":110,"curve":64},{"note":"G1","velocity":90,"tie":true},{"index":3,"note":38,"velocity":70}]}})");
    CHECK (p["length"].operator int() == 4);
    CHECK (p["steps"].size() == 4);
    CHECK (p["steps"][0]["note"].operator int() == 36 && p["steps"][0]["noteName"].toString() == "C1");
    CHECK (p["steps"][1]["tie"].operator bool());
    CHECK (p["steps"][2]["velocity"].operator int() == 0);
    CHECK (p["steps"][3]["note"].operator int() == 38);
    CHECK (p["steps"][1]["curve"].isVoid());
    CHECK (mono->snapshot (0).direction == 2);

    CHECK (errorOf (api, "set_pattern", R"({"device":"Bass","pattern":"A1","data":{"steps":[{"note":"H9"}]}})").contains ("not a MIDI note"));
    CHECK (errorOf (api, "set_pattern", R"({"device":"Bass","pattern":"A1","data":{"steps":[{"velocity":200}]}})").contains ("0-127"));

    call (api, "pattern_action", R"({"device":"Bass","pattern":"A1","action":"transpose","arguments":{"semitones":12}})");
    CHECK (mono->snapshot (0).note[0] == 48);
    CHECK (errorOf (api, "pattern_action", R"({"device":"Bass","pattern":"A1","action":"transpose"})").contains ("semitones"));
}

void testChord()
{
    SuperPatternProcessor proc;
    Api api (proc);
    call (api, "add_device", R"({"type":"chord-pattern","name":"Keys","settings":{"instrument":"Piano","key":"A","mode":"Minor","strum":20}})");
    auto* c = dynamic_cast<ChordSequencer*> (proc.getDevices()[0]);
    CHECK (c != nullptr);
    if (c == nullptr) return;
    CHECK (c->instrument.load() == 1 && c->key.load() == 9 && c->mode.load() == 5 && std::abs (c->strum.load() - 20.0f) < 1.0e-4f);

    // The styles are listed for the AI, with their rhythm.
    bool listed = false;
    const auto types = call (api, "list_device_types");
    for (auto& t : *types.getArray())
        if (t["type"].toString() == "chord-pattern")
            listed = t["reference"]["styles"].size() == chord::kNumStyles && t["reference"]["strokes"].toString().contains ("rasgueado");
    CHECK (listed);

    // A style first, then the other values of the same call change it.
    auto p = call (api, "set_pattern", R"({"device":"Keys","pattern":"A1","data":{"rhythm":"B.T.F.Tx","style":"p-oompah",
        "bars":2,"chords":[0,{"degree":3,"type":"7th"}]}})");
    CHECK (p["style"].toString() == "p-oompah");
    CHECK (p["rhythm"].toString() == "B.T.F.Tx" && p["length"].operator int() == 8);
    CHECK (p["styleName"].toString().isEmpty());                         // edited after the style
    CHECK (p["chords"][0]["name"].toString() == "Am" && p["chords"][1]["name"].toString() == "Dm7");
    CHECK (p["chords"][1]["roman"].toString() == "iv" && p["chords"][1]["notes"].size() == 5);
    CHECK (c->snapshot (0).types[1] == (int) chord::ChordType::Seventh);

    // By name works too; reading back and writing it again changes nothing.
    call (api, "set_pattern", R"({"device":"Keys","pattern":"A2","data":{"style":"Alberti bass"}})");
    CHECK (c->styleName (1) == "Alberti bass");
    auto back = json (R"({"device":"Keys","pattern":"A2"})");
    back.getDynamicObject()->setProperty ("data", call (api, "get_pattern", R"({"device":"Keys","pattern":"A2"})"));
    call (api, "set_pattern", juce::JSON::toString (back, true));
    CHECK (c->styleName (1) == "Alberti bass");

    CHECK (errorOf (api, "set_pattern", R"({"device":"Keys","pattern":"A1","data":{"rhythm":"DQ"}})").contains ("not a stroke"));
    CHECK (errorOf (api, "set_pattern", R"({"device":"Keys","pattern":"A1","data":{"style":"g-banjo"}})").contains ("Use one of"));
    CHECK (errorOf (api, "set_pattern", R"({"device":"Keys","pattern":"A1","data":{"chords":[9]}})").contains ("0-6"));
    CHECK (errorOf (api, "set_pattern", R"({"device":"Keys","pattern":"A1","data":{"chords":[{"type":"Jazz"}]}})").contains ("Use one of"));

    call (api, "pattern_action", R"({"device":"Keys","pattern":"A1","action":"clear"})");
    CHECK (! c->isPatternUsed (0));
    call (api, "pattern_action", R"({"device":"Keys","pattern":"A1","action":"new_pattern"})");
    CHECK (c->isPatternUsed (0) && chord::kStyles[c->snapshot (0).style].instrument == 1);
    call (api, "pattern_action", R"({"device":"Keys","pattern":"A2","action":"shift","arguments":{"direction":-1}})");
    CHECK (c->snapshot (1).rhythm[0] == '4');
}

void testKarvan()
{
    SuperPatternProcessor proc;
    Api api (proc);
    call (api, "add_device", R"({"type":"karvan-drum","name":"Zarb","settings":{"ornaments":0.5,"roll":12,"levels":{"metal":0.3}}})");
    auto* k = dynamic_cast<KarvanDrum*> (proc.getDevices()[0]);
    CHECK (k != nullptr);
    if (k == nullptr) return;
    CHECK (std::abs (k->ornaments.load() - 0.5f) < 1.0e-4f && k->roll.load() == 12 && std::abs (k->levels[3].load() - 0.3f) < 1.0e-4f);

    // The whole catalogue is listed for the AI.
    bool listed = false;
    const auto types = call (api, "list_device_types");
    for (auto& t : *types.getArray())
        if (t["type"].toString() == "karvan-drum")
            listed = t["reference"]["styles"].size() == karvan::kNumStyles && t["reference"]["instruments"].size() == karvan::kNumInstruments
                  && t["reference"]["regions"].size() == karvan::kNumRegions && t["reference"]["strokes"].toString().contains ("riz");
    CHECK (listed);

    // A style writes every part; the generator values make it again; strokes come last.
    auto p = call (api, "set_pattern", R"({"device":"Zarb","pattern":"A1","data":{"style":"Baba Karam","section":"Fill","cycles":2,"complexity":0.8}})");
    CHECK (p["style"].toString() == "fa-babakaram" && p["section"].toString() == "Fill" && p["cycles"].operator int() == 2);
    CHECK (p["meter"].toString().contains ("6/8") && p["totalSteps"].operator int() == 48 && p["grouping"].toString() == "6+6+6+6");
    CHECK (p["instruments"]["drum"].toString() == "tombak" && p["strokes"]["drum"].toString().length() == 48);
    CHECK (k->isPatternUsed (0));

    p = call (api, "set_pattern", R"({"device":"Zarb","pattern":"A2","data":{"style":"ar-maqsum","instruments":{"frame":"daf","metal":"none"},
        "play":{"hands":false},"strokes":{"drum":"D.T.k"}}})");
    CHECK (p["instruments"]["frame"].toString() == "daf" && p["instruments"]["metal"].toString() == "none");
    CHECK (p["strokes"]["drum"].toString() == "D.T.k...........");
    CHECK (! k->snapshot (1).on[4]);

    // Reading back and writing it again changes nothing.
    const auto before = k->snapshot (1);
    auto back = json (R"({"device":"Zarb","pattern":"A2"})");
    back.getDynamicObject()->setProperty ("data", call (api, "get_pattern", R"({"device":"Zarb","pattern":"A2"})"));
    call (api, "set_pattern", juce::JSON::toString (back, true));
    CHECK (std::memcmp (before.strokes, k->snapshot (1).strokes, sizeof (before.strokes)) == 0);

    CHECK (errorOf (api, "set_pattern", R"({"device":"Zarb","pattern":"A1","data":{"style":"polka"}})").contains ("Use one of"));
    CHECK (errorOf (api, "set_pattern", R"({"device":"Zarb","pattern":"A1","data":{"instruments":{"drum":"daf"}}})").contains ("not a drum"));
    CHECK (errorOf (api, "set_pattern", R"({"device":"Zarb","pattern":"A1","data":{"strokes":{"drum":"DQ"}}})").contains ("not a stroke"));
    CHECK (errorOf (api, "set_pattern", R"({"device":"Zarb","pattern":"A1","data":{"strokes":{"cowbell":"D"}}})").contains ("unknown part"));
    CHECK (errorOf (api, "set_pattern", R"({"device":"Zarb","pattern":"A1","data":{"cycles":3}})").contains ("1, 2, 4"));

    // The note map, by sound name, with note names.
    call (api, "update_device", R"({"device":"Zarb","settings":{"noteMap":{"tombak":{"dum":"C1","peleng":40}}}})");
    CHECK (k->soundNotes (karvan::findInstrument ("tombak"), 0) == std::vector<int> ({ 36 }));
    CHECK (errorOf (api, "update_device", R"({"device":"Zarb","settings":{"noteMap":{"tombak":{"boom":36}}}})").contains ("Use one of"));
    call (api, "update_device", R"({"device":"Zarb","settings":{"noteMap":{"reset":true}}})");
    CHECK (k->soundNotes (karvan::findInstrument ("tombak"), 0) == std::vector<int> ({ 64 }));

    // Alternates, none, and the tombak's own sounds.
    call (api, "update_device", R"({"device":"Zarb","settings":{"noteMap":{"tombak":{"Tom":["D3","D#3"],"taragh":"E4","rip":null}}}})");
    const int tombak = karvan::findInstrument ("tombak");
    CHECK (k->soundNotes (tombak, 0) == std::vector<int> ({ 62, 63 }) && k->soundNotes (tombak, karvan::kExtra) == std::vector<int> ({ 76 }));
    CHECK (errorOf (api, "update_device", R"({"device":"Zarb","settings":{"noteMap":{"darbuka":{"x":40}}}})").contains ("no such sound"));

    // Import an MPC program: the names say which sound each sample is.
    const auto xpm = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("karvan_import_test.xpm");
    xpm.replaceWithText (R"(<?xml version="1.0"?><MPCVObject><Program type="Keygroup"><Instruments>
        <Instrument number="1"><LowNote>62</LowNote><HighNote>62</HighNote><Layers><Layer number="1"><SampleName>tombak_tom1</SampleName></Layer></Layers></Instrument>
        <Instrument number="2"><LowNote>63</LowNote><HighNote>63</HighNote><Layers><Layer number="1"><SampleName>tombak_tom2</SampleName></Layer></Layers></Instrument>
        <Instrument number="3"><LowNote>69</LowNote><HighNote>69</HighNote><Layers><Layer number="1"><SampleName>tombak_riz1</SampleName></Layer></Layers></Instrument>
        <Instrument number="4"><LowNote>90</LowNote><HighNote>90</HighNote><Layers><Layer number="1"><SampleName>IRN_ZARB 7</SampleName></Layer></Layers></Instrument>
        </Instruments></Program></MPCVObject>)");
    call (api, "pattern_action", juce::String (R"({"device":"Zarb","pattern":"A1","action":"import_mpc_program","arguments":{"file":")")
                                 + xpm.getFullPathName().replace ("\\", "\\\\") + R"(","instrument":"tombak"}})");
    CHECK (k->soundNotes (tombak, 0) == std::vector<int> ({ 62, 63 }) && k->soundNotes (tombak, karvan::kRoll) == std::vector<int> ({ 69 }));
    xpm.deleteFile();

    // A kit file round trip.
    const auto kitFile = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("karvan_test.karvankit");
    call (api, "pattern_action", juce::String (R"({"device":"Zarb","pattern":"A1","action":"save_kit","arguments":{"name":"Test","file":")")
                                 + kitFile.getFullPathName().replace ("\\", "\\\\") + R"("}})");
    k->resetNotes();
    call (api, "pattern_action", juce::String (R"({"device":"Zarb","pattern":"A1","action":"load_kit","arguments":{"file":")")
                                 + kitFile.getFullPathName().replace ("\\", "\\\\") + R"("}})");
    CHECK (k->soundNotes (tombak, karvan::kRoll) == std::vector<int> ({ 69 }) && k->soundNotes (tombak, 0) == std::vector<int> ({ 62, 63 }));
    kitFile.deleteFile();

    // Actions.
    const int seed = k->snapshot (0).seed;
    call (api, "pattern_action", R"({"device":"Zarb","pattern":"A1","action":"generate","arguments":{"section":"Ending"}})");
    CHECK (k->snapshot (0).seed != seed && k->snapshot (0).section == (int) karvan::Section::Ending);
    call (api, "pattern_action", R"({"device":"Zarb","pattern":"A1","action":"ensemble","arguments":{"preset":"drum"}})");
    CHECK (k->snapshot (0).on[0] && ! k->snapshot (0).on[2]);
    CHECK (errorOf (api, "pattern_action", R"({"device":"Zarb","pattern":"A1","action":"ensemble","arguments":{"preset":"band"}})").contains ("preset"));
    call (api, "pattern_action", R"({"device":"Zarb","pattern":"A1","action":"clear"})");
    CHECK (! k->isPatternUsed (0));
}

void testKarvanMelody()
{
    SuperPatternProcessor proc;
    Api api (proc);
    call (api, "add_device", R"({"type":"karvan-melody","name":"Tar","settings":{"key":"D","bendRange":12,"octaves":{"bass":-1}}})");
    auto* k = dynamic_cast<KarvanMelody*> (proc.getDevices()[0]);
    CHECK (k != nullptr);
    if (k == nullptr) return;
    CHECK (k->key.load() == 2 && k->bendRange.load() == 12 && k->octaves[3].load() == -1 && k->splitChannels.load());

    bool listed = false;
    juce::String babaKaramLead, rengLead, learnedFrom;
    bool hijazMoving = false, yamanLearned = false;
    const auto types = call (api, "list_device_types");
    for (auto& t : *types.getArray())
        if (t["type"].toString() == "karvan-melody")
        {
            listed = t["reference"]["modes"].size() == karvan::mel::kNumModes && t["reference"]["instruments"].size() == karvan::mel::kNumInstruments
                  && t["reference"]["styles"].size() == karvan::kNumStyles;
            for (auto& md : *t["reference"]["modes"].getArray())
            {
                if (md["id"].toString() == "hijaz") hijazMoving = (int) md["moving"]["up"] == 850 && ! (bool) md["learned"];
                if (md["id"].toString() == "yaman") yamanLearned = (bool) md["learned"];
            }
            learnedFrom = t["reference"]["learnedFrom"].toString();
            for (auto& st : *t["reference"]["styles"].getArray())
            {
                if (st["id"].toString() == "fa-babakaram") babaKaramLead = st["lead"].toString();
                if (st["id"].toString() == "fa-reng") rengLead = st["lead"].toString();
            }
        }
    CHECK (listed);
    // Each Persian style says how its lead plays: dance songs the song kind, classical the radif.
    CHECK (babaKaramLead == "song" && rengLead == "radif");
    // Which modes are learned, the moving degrees, and the credits of the learned counts.
    CHECK (hijazMoving && yamanLearned && learnedFrom.contains ("SymbTr") && learnedFrom.contains ("Radif Corpus"));
    CHECK (Api::guide().contains ("`moving` degree"));

    // A style and a mode write the melody; the scale reads back with its quarter tones.
    auto p = call (api, "set_pattern", R"({"device":"Tar","pattern":"A1","data":{"style":"ar-maqsum","mode":"Bayati","section":"Groove","cycles":1}})");
    CHECK (p["mode"].toString() == "bayati" && p["modeName"].toString() == "Bayati" && p["totalSteps"].operator int() == 16);
    CHECK (p["scale"][1].toString().endsWith ("-50"));                    // the half-flat second
    CHECK (p["instruments"]["lead"].toString().isNotEmpty() && k->isPatternUsed (0));

    // Notes as degrees with marks; a reading writes back unchanged.
    p = call (api, "set_pattern", R"({"device":"Tar","pattern":"A1","data":{"notes":{"lead":"0 - 1t 2~ . 3s 4* -1g 2r"},"instruments":{"bass":"none"}}})");
    CHECK (p["notes"]["lead"].toString().startsWith ("0 - 1t 2~ . 3s 4* -1g 2r ."));
    CHECK (p["instruments"]["bass"].toString() == "none");
    const auto d = k->snapshot (0);
    CHECK (d.events[0][3] == 'n' && d.ornaments[0][2] == 't' && d.events[0][6] == 'C' && d.degrees[0][7] == -1);
    auto back = json (R"({"device":"Tar","pattern":"A1"})");
    back.getDynamicObject()->setProperty ("data", call (api, "get_pattern", R"({"device":"Tar","pattern":"A1"})"));
    call (api, "set_pattern", juce::JSON::toString (back, true));
    CHECK (std::memcmp (d.events, k->snapshot (0).events, sizeof (d.events)) == 0);

    CHECK (errorOf (api, "set_pattern", R"({"device":"Tar","pattern":"A1","data":{"mode":"blues"}})").contains ("Use one of"));
    CHECK (errorOf (api, "set_pattern", R"({"device":"Tar","pattern":"A1","data":{"notes":{"lead":"0 x"}}})").contains ("not a note"));
    CHECK (errorOf (api, "set_pattern", R"({"device":"Tar","pattern":"A1","data":{"notes":{"lead":"0q"}}})").contains ("unknown mark"));
    CHECK (errorOf (api, "set_pattern", R"({"device":"Tar","pattern":"A1","data":{"instruments":{"bass":"ney"}}})").contains ("can't play"));

    // A Persian mode: the lead from the learned phrases; the guide says so; Segah has its measured A-koron.
    p = call (api, "set_pattern", R"({"device":"Tar","pattern":"A2","data":{"style":"fa-pishdaramad","mode":"segah","cycles":2}})");
    CHECK (p["notes"]["lead"].toString().isNotEmpty() && k->isPatternUsed (1));
    CHECK (Api::guide().contains ("LEARNED from that music"));
    p = call (api, "set_pattern", R"({"device":"Tar","pattern":"A3","data":{"style":"fa-babakaram"}})");
    CHECK (p["mode"].toString() == "homayun");
    CHECK (Api::guide().contains ("SONG kind"));
    // The chromatic lower neighbour (l) reads and writes like the other ornaments.
    p = call (api, "set_pattern", R"({"device":"Tar","pattern":"A4","data":{"notes":{"lead":"0 -1l 0 ."}}})");
    CHECK (p["notes"]["lead"].toString().startsWith ("0 -1l 0 ."));
    CHECK (k->snapshot (3).ornaments[0][1] == 'l');
    CHECK (std::abs (karvan::mel::kModes[karvan::mel::findMode ("segah")].cents[3] - 500.0f) < 0.1f);

    call (api, "pattern_action", R"({"device":"Tar","pattern":"A1","action":"transpose","arguments":{"degrees":2}})");
    CHECK (k->snapshot (0).degrees[0][0] == 2);
    call (api, "pattern_action", R"({"device":"Tar","pattern":"A1","action":"generate","arguments":{"section":"Ending"}})");
    CHECK (k->snapshot (0).section == (int) karvan::Section::Ending);
    call (api, "pattern_action", R"({"device":"Tar","pattern":"A1","action":"clear"})");
    CHECK (! k->isPatternUsed (0));
}

void testTransportAndSettings()
{
    SuperPatternProcessor proc;
    proc.setOutputDevice ({});
    Api api (proc);
    call (api, "update_settings", R"({"bpm":98.5,"sync":false,"hostOut":true})");
    CHECK (std::abs (proc.internalBpm.load() - 98.5f) < 1.0e-4f);
    CHECK (! proc.syncEnabled.load() && proc.hostOutEnabled.load());
    CHECK (call (api, "get_settings")["bpm"].operator double() == 98.5);
    CHECK (errorOf (api, "update_settings", R"({"bpm":5})").contains ("between"));
    CHECK (errorOf (api, "update_settings", R"({"outputDevice":"No Such Port"})").contains ("not available"));

    call (api, "play");
    CHECK (proc.playAll.load());
    call (api, "stop");
    CHECK (! proc.playAll.load());
    CHECK (call (api, "get_status")["tempo"].isDouble());
    CHECK (call (api, "list_midi_ports").isObject());
}

void testTimelineAndExport()
{
    SuperPatternProcessor proc;
    Api api (proc);
    call (api, "add_device", R"({"type":"drum-pattern","name":"Drums"})");
    call (api, "add_device", R"({"type":"melody-pattern","name":"Lead"})");
    call (api, "set_pattern", R"({"device":"Drums","pattern":"A1","data":{"lanes":[{"lane":0,"levels":"3...3...3...3..."}]}})");

    const auto track = call (api, "set_track", R"({"device":"Drums","shownLanes":["gate"],"clips":[
        {"pattern":"A1","repeats":4},{"pattern":"rest"},{"pattern":"A1","repeats":2,"values":{"gate":0.3,"volume":90}}]})");
    CHECK (track["clips"].size() == 3);
    CHECK (track["clips"][1]["pattern"].toString() == "rest");
    CHECK (std::abs (track["lengthBeats"].operator double() - 28.0) < 1.0e-9);   // 4 bars, a rest bar, 2 bars
    CHECK (track["clips"][2]["values"]["volume"].operator double() == 90.0);
    CHECK (track["shownLanes"][0].toString() == "gate");
    CHECK (std::abs (track["clips"][2]["startBeat"].operator double() - 20.0) < 1.0e-9);

    call (api, "set_track", R"({"device":"Drums","mode":"append","clips":[{"pattern":"A1"}]})");
    CHECK (call (api, "get_track", R"({"device":"Drums"})")["clips"].size() == 4);

    CHECK (errorOf (api, "set_track", R"({"device":"Drums","clips":[{"pattern":"A1","values":{"gate":7}}]})").contains ("between"));
    CHECK (errorOf (api, "set_track", R"({"device":"Drums","clips":[{"pattern":"A1","values":{"cutoff":1}}]})").contains ("Unknown clip value"));
    CHECK (errorOf (api, "set_track", R"({"device":"Drums","clips":[{"pattern":"Z9"}]})").contains ("no such pattern"));

    call (api, "update_timeline", R"({"enabled":true,"loop":true,"loopStart":0,"loopEnd":16,"loopCount":2})");
    CHECK (proc.timelineEnabled.load() && proc.loopCount.load() == 2);
    CHECK (proc.getDevices()[1]->track.size() == 1);        // an empty track was seeded when the timeline went on
    CHECK (call (api, "get_timeline")["loopEnd"].operator double() == 16.0);

    const auto file = tempFile ("song.mid");
    file.deleteFile();
    const auto result = call (api, "export_song_midi", R"({"path":")" + file.getFullPathName().replace ("\\", "\\\\") + R"("})");
    CHECK (file.existsAsFile() && file.getSize() > 50);
    CHECK (result["files"].size() == 1);
    CHECK (errorOf (api, "export_song_midi", R"({"path":"relative.mid"})").contains ("absolute"));

    const auto patternFile = tempFile ("pattern.mid");
    call (api, "export_pattern_midi", R"({"device":"Drums","pattern":"A1","path":")" + patternFile.getFullPathName().replace ("\\", "\\\\") + R"("})");
    CHECK (patternFile.existsAsFile());
    tempFile ("").deleteRecursively();
}

void testProjectAndBatch()
{
    SuperPatternProcessor proc;
    Api api (proc);

    const auto results = call (api, "batch", R"({"calls":[
        {"tool":"add_device","arguments":{"type":"mono-pattern","name":"Bass"}},
        {"tool":"set_pattern","arguments":{"device":"Bass","pattern":"A1","data":{"steps":[{"note":"E1","velocity":100}]}}},
        {"tool":"get_status"}]})");
    CHECK (results.size() == 3 && (bool) results[2]["ok"]);

    const auto failed = call (api, "batch", R"({"calls":[
        {"tool":"get_device","arguments":{"device":"Nope"}},{"tool":"get_status"}]})");
    CHECK (failed.size() == 1 && ! (bool) failed[0]["ok"]);                 // stops at the first error
    CHECK (call (api, "batch", R"({"stopOnError":false,"calls":[{"tool":"get_device","arguments":{"device":"Nope"}},{"tool":"get_status"}]})").size() == 2);

    // everything in one reading, and a full backup that restores
    const auto all = call (api, "get_project", R"({"patterns":true})");
    CHECK (all["devices"][0]["patterns"]["A1"]["steps"][0]["note"].operator int() == 40);
    const auto xml = call (api, "export_project_xml").toString();
    CHECK (xml.startsWith ("<SuperPattern"));
    call (api, "new_project", R"({"discard_changes":true})");
    CHECK (call (api, "list_devices").size() == 0);
    call (api, "import_project_xml", juce::JSON::toString (Obj().add ("xml", xml).var(), true));
    CHECK (call (api, "list_devices").size() == 1);
    CHECK (call (api, "get_pattern", R"({"device":"Bass","pattern":"A1"})")["steps"][0]["note"].operator int() == 40);
    CHECK (errorOf (api, "import_project_xml", R"({"xml":"<nope/>"})").contains ("not a SuperPattern project"));

    const auto file = tempFile ("p.superpattern");
    call (api, "save_project", juce::JSON::toString (Obj().add ("path", file.getFullPathName()).var(), true));
    CHECK (file.existsAsFile());
    call (api, "new_project");                  // just saved: nothing to lose
    call (api, "open_project", juce::JSON::toString (Obj().add ("path", file.getFullPathName()).var(), true));
    CHECK (call (api, "list_devices").size() == 1);
    tempFile ("").deleteRecursively();
}

void testUndoAndUnsavedChanges()
{
    SuperPatternProcessor proc;
    Api api (proc);
    CHECK (! (bool) call (api, "get_status")["unsavedChanges"]);
    CHECK (errorOf (api, "undo", "{}").contains ("Nothing to undo"));

    // one tool = one step; a whole batch = one step
    call (api, "add_device", R"({"type":"drum-pattern","name":"Kit"})");
    call (api, "batch", R"({"calls":[{"tool":"add_device","arguments":{"type":"mono-pattern"}},
                                     {"tool":"update_settings","arguments":{"bpm":101}}]})");
    CHECK (proc.getDevices().size() == 2 && (bool) call (api, "get_status")["unsavedChanges"]);
    call (api, "undo");
    CHECK (proc.getDevices().size() == 1 && std::abs (proc.internalBpm.load() - 120.0f) < 1.0e-4f);
    call (api, "undo");
    CHECK (proc.getDevices().empty() && ! (bool) call (api, "get_status")["unsavedChanges"]);
    call (api, "redo");
    CHECK (proc.getDevices().size() == 1 && proc.getDevices()[0]->name == "Kit");
    CHECK ((bool) call (api, "get_status")["canRedo"]);

    // a project that was restored reads back the same: recording it again is not a new step
    // (otherwise clicking Undo would drop the redo steps). Every device type.
    for (auto& t : getDeviceTypes())
        call (api, "add_device", juce::JSON::toString (Obj().add ("type", t.id).var(), true));
    call (api, "update_device", R"({"device":"Kit","settings":{"gate":0.25}})");
    call (api, "undo");
    CHECK (! proc.checkpoint() && proc.canRedo());
    call (api, "redo");
    CHECK (! proc.checkpoint() && ! proc.canRedo());
    CHECK (std::abs (dynamic_cast<DrumSequencer*> (proc.getDevices()[0])->gate.load() - 0.25f) < 1.0e-6f);

    // the timeline switching patterns while playing is not an edit
    proc.getDevices()[0]->requestPattern (5);
    CHECK (! proc.checkpoint());

    // leaving unsaved changes needs discard_changes
    CHECK (errorOf (api, "new_project", "{}").contains ("discard_changes"));
    const auto file = tempFile ("undo.superpattern");
    const auto path = juce::JSON::toString (Obj().add ("path", file.getFullPathName()).var(), true);
    call (api, "save_project", path);
    CHECK (! (bool) call (api, "get_status")["unsavedChanges"]);
    call (api, "remove_device", R"({"device":"Kit"})");
    CHECK (errorOf (api, "open_project", path).contains ("unsaved changes"));
    call (api, "open_project", juce::JSON::toString (Obj().add ("path", file.getFullPathName()).add ("discard_changes", true).var(), true));
    CHECK (proc.getDevices()[0]->name == "Kit" && ! proc.canUndo());     // opening starts a new history
    call (api, "new_project");
    CHECK (proc.getDevices().empty());
    tempFile ("").deleteRecursively();
}

/** The AI side must follow the plugin. These checks fail when a feature changed and the AI side did not. */
void testAiSideIsUpToDate()
{
    SuperPatternProcessor proc;
    Api api (proc);

    // 1. The guide names every device type.
    const auto guide = Api::guide();
    for (auto& t : getDeviceTypes())
        CHECK (guide.contains (t.id));

    // 2. Every setting and pattern field of every device has a description for the AI.
    const auto types = call (api, "list_device_types");
    for (auto& t : *types.getArray())
        for (auto* group : { "settings", "pattern" })
            control::forEachKey (t[group], [&] (const juce::String& key, const juce::var& schema)
            {
                const bool described = schema["description"].toString().isNotEmpty();
                if (! described) std::cerr << "no description: " << t["type"].toString() << "." << group << "." << key << "\n";
                CHECK (described);
            });
}

//==============================================================================
/** One HTTP request to the local server. */
juce::String http (int port, const juce::String& request)
{
    juce::StreamingSocket s;
    if (! s.connect ("127.0.0.1", port, 3000))
        return {};
    const auto bytes = request.toUTF8();
    s.write (bytes.getAddress(), (int) bytes.sizeInBytes() - 1);
    juce::String reply;
    char buf[4096];
    while (s.waitUntilReady (true, 5000) == 1)
    {
        const int n = s.read (buf, sizeof (buf), false);
        if (n <= 0) break;
        reply += juce::String::fromUTF8 (buf, n);
    }
    return reply;
}

juce::String post (int port, const juce::String& path, const juce::String& body, const juce::String& extra = {})
{
    return http (port, "POST " + path + " HTTP/1.1\r\nHost: 127.0.0.1:" + juce::String (port) + "\r\n" + extra
                           + "Content-Length: " + juce::String ((int) body.toUTF8().sizeInBytes() - 1) + "\r\n\r\n" + body);
}

void testServer()
{
    SuperPatternProcessor proc;
    const int port = control::Server::getPort();
    CHECK (port > 0);
    if (port <= 0)
        return;

    // This thread plays the message thread: the server's calls land in a queue that is drained here.
    std::mutex queueLock;
    std::vector<std::function<void()>> queue;
    control::Server::setRunner ([&] (std::function<void()> job)
    {
        const std::lock_guard<std::mutex> lock (queueLock);
        queue.push_back (std::move (job));
    });

    juce::String health, tools, added, bad, unknown, openapi, foreign, browser;
    juce::String init, oldInit, mcpTools, mcpCall, mcpError, notification, rpcBatch, getMcp, unknownMethod,
                 mcpForeign, mcpBrowser, foreignPath, instance;
    std::atomic<bool> done { false };
    std::thread client ([&]
    {
        auto rpc = [&] (const juce::String& body, const juce::String& path = "/mcp", const juce::String& extra = {})
        {
            return post (port, path, body, extra);
        };
        health  = http (port, "GET /health HTTP/1.1\r\nHost: localhost:" + juce::String (port) + "\r\n\r\n");
        tools   = http (port, "GET /tools HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
        openapi = http (port, "GET /openapi.json HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
        added   = post (port, "/call/add_device", R"({"type":"drum-pattern","name":"Net"})");
        bad     = post (port, "/call/set_pattern", R"({"device":"Net","pattern":"A1","data":{"length":999}})");
        unknown = post (port, "/call/nothing", "{}");
        foreign = http (port, "GET /health HTTP/1.1\r\nHost: evil.example.com\r\n\r\n");
        browser = post (port, "/call/get_status", "{}", "Origin: https://evil.example.com\r\n");

        // MCP
        init          = rpc (R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-03-26","capabilities":{}}})");
        oldInit       = rpc (R"({"jsonrpc":"2.0","id":"a","method":"initialize","params":{"protocolVersion":"1999-01-01"}})");
        mcpTools      = rpc (R"({"jsonrpc":"2.0","id":2,"method":"tools/list"})");
        mcpCall       = rpc (R"({"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"list_devices","arguments":{}}})");
        mcpError      = rpc (R"({"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"get_device","arguments":{"device":"Nope"}}})");
        notification  = rpc (R"({"jsonrpc":"2.0","method":"notifications/initialized"})");
        rpcBatch      = rpc (R"([{"jsonrpc":"2.0","id":5,"method":"ping"},{"jsonrpc":"2.0","method":"notifications/initialized"},
                                {"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"get_status"}}])");
        getMcp        = http (port, "GET /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
        unknownMethod = rpc (R"({"jsonrpc":"2.0","id":7,"method":"sampling/createMessage"})");
        instance      = rpc (R"({"jsonrpc":"2.0","id":8,"method":"ping"})", "/mcp?instance=99");
        mcpForeign    = http (port, "POST /mcp HTTP/1.1\r\nHost: evil.example.com\r\nContent-Length: 2\r\n\r\n{}");
        mcpBrowser    = rpc (R"({"jsonrpc":"2.0","id":9,"method":"ping"})", "/mcp", "Origin: https://evil.example.com\r\n");

        // Nothing answers a foreign host, not even an /mcp/<anything> path: everything stays local.
        foreignPath = http (port, "POST /mcp/" + juce::String::repeatedString ("0", 32)
                                  + " HTTP/1.1\r\nHost: abc.trycloudflare.com\r\nContent-Length: 2\r\n\r\n{}");
        done = true;
    });
    for (int i = 0; ! done.load() && i < 3000; ++i)
    {
        std::vector<std::function<void()>> jobs;
        { const std::lock_guard<std::mutex> lock (queueLock); jobs.swap (queue); }
        for (auto& job : jobs) job();
        juce::Thread::sleep (5);
    }
    client.join();
    control::Server::setRunner ({});

    CHECK (health.contains ("200 OK") && health.contains ("\"app\": \"SuperPattern\""));
    CHECK (tools.contains ("\"add_device\"") && tools.contains ("inputSchema"));
    CHECK (openapi.contains ("\"openapi\": \"3.0.3\"") && openapi.contains ("/call/set_pattern"));
    CHECK (added.contains ("200 OK") && added.contains ("\"ok\": true"));
    CHECK (proc.getDevices().size() == 1 && proc.getDevices()[0]->name == "Net");      // it really happened
    CHECK (bad.contains ("400") && bad.contains ("\"ok\": false") && bad.contains ("between 1 and 64"));
    CHECK (unknown.contains ("400") && unknown.contains ("Unknown tool"));
    CHECK (foreign.contains ("403"));
    CHECK (browser.contains ("403"));

    auto bodyOf = [] (const juce::String& reply) { return json (reply.fromFirstOccurrenceOf ("\r\n\r\n", false, false)); };
    const auto initResult = bodyOf (init)["result"];
    CHECK (initResult["protocolVersion"].toString() == "2025-03-26");
    CHECK (initResult["serverInfo"]["name"].toString() == "superpattern" && initResult["instructions"].toString().contains ("get_guide"));
    CHECK ((bool) initResult["capabilities"]["tools"].isObject());
    CHECK (bodyOf (oldInit)["result"]["protocolVersion"].toString() == "2025-06-18" && bodyOf (oldInit)["id"].toString() == "a");

    // tools/list is the same list as GET /tools
    CHECK (juce::JSON::toString (bodyOf (mcpTools)["result"]["tools"]) == juce::JSON::toString (bodyOf (tools)));

    const auto callResult = bodyOf (mcpCall)["result"];
    CHECK (! (bool) callResult["isError"] && callResult["content"][0]["type"].toString() == "text");
    CHECK (callResult["structuredContent"]["result"][0]["name"].toString() == "Net");   // a list: wrapped in {result}
    const auto errorResult = bodyOf (mcpError)["result"];                                // a tool error is a result
    CHECK ((bool) errorResult["isError"] && errorResult["content"][0]["text"].toString().contains ("No device called"));

    CHECK (notification.startsWith ("HTTP/1.1 202") && notification.fromFirstOccurrenceOf ("\r\n\r\n", false, false).isEmpty());
    const auto batch = bodyOf (rpcBatch);
    CHECK (batch.size() == 2 && (int) batch[0]["id"] == 5 && (int) batch[1]["id"] == 6);
    CHECK (batch[1]["result"]["structuredContent"]["devices"].operator int() == 1);
    CHECK (getMcp.contains ("405"));
    CHECK ((int) bodyOf (unknownMethod)["error"]["code"] == -32601);
    CHECK (bodyOf (instance)["result"].isObject());          // ping needs no instance
    CHECK (mcpForeign.contains ("403") && mcpBrowser.contains ("403"));

    CHECK (foreignPath.contains ("403"));
}

//==============================================================================
/** A stand-in for SuperPattern's server: /health, and /mcp answers {"echo": method} (202 without an id). */
class StandIn : private juce::Thread
{
public:
    StandIn() : juce::Thread ("stand-in")
    {
        for (int p = 7800; p < 7900 && port == 0; p += 10)
            if (socket.createListener (p, "127.0.0.1"))
                port = p;
        startThread();
    }
    ~StandIn() override { signalThreadShouldExit(); socket.close(); stopThread (2000); }
    int port = 0;
    std::atomic<int> posts { 0 };

private:
    void run() override
    {
        while (! threadShouldExit())
        {
            std::unique_ptr<juce::StreamingSocket> c (socket.waitForNextConnection());
            if (c == nullptr) continue;
            juce::String request;
            char buf[4096];
            while (c->waitUntilReady (true, 2000) == 1)
            {
                const int n = c->read (buf, sizeof (buf), false);
                if (n <= 0) break;
                request += juce::String::fromUTF8 (buf, n);
                const auto head = request.upToFirstOccurrenceOf ("\r\n\r\n", false, false);
                const int length = head.fromFirstOccurrenceOf ("Content-Length: ", false, true).getIntValue();
                if (request.contains ("\r\n\r\n") && request.fromFirstOccurrenceOf ("\r\n\r\n", false, false).length() >= length)
                    break;
            }
            int status = 200;
            juce::String body;
            if (request.startsWith ("GET /health"))
                body = R"({"ok":true,"app":"SuperPattern"})";
            else
            {
                ++posts;
                const auto message = json (request.fromFirstOccurrenceOf ("\r\n\r\n", false, false));
                auto echo = [] (const juce::var& m)
                {
                    return Obj().add ("jsonrpc", "2.0").add ("id", m["id"]).add ("result", Obj().add ("echo", m["method"])).var();
                };
                juce::var answer;
                if (message.isArray())
                {
                    juce::Array<juce::var> list;
                    for (auto& m : *message.getArray()) list.add (echo (m));
                    answer = list;
                }
                else if (control::hasKey (message, "id"))
                    answer = echo (message);
                if (answer.isVoid())
                    status = 202;
                else   // pretty, on several lines: the bridge must still write one line
                    body = juce::JSON::toString (answer, false);
            }
            const auto reply = "HTTP/1.1 " + juce::String (status) + " X\r\nContent-Length: " + juce::String ((int) body.getNumBytesAsUTF8())
                             + "\r\nConnection: close\r\n\r\n" + body;
            c->write (reply.toRawUTF8(), (int) reply.getNumBytesAsUTF8());
        }
    }
    juce::StreamingSocket socket;
};

void setEnv (const char* name, const juce::String& value)
{
   #if JUCE_WINDOWS
    _putenv_s (name, value.toRawUTF8());
   #else
    setenv (name, value.toRawUTF8(), 1);
   #endif
}

/** Runs the real "superpattern-mcp --mcp" with these stdin lines; its stdout lines. */
juce::StringArray runBridge (const juce::StringArray& lines)
{
    const auto dir = tempFile ("bridge");
    dir.createDirectory();
    const auto in = dir.getChildFile ("in.txt"), out = dir.getChildFile ("out.txt");
    in.replaceWithText (lines.joinIntoString ("\n") + "\n");
    out.deleteFile();
    juce::String command;
    command << "\"" << SP_BRIDGE_PATH << "\" --mcp < \"" << in.getFullPathName() << "\" > \"" << out.getFullPathName() << "\"";
   #if JUCE_WINDOWS
    command = "\"" + command + "\"";     // cmd /c strips the outer quotes
   #endif
    CHECK (std::system (command.toRawUTF8()) == 0);
    juce::StringArray result;
    result.addLines (out.loadFileAsString());
    result.removeEmptyStrings();
    return result;
}

void testBridge()
{
    const juce::StringArray messages {
        R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18"}})",
        R"({"jsonrpc":"2.0","method":"notifications/initialized"})",
        R"({"jsonrpc":"2.0","id":2,"method":"tools/list"})",
        R"([{"jsonrpc":"2.0","id":3,"method":"ping"},{"jsonrpc":"2.0","id":4,"method":"ping"}])" };

    // Nothing to start and nobody answers: a JSON-RPC error per message that waits for one.
    setEnv ("SUPERPATTERN_APP", tempFile ("no-such-app").getFullPathName());
    {
        StandIn closed;          // takes a free block of ports, then closes it
        setEnv ("SUPERPATTERN_PORT", juce::String (closed.port));
    }
    const auto failed = runBridge ({ messages[0], messages[1] });
    CHECK (failed.size() == 1);
    CHECK ((int) json (failed[0])["error"]["code"] == -32000 && json (failed[0])["error"]["message"].toString().contains ("not found"));

    StandIn server;
    CHECK (server.port > 0);
    setEnv ("SUPERPATTERN_PORT", juce::String (server.port));
    const auto lines = runBridge (messages);
    CHECK (lines.size() == 3);                                   // the notification gets no line
    CHECK ((int) json (lines[0])["id"] == 1 && json (lines[0])["result"]["echo"].toString() == "initialize");
    CHECK ((int) json (lines[1])["id"] == 2 && json (lines[1])["result"]["echo"].toString() == "tools/list");
    CHECK (json (lines[2]).isArray());
    CHECK (server.posts.load() == 4);
    setEnv ("SUPERPATTERN_PORT", "7637");
}
} // namespace

/** Runs one test and names it, so a crash or an exception shows where it happened (stderr is not buffered). */
static void run (const char* name, void (*test)())
{
    std::cerr << "- " << name << std::endl;
    try { test(); }
    catch (const control::ApiError& e) { ++failures; std::cerr << "FAILED: " << name << " threw " << e.message << "\n"; }
    catch (const std::exception& e) { ++failures; std::cerr << "FAILED: " << name << " threw " << e.what() << "\n"; }
    catch (...) { ++failures; std::cerr << "FAILED: " << name << " threw an unknown exception\n"; }
}

int main()
{
    const auto settingsDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("SuperPatternTestSettings2");
    settingsDir.deleteRecursively();
   #if JUCE_WINDOWS
    _putenv_s ("SUPERPATTERN_SETTINGS_DIR", settingsDir.getFullPathName().toRawUTF8());
    _putenv_s ("SUPERPATTERN_CONTROL", "1");
    _putenv_s ("SUPERPATTERN_PORT", "7637");
   #else
    setenv ("SUPERPATTERN_SETTINGS_DIR", settingsDir.getFullPathName().toRawUTF8(), 1);
    setenv ("SUPERPATTERN_CONTROL", "1", 1);
    setenv ("SUPERPATTERN_PORT", "7637", 1);     // not the port a running SuperPattern uses
   #endif

    juce::ScopedJuceInitialiser_GUI juce;

    run ("testCatalog", testCatalog);
    run ("testDeviceTypesDescribeEverything", testDeviceTypesDescribeEverything);
    run ("testRack", testRack);
    run ("testDrumPatterns", testDrumPatterns);
    run ("testMelody", testMelody);
    run ("testMono", testMono);
    run ("testChord", testChord);
    run ("testKarvan", testKarvan);
    run ("testKarvanMelody", testKarvanMelody);
    run ("testTransportAndSettings", testTransportAndSettings);
    run ("testTimelineAndExport", testTimelineAndExport);
    run ("testProjectAndBatch", testProjectAndBatch);
    run ("testUndoAndUnsavedChanges", testUndoAndUnsavedChanges);
    run ("testServer", testServer);
    run ("testBridge", testBridge);
    run ("testAiSideIsUpToDate", testAiSideIsUpToDate);

    if (failures == 0)
        std::cout << "All SuperPattern control tests passed.\n";
    else
        std::cerr << failures << " check(s) failed.\n";
    return failures == 0 ? 0 : 1;
}
