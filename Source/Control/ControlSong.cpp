// The control API: patterns, the timeline (song) and MIDI export. The rest is in ControlApi.cpp.
#include "ControlApi.h"
#include "../PluginProcessor.h"

namespace sp::control
{
namespace
{
const juce::var noProperties = Obj().var();

/** "A1".."D8", a number, or "rest" / -1 / null for a rest clip. */
int clipPattern (const juce::var& v, const sp::Device& d)
{
    const bool negative = (v.isInt() || v.isInt64() || v.isDouble()) && (double) v < 0.0;
    if (v.isVoid() || negative || (v.isString() && v.toString().trim().equalsIgnoreCase ("rest")))
        return timeline::kRest;
    return parsePattern (v, d.numPatterns(), "pattern");
}

juce::StringArray paramIds (const std::vector<timeline::Param>& params)
{
    juce::StringArray ids;
    for (auto& p : params) ids.add (p.id);
    return ids;
}

timeline::Clip clipFromVar (const juce::var& v, const sp::Device& d, const std::vector<timeline::Param>& params)
{
    if (! v.isObject())
        fail ("clips: each clip must be an object like {\"pattern\": \"A1\", \"repeats\": 2}");

    timeline::Clip clip;
    forEachKey (v, [&] (const juce::String& key, const juce::var& value)
    {
        if (key == "pattern")        clip.pattern = clipPattern (value, d);
        else if (key == "repeats")
        {
            clip.repeats = asInt (value, key);
            if (clip.repeats < 1 || clip.repeats > timeline::kMaxRepeats)
                fail ("repeats: must be 1-" + juce::String (timeline::kMaxRepeats));
        }
        else if (key == "values")
        {
            forEachKey (value, [&] (const juce::String& id, const juce::var& x)
            {
                for (size_t i = 0; i < params.size() && i < (size_t) timeline::kMaxParams; ++i)
                {
                    if (params[i].id != id) continue;
                    if (x.isVoid()) { clip.values[i] = timeline::kUnset; return; }     // null = use the device's own value
                    const double n = asNumber (x, "values." + id);
                    if (n < params[i].lo - 1.0e-6 || n > params[i].hi + 1.0e-6)
                        fail ("values." + id + ": must be between " + juce::String (params[i].lo) + " and " + juce::String (params[i].hi)
                              + " (got " + juce::String (n) + ")");
                    clip.values[i] = params[i].clamp ((float) n);
                    return;
                }
                fail ("Unknown clip value \"" + id + "\". This device has: " + paramIds (params).joinIntoString (", "));
            });
        }
        else if (key != "startBeat" && key != "lengthBeats" && key != "patternIndex")        // shown when reading, ignored when writing
            fail ("clips[]: unknown key \"" + key + "\". Use pattern, repeats, values");
    });
    return clip;
}
} // namespace

juce::var Api::trackToVar (sp::Device& d) const
{
    const auto& params = d.getParams();
    const double bar = proc.barBeats();
    juce::Array<juce::var> clips;
    double start = 0.0;
    int i = 0;
    for (auto& c : d.track.getClips())
    {
        Obj values;
        for (size_t p = 0; p < params.size() && p < (size_t) timeline::kMaxParams; ++p)
            if (timeline::isSet (c.values[p]))
                values.add (params[p].id, (double) c.values[p]);
        const double len = d.clipBeats (i++, bar);
        clips.add (Obj().add ("pattern", c.pattern < 0 ? juce::String ("rest") : timeline::patternName (c.pattern))
                        .add ("repeats", c.repeats).add ("values", values)
                        .add ("startBeat", start).add ("lengthBeats", len));
        start += len;
    }

    juce::StringArray lanes;
    for (int l : d.track.shownLanes)
        if (l >= 0 && l < (int) params.size())
            lanes.add (params[(size_t) l].id);
    return Obj().add ("lengthBeats", start).add ("shownLanes", arrayOf (lanes)).add ("clips", clips);
}

//==============================================================================
void Api::registerPatternTools()
{
    add ("list_patterns", "The 32 patterns (A1-D8) of a device and whether each has anything in it.",
         Obj().add ("device", devicePropertySchema ("Device name or number"))
              .add ("usedOnly", prop ("boolean", "Only list patterns that are not empty")),
         { "device" }, true, [this] (const juce::var& a)
         {
             auto& d = device (a);
             if (d.numPatterns() == 0) fail ("\"" + d.name + "\" has no patterns");
             const bool usedOnly = hasKey (a, "usedOnly") && asBool (getKey (a, "usedOnly"), "usedOnly");
             juce::Array<juce::var> list;
             for (int p = 0; p < d.numPatterns(); ++p)
                 if (! usedOnly || d.isPatternUsed (p))
                     list.add (Obj().add ("pattern", timeline::patternName (p)).add ("index", p)
                                    .add ("used", d.isPatternUsed (p)).add ("lengthBeats", d.patternBeats (p))
                                    .add ("selected", p == d.currentPattern()));
             return juce::var (list);
         });

    add ("get_pattern",
         "Read one pattern completely. Without `pattern` it reads the selected one. For a melody the answer also lists the notes that result.",
         Obj().add ("device", devicePropertySchema ("Device name or number"))
              .add ("pattern", patternPropertySchema ("A1-D8 or 0-31 (default: the selected pattern)")),
         { "device" }, true, [this] (const juce::var& a)
         {
             auto& d = device (a);
             if (d.numPatterns() == 0) fail ("\"" + d.name + "\" has no patterns");
             return d.getPattern (hasKey (a, "pattern") ? patternOf (d, a) : d.currentPattern());
         });

    add ("set_pattern",
         "Write a pattern. Give only the fields you want to change; the rest stays. Returns the pattern as it is afterwards, so check it. "
         "The fields are listed by list_device_types (\"pattern\"). Wrong values are refused with a message that says what is allowed.",
         Obj().add ("device", devicePropertySchema ("Device name or number"))
              .add ("pattern", patternPropertySchema ("A1-D8 or 0-31"))
              .add ("data", prop ("object", "The fields to set, as returned by get_pattern")),
         { "device", "pattern", "data" }, false, [this] (const juce::var& a)
         {
             auto& d = device (a);
             const int p = patternOf (d, a);
             d.setPattern (p, getKey (a, "data"));
             return d.getPattern (p);
         });

    add ("select_pattern",
         "Show and play a pattern on a device (when the timeline is off). While playing, the change happens at the next bar.",
         Obj().add ("device", devicePropertySchema ("Device name or number")).add ("pattern", patternPropertySchema ("A1-D8 or 0-31")),
         { "device", "pattern" }, false, [this] (const juce::var& a)
         {
             auto& d = device (a);
             d.requestPattern (patternOf (d, a));
             return deviceInfo (d);
         });

    add ("pattern_action",
         "Do something to a pattern: clear, shift, randomize, alter, reverse, transpose ... Each device has its own list "
         "(list_device_types, \"actions\"). Returns the pattern afterwards.",
         Obj().add ("device", devicePropertySchema ("Device name or number"))
              .add ("pattern", patternPropertySchema ("A1-D8 or 0-31"))
              .add ("action", prop ("string", "Action name"))
              .add ("arguments", prop ("object", "Arguments of the action, if it has any")),
         { "device", "pattern", "action" }, false, [this] (const juce::var& a)
         {
             auto& d = device (a);
             const int p = patternOf (d, a);
             const auto name = getKey (a, "action").toString().trim();
             auto actions = d.actions();
             for (auto& act : actions)
                 if (act.name.equalsIgnoreCase (name))
                 {
                     act.run (p, getKey (a, "arguments"));
                     return d.getPattern (p);
                 }
             juce::StringArray names;
             for (auto& act : actions) names.add (act.name);
             fail ("\"" + d.name + "\" has no action \"" + name + "\". Actions: " + names.joinIntoString (", "));
         });

    add ("copy_pattern", "Copy a pattern to another slot, on the same device or on another device of the same type. The target is overwritten.",
         Obj().add ("device", devicePropertySchema ("Source device name or number"))
              .add ("from", patternPropertySchema ("Source pattern A1-D8"))
              .add ("to", patternPropertySchema ("Target pattern A1-D8"))
              .add ("toDevice", devicePropertySchema ("Target device (default: the same device)")),
         { "device", "from", "to" }, false, [this] (const juce::var& a)
         {
             auto& src = device (a);
             auto& dst = hasKey (a, "toDevice") ? device (a, "toDevice") : src;
             if (src.typeId != dst.typeId)
                 fail ("Both devices must be the same type (\"" + src.name + "\" is " + src.typeId + ", \"" + dst.name + "\" is " + dst.typeId + ")");
             const int from = patternOf (src, a, "from"), to = patternOf (dst, a, "to");
             dst.setPattern (to, src.getPattern (from));
             return dst.getPattern (to);
         });

    add ("export_pattern_midi", "Write one pattern as a standard MIDI file (one loop).",
         Obj().add ("device", devicePropertySchema ("Device name or number"))
              .add ("pattern", patternPropertySchema ("A1-D8 or 0-31"))
              .add ("path", prop ("string", "Absolute file path (.mid is added if missing)"))
              .add ("bpm", prop ("number", "Tempo written into the file (default: the current tempo)")),
         { "device", "pattern", "path" }, false, [this] (const juce::var& a)
         {
             auto& d = device (a);
             const int p = patternOf (d, a);
             const auto file = checkedPath (getKey (a, "path"), "mid", "path");
             const double bpm = hasKey (a, "bpm") ? asNumber (getKey (a, "bpm"), "bpm") : proc.currentBpm.load();
             if (bpm < 20.0 || bpm > 999.0) fail ("bpm: must be 20-999");
             file.getParentDirectory().createDirectory();
             d.writeMidiFile (p, bpm, file);
             if (! file.existsAsFile())
                 fail ("Could not write " + file.getFullPathName());
             return Obj().add ("path", file.getFullPathName()).add ("bytes", (int) file.getSize());
         });
}

//==============================================================================
void Api::registerSongTools()
{
    add ("get_timeline", "The song settings (loop section, end marker, start position), the song length and bar length in beats. Check it after changing the arrangement.",
         noProperties, {}, true, [this] (const juce::var&) { return timelineFields().toVar(); });

    add ("update_timeline",
         "Change the song settings: song mode on/off, the LOOP SECTION (loop, loopStart, loopEnd, loopCount: a part of the song that jumps back and plays "
         "loopCount times in total, 0 = forever), the END MARKER (endEnabled, endPosition: silence from there; without it the last clip plays on forever) "
         "and cuePosition. These are different from a clip's `repeats` (set_track). Positions are in beats from the song start (a 4/4 bar = 4 beats). "
         "Read get_guide, section \"Repeats, Loop and End\", for recipes. Turning song mode on gives devices with empty tracks one clip of their selected pattern.",
         timelineFields().schema(), {}, false, [this] (const juce::var& a)
         {
             timelineFields().apply (a);
             return timelineFields().toVar();
         });

    add ("get_track",
         "A device's track in the timeline: its clips in order with start and length in beats, and the parameters a clip can set.",
         Obj().add ("device", devicePropertySchema ("Device name or number")), { "device" }, true, [this] (const juce::var& a)
         {
             auto& d = device (a);
             if (d.numPatterns() == 0) fail ("\"" + d.name + "\" has no track");
             return trackToVar (d);
         });

    add ("set_track",
         "Arrange a device: a track is a row of clips played one after the other. A clip is {pattern, repeats, values}. "
         "`pattern` is A1-D8, or \"rest\" for a bar of silence. `values` changes device parameters while the clip plays "
         "(e.g. {\"gate\": 0.4, \"volume\": 90}; the ids are in list_device_types under clipParameters). "
         "Replaces the whole track unless mode is \"append\". The timeline must be on (update_timeline) to hear it.",
         Obj().add ("device", devicePropertySchema ("Device name or number"))
              .add ("clips", Obj().add ("type", "array").add ("description", "The clips, in play order (at most 256)")
                        .add ("items", objectSchema (Obj().add ("pattern", prop ("string", "A1-D8 or rest"))
                                                          .add ("repeats", prop ("integer", "1-64, default 1: plays this pattern that many times in a row. Not a loop of the song (see update_timeline)"))
                                                          .add ("values", prop ("object", "Parameter values, by id")))))
              .add ("mode", prop ("string", "replace (default) or append"))
              .add ("shownLanes", Obj().add ("type", "array").add ("items", Obj().add ("type", "string"))
                                       .add ("description", "Parameter ids to show as lanes under the track (view only)")),
         { "device" }, false, [this] (const juce::var& a)
         {
             auto& d = device (a);
             if (d.numPatterns() == 0) fail ("\"" + d.name + "\" has no track");
             const auto& params = d.getParams();
             const auto mode = getKey (a, "mode").toString().trim().toLowerCase();
             if (mode.isNotEmpty() && mode != "replace" && mode != "append")
                 fail ("mode: use \"replace\" or \"append\"");

             if (hasKey (a, "clips"))
             {
                 const auto list = getKey (a, "clips");
                 if (! list.isArray()) fail ("clips: expected a list of clips");
                 auto clips = mode == "append" ? d.track.getClips() : std::vector<timeline::Clip>();
                 for (auto& c : *list.getArray())
                     clips.push_back (clipFromVar (c, d, params));
                 if ((int) clips.size() > timeline::kMaxClips)
                     fail ("A track holds at most " + juce::String (timeline::kMaxClips) + " clips");
                 d.track.setClips (clips);
             }
             if (hasKey (a, "shownLanes"))
             {
                 std::vector<int> lanes;
                 for (auto& id : *getKey (a, "shownLanes").getArray())
                 {
                     const auto ids = paramIds (params);
                     const int i = ids.indexOf (id.toString());
                     if (i < 0) fail ("shownLanes: unknown id \"" + id.toString() + "\". This device has: " + ids.joinIntoString (", "));
                     if (std::find (lanes.begin(), lanes.end(), i) == lanes.end()) lanes.push_back (i);
                 }
                 d.track.shownLanes = lanes;
             }
             return trackToVar (d);
         });

    add ("export_song_midi",
         "Write the arranged song (the timeline, from bar 1 to its end) as MIDI: one file with a track per device, or one file per device. "
         "Only devices that have clips are exported. Does not interrupt playback.",
         Obj().add ("path", prop ("string", "One file: the file path (.mid is added if missing). Separate files: the folder."))
              .add ("separate", prop ("boolean", "One file per device, named after it (default false)"))
              .add ("devices", Obj().add ("type", "array").add ("items", devicePropertySchema ("Device name or number"))
                                    .add ("description", "Only these devices (default: all that have clips)")),
         { "path" }, false, [this] (const juce::var& a)
         {
             std::vector<const sp::Device*> chosen;
             if (hasKey (a, "devices"))
             {
                 for (auto& ref : *getKey (a, "devices").getArray())
                     chosen.push_back (&device (Obj().add ("device", ref)));
             }
             else
             {
                 for (auto* d : proc.getDevices())
                     if (d->numPatterns() > 0 && d->track.size() > 0)
                         chosen.push_back (d);
             }
             if (chosen.empty())
                 fail ("Nothing to export: no device has clips yet. Arrange something with set_track first");

             const auto settings = proc.songExportSettings();
             const bool separate = hasKey (a, "separate") && asBool (getKey (a, "separate"), "separate");
             juce::Array<juce::var> files;
             if (separate)
             {
                 const auto folder = checkedPath (getKey (a, "path"), {}, "path");
                 folder.createDirectory();
                 for (auto& f : songexport::writeSeparateFiles (chosen, settings, folder))
                     files.add (f.getFullPathName());
             }
             else
             {
                 const auto file = checkedPath (getKey (a, "path"), "mid", "path");
                 file.getParentDirectory().createDirectory();
                 if (songexport::writeOneFile (chosen, settings, file))
                     files.add (file.getFullPathName());
             }
             if (files.isEmpty())
                 fail ("Could not write the MIDI file(s) to " + getKey (a, "path").toString());
             return Obj().add ("files", files).add ("lengthBeats", songexport::lengthBeats (settings.song)).add ("tempo", settings.bpm);
         });
}
} // namespace sp::control
