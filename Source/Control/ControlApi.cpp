// The control API: project, transport, routing and rack tools. Patterns and the song are in ControlSong.cpp.
#include "ControlApi.h"
#include "Mcp.h"
#include "../PluginProcessor.h"

namespace sp::control
{
namespace
{
const juce::var noProperties = Obj().var();

juce::StringArray midiNames (const juce::Array<juce::MidiDeviceInfo>& devices)
{
    juce::StringArray n;
    for (auto& d : devices) n.add (d.name);
    return n;
}

/** Fails with the list of valid names when `name` is not one of them. */
void requireOneOf (const juce::String& name, const juce::StringArray& valid, const juce::String& what)
{
    if (name.isNotEmpty() && ! valid.contains (name))
        fail (what + ": \"" + name + "\" is not available. Available: " + (valid.isEmpty() ? juce::String ("(none)") : valid.joinIntoString (", ")));
}
} // namespace

//==============================================================================
Api::Api (SuperPatternProcessor& p) : proc (p)
{
    registerGeneralTools();
    registerRackTools();
    registerPatternTools();
    registerSongTools();
}

void Api::add (const juce::String& name, const juce::String& description, const juce::var& properties,
               const juce::StringArray& required, bool readOnly, std::function<juce::var (const juce::var&)> run)
{
    toolList.push_back ({ name, description, objectSchema (properties, required), readOnly, std::move (run) });
}

const Tool& Api::find (const juce::String& tool) const
{
    for (auto& t : toolList)
        if (t.name == tool)
            return t;

    juce::StringArray names;
    for (auto& t : toolList) names.add (t.name);
    fail ("Unknown tool \"" + tool + "\". Tools: " + names.joinIntoString (", "));
}

juce::var Api::run (const Tool& t, const juce::var& params)
{
    if (! params.isVoid() && params.getDynamicObject() == nullptr)
        fail ("The arguments must be a JSON object");
    return t.run (params.isVoid() ? noProperties : params);
}

juce::var Api::call (const juce::String& tool, const juce::var& params)
{
    const auto& t = find (tool);
    if (t.readOnly)
        return run (t, params);

    // Each call that changes something is one undo step (also when it failed half way).
    struct Checkpoint
    {
        SuperPatternProcessor& p;
        ~Checkpoint() { p.checkpoint(); }
    } checkpoint { proc };
    return run (t, params);
}

juce::var Api::catalog() const
{
    juce::Array<juce::var> list;
    for (auto& t : toolList)
        list.add (Obj().add ("name", t.name).add ("description", t.description).add ("inputSchema", t.inputSchema)
                       .add ("annotations", Obj().add ("readOnlyHint", t.readOnly)));
    return list;
}

//==============================================================================
// Lookups
int Api::indexOf (const sp::Device& d) const
{
    const auto devices = proc.getDevices();
    for (size_t i = 0; i < devices.size(); ++i)
        if (devices[i] == &d) return (int) i;
    return -1;
}

sp::Device& Api::device (const juce::var& params, const juce::String& key) const
{
    const auto ref = getKey (params, key);
    const auto devices = proc.getDevices();
    if (ref.isVoid())
        fail ("Missing \"" + key + "\": give the device's name or its number (see list_devices)");

    auto names = [&]
    {
        juce::StringArray n;
        for (size_t i = 0; i < devices.size(); ++i)
            n.add (juce::String (i) + " = " + devices[i]->name);
        return n.isEmpty() ? juce::String ("the rack is empty, add one with add_device") : n.joinIntoString (", ");
    };

    if (ref.isString() && ! ref.toString().trim().containsOnly ("0123456789"))
    {
        sp::Device* found = nullptr;
        for (auto* d : devices)
        {
            if (! d->name.trim().equalsIgnoreCase (ref.toString().trim())) continue;
            if (found != nullptr)
                fail ("More than one device is called \"" + ref.toString() + "\". Use its number instead (" + names() + ")");
            found = d;
        }
        if (found == nullptr)
            fail ("No device called \"" + ref.toString() + "\". Devices: " + names());
        return *found;
    }

    const int i = asInt (ref, key);
    if (i < 0 || i >= (int) devices.size())
        fail ("No device number " + juce::String (i) + ". Devices: " + names());
    return *devices[(size_t) i];
}

int Api::patternOf (sp::Device& d, const juce::var& params, const juce::String& key) const
{
    if (d.numPatterns() == 0)
        fail ("\"" + d.name + "\" has no patterns");
    if (! hasKey (params, key))
        fail ("Missing \"" + key + "\": a pattern from A1 to D8 (or 0-" + juce::String (d.numPatterns() - 1) + ")");
    return parsePattern (getKey (params, key), d.numPatterns(), key);
}

juce::var Api::devicePropertySchema (const juce::String& description)
{
    return Obj().add ("type", juce::Array<juce::var> { "string", "integer" }).add ("description", description);
}

juce::var Api::patternPropertySchema (const juce::String& description)
{
    return Obj().add ("type", juce::Array<juce::var> { "string", "integer" }).add ("description", description);
}

juce::var Api::deviceInfo (sp::Device& d) const
{
    Obj o;
    o.add ("index", indexOf (d)).add ("name", d.name).add ("type", d.typeId)
     .add ("channel", d.channel.load()).add ("bypass", d.bypass.load()).add ("playing", d.isPlaying.load());
    if (d.numPatterns() > 0)
    {
        juce::Array<juce::var> used;
        for (int p = 0; p < d.numPatterns(); ++p)
            if (d.isPatternUsed (p))
                used.add (timeline::patternName (p));
        o.add ("selectedPattern", timeline::patternName (d.currentPattern())).add ("usedPatterns", used);
    }
    o.add ("clips", d.track.size());
    return o;
}

juce::var Api::describeType (const sp::DeviceType& t) const
{
    auto d = t.create();
    juce::Array<juce::var> actions;
    for (auto& a : d->actions())
        actions.add (Obj().add ("name", a.name).add ("description", a.help)
                          .add ("arguments", a.args.isObject() ? a.args : noProperties));
    juce::Array<juce::var> params;
    for (auto& p : d->getParams())
        params.add (Obj().add ("id", p.id).add ("name", p.name).add ("min", p.lo).add ("max", p.hi)
                         .add ("step", p.step).add ("toggle", p.toggle).add ("values", arrayOf (p.valueNames)));
    auto info = Obj().add ("type", t.id).add ("name", t.displayName).add ("patterns", d->numPatterns())
                     .add ("settings", d->settingsFields().schema())
                     .add ("pattern", d->describePattern())
                     .add ("actions", actions)
                     .add ("clipParameters", params);
    const auto extra = d->describeExtra();
    if (! extra.isVoid())
        info.add ("reference", extra);
    return info;
}

//==============================================================================
// Global settings
FieldList Api::settingsFields()
{
    FieldList f;
    f.addFloat ("bpm", proc.internalBpm, 20.0, 999.0, "Tempo of the built-in transport (used when nothing syncs it)")
     .addBool ("sync", proc.syncEnabled, "Follow the MIDI clock or the host's tempo and transport")
     .addBool ("previewOnSelect", proc.previewOnSelect, "Play a note when a Select button is clicked in the window")
     .addBool ("previewOnNoteChange", proc.previewOnNoteChange, "Play a note when a Note value is changed in the window")
     .addBool ("virtualOut", proc.virtualOutEnabled, "Send MIDI to SuperPattern's own virtual MIDI port")
     .addBool ("hostOut", proc.hostOutEnabled, "Send MIDI to the plugin's MIDI output (To host)")
     .addCustom ("outputDevice", prop ("string", "Name of the MIDI output port to send to (see list_midi_ports), or \"\" for none"),
        [this] { return juce::var (proc.getOutputDeviceName()); },
        [this] (const juce::var& v)
        {
            const auto name = v.toString();
            requireOneOf (name, midiNames (juce::MidiOutput::getAvailableDevices()), "outputDevice");
            proc.setOutputDevice (name);
        })
     .addCustom ("clockInput", prop ("string", "Name of the MIDI input port that carries the clock (see list_midi_ports), or \"\" for none"),
        [this] { return juce::var (proc.getClockInputName()); },
        [this] (const juce::var& v)
        {
            const auto name = v.toString();
            requireOneOf (name, midiNames (juce::MidiInput::getAvailableDevices()), "clockInput");
            proc.setClockInput (name);
        })
     .addInt ("timelineHeight", proc.timelineHeight, 120, 2000, "Height of the timeline panel in pixels (view only)")
     .addFloat ("timelineZoom", proc.timelineZoom, 2.0, 120.0, "Timeline zoom in pixels per beat (view only)");
    return f;
}

FieldList Api::timelineFields()
{
    FieldList f;
    f.addCustom ("enabled", prop ("boolean", "Song mode: every device plays the clips of its track instead of its selected pattern"),
                 [this] { return juce::var (proc.timelineEnabled.load()); },
                 [this] (const juce::var& v)
                 {
                     const bool on = asBool (v, "enabled");
                     if (on) proc.seedEmptyTracks();     // like the Timeline button: empty tracks get their current pattern
                     proc.timelineEnabled = on;
                 })
     .addBool ("loop", proc.timelineLoop, "Loop section on/off. On (default): at loopEnd the song jumps back to loopStart. Off: the song plays once")
     .addDouble ("loopStart", proc.loopStart, 0.0, 100000.0, "Loop section start, beats from the start of the song (default 0)")
     .addDouble ("loopEnd", proc.loopEnd, -1.0, 100000.0, "Loop section end, beats; -1 = the end of the song (default)")
     .addInt ("loopCount", proc.loopCount, 0, 999, "How many times the loop section plays IN TOTAL before the song goes on past loopEnd; 0 = forever (default). This is not the clip repeats")
     .addBool ("endEnabled", proc.endEnabled, "End marker on/off. On: silence from endPosition on (and play stops when running on the built-in tempo). Off: tracks keep playing their last clip forever")
     .addDouble ("endPosition", proc.endPosition, -1.0, 100000.0, "End marker position, beats; -1 = the end of the song")
     .addBool ("fitToHost", proc.fitToHost, "With a host loop range: fit the loop passes into it")
     .addDouble ("cuePosition", proc.cuePosition, 0.0, 100000.0, "Where the song starts when play is pressed, in beats")
     .addReadOnly ("songLengthBeats", [this] { return juce::var (proc.songLength()); }, "number", "Length of the longest track in beats")
     .addReadOnly ("barBeats", [this] { return juce::var (proc.barBeats()); }, "number", "Beats per bar (from the time signature)");
    return f;
}

juce::var Api::status() const
{
    const auto source = proc.clockDriven.load() ? "midi-clock" : proc.hostDriven.load() ? "host" : proc.playAll.load() ? "internal" : "stopped";
    return Obj().add ("version", juce::String (SP_VERSION_STRING))
                .add ("playing", proc.transportPlaying.load())
                .add ("transportSource", source)
                .add ("tempo", proc.currentBpm.load())
                .add ("timeSignature", juce::String (proc.timeSigNum.load()) + "/" + juce::String (proc.timeSigDen.load()))
                .add ("songPositionBeats", proc.songPosition.load())
                .add ("loopPass", proc.loopPass.load())
                .add ("songEnded", proc.songEnded.load())
                .add ("songLengthBeats", proc.songLength())
                .add ("timelineEnabled", proc.timelineEnabled.load())
                .add ("devices", (int) proc.getDevices().size())
                .add ("maxDevices", SuperPatternProcessor::kMaxDevices)
                .add ("projectFile", proc.getProjectFile().getFullPathName())
                .add ("unsavedChanges", proc.hasUnsavedChanges())
                .add ("canUndo", proc.canUndo())
                .add ("canRedo", proc.canRedo())
                .add ("virtualPort", Obj().add ("name", proc.getVirtualPortName()).add ("available", proc.hasVirtualPort())
                                          .add ("enabled", proc.virtualOutEnabled.load()))
                .add ("outputDevice", proc.getOutputDeviceName())
                .add ("clockInput", proc.getClockInputName())
                .add ("hostOut", proc.hostOutEnabled.load());
}

juce::var Api::project (bool withPatterns)
{
    juce::Array<juce::var> devices;
    for (auto* d : proc.getDevices())
    {
        auto info = deviceInfo (*d);
        auto* o = info.getDynamicObject();
        o->setProperty ("settings", d->getSettings());
        if (d->numPatterns() > 0)
        {
            o->setProperty ("track", trackToVar (*d));
            if (withPatterns)
            {
                Obj patterns;
                for (int p = 0; p < d->numPatterns(); ++p)
                    if (d->isPatternUsed (p))
                        patterns.add (timeline::patternName (p), d->getPattern (p));
                o->setProperty ("patterns", patterns);
            }
        }
        devices.add (info);
    }
    return Obj().add ("status", status()).add ("settings", settingsFields().toVar())
                .add ("timeline", timelineFields().toVar()).add ("devices", devices);
}

juce::File Api::checkedPath (const juce::var& path, const juce::String& extension, const juce::String& what)
{
    const auto text = path.toString().trim();
    if (text.isEmpty())
        fail ("Missing \"" + what + "\": an absolute file path");
    if (! juce::File::isAbsolutePath (text))
        fail (what + ": must be an absolute path (got \"" + text + "\")");
    juce::File f (text);
    if (extension.isNotEmpty() && ! f.hasFileExtension (extension))
        f = f.withFileExtension (extension);
    return f;
}

juce::var Api::batch (const juce::var& params)
{
    const auto calls = getKey (params, "calls");
    if (! calls.isArray() || calls.size() == 0)
        fail ("\"calls\" must be a list like [{\"tool\": \"add_device\", \"arguments\": {...}}]");
    const bool stopOnError = ! hasKey (params, "stopOnError") || asBool (getKey (params, "stopOnError"), "stopOnError");

    juce::Array<juce::var> results;
    for (auto& c : *calls.getArray())
    {
        const auto tool = getKey (c, "tool").toString();
        if (tool == "batch")
            fail ("A batch cannot contain a batch");
        try
        {
            results.add (Obj().add ("ok", true).add ("result", run (find (tool), getKey (c, "arguments"))));
        }
        catch (const ApiError& e)
        {
            results.add (Obj().add ("ok", false).add ("tool", tool).add ("error", e.message));
            if (stopOnError)
                break;
        }
    }
    return results;
}

void Api::requireNoUnsavedChanges (const juce::var& params)
{
    const bool discard = hasKey (params, "discard_changes") && asBool (getKey (params, "discard_changes"), "discard_changes");
    if (! discard && proc.hasUnsavedChanges())
        fail ("The project has unsaved changes. Save them first with save_project, or call again with "
              "\"discard_changes\": true to drop them");
}

juce::var Api::discardSchema()
{
    return prop ("boolean", "Drop the unsaved changes of the current project (default false: refused when there are any)");
}

juce::var Api::screenshot (const juce::var& params)
{
    auto* editor = proc.getActiveEditor();
    if (editor == nullptr || ! editor->isShowing())
        fail ("SuperPattern's window is closed. Open it (in a DAW: open the plugin's window) and try again");

    auto area = editor->getLocalBounds();
    if (hasKey (params, "crop"))
    {
        const auto c = getKey (params, "crop");
        const juce::Rectangle<int> wanted (asInt (getKey (c, "x"), "crop.x"), asInt (getKey (c, "y"), "crop.y"),
                                           asInt (getKey (c, "w"), "crop.w"), asInt (getKey (c, "h"), "crop.h"));
        area = area.getIntersection (wanted);
        if (area.isEmpty())
            fail ("crop: the area is outside the window, which is " + juce::String (editor->getWidth()) + " x "
                  + juce::String (editor->getHeight()) + " pixels");
    }
    const int maxWidth = hasKey (params, "max_width") ? asInt (getKey (params, "max_width"), "max_width") : 1600;
    if (maxWidth < 16)
        fail ("max_width: must be 16 or more");

    auto image = editor->createComponentSnapshot (area, true, 1.0f);
    if (image.getWidth() > maxWidth)
        image = image.rescaled (maxWidth, juce::jmax (1, image.getHeight() * maxWidth / image.getWidth()),
                                juce::Graphics::highResamplingQuality);

    juce::MemoryOutputStream png;
    juce::PNGImageFormat().writeImageToStream (image, png);
    return mcp::imageResult (png.getMemoryBlock(),
                             "SuperPattern window, " + juce::String (image.getWidth()) + " x " + juce::String (image.getHeight())
                               + " pixels (area x " + juce::String (area.getX()) + ", y " + juce::String (area.getY())
                               + ", w " + juce::String (area.getWidth()) + ", h " + juce::String (area.getHeight()) + ")");
}

//==============================================================================
void Api::registerGeneralTools()
{
    add ("get_guide",
         "READ THIS FIRST. How SuperPattern works and how to make music with these tools: the devices, patterns, "
         "timeline, note numbers, drum map and example workflows.",
         noProperties, {}, true, [] (const juce::var&) { return juce::var (guide()); });

    add ("get_status", "Live state: playing or not, tempo, song position, MIDI routing, project file.",
         noProperties, {}, true, [this] (const juce::var&) { return status(); });

    add ("get_project",
         "Everything in one reading: settings, timeline, and every device with its settings and track. "
         "Set patterns=true to include the content of every pattern that is not empty.",
         Obj().add ("patterns", prop ("boolean", "Include the content of the used patterns (can be long)")), {}, true,
         [this] (const juce::var& a) { return project (hasKey (a, "patterns") && asBool (getKey (a, "patterns"), "patterns")); });

    add ("batch",
         "Run several tools in one call, in order. Use it to build something in one go (add a device, set its pattern, press play). "
         "Returns one result per call; stops at the first error unless stopOnError is false. The whole batch is one undo step.",
         Obj().add ("calls", Obj().add ("type", "array").add ("description", "The calls to make")
                         .add ("items", objectSchema (Obj().add ("tool", prop ("string", "Tool name"))
                                                           .add ("arguments", prop ("object", "Arguments of that tool")), { "tool" })))
              .add ("stopOnError", prop ("boolean", "Stop at the first error (default true)")),
         { "calls" }, false, [this] (const juce::var& a) { return batch (a); });

    // ---- transport -------------------------------------------------------
    add ("get_settings", "Tempo, sync, MIDI routing and the note-preview options.",
         noProperties, {}, true, [this] (const juce::var&) { return settingsFields().toVar(); });

    add ("update_settings", "Change tempo, sync or MIDI routing. Give only what you want to change.",
         settingsFields().schema(), {}, false, [this] (const juce::var& a)
         {
             settingsFields().apply (a);
             return settingsFields().toVar();
         });

    add ("play",
         "Start the built-in transport (PLAY ALL). Devices that are not bypassed start together from their first step. "
         "With the timeline on, the song starts at cuePosition, or at `from` (beats). If SuperPattern follows a MIDI clock or a host "
         "(sync), that clock decides when things actually play.",
         Obj().add ("from", prop ("number", "Song position in beats to start from (timeline only)")), {}, false,
         [this] (const juce::var& a)
         {
             if (hasKey (a, "from"))
             {
                 const double from = asNumber (getKey (a, "from"), "from");
                 if (from < 0.0) fail ("from: must be 0 or more");
                 proc.cuePosition = from;
             }
             proc.playAll = true;
             return status();
         });

    add ("stop", "Stop the built-in transport and the RUN of every device (STOP ALL). Held notes are released.",
         noProperties, {}, false, [this] (const juce::var&) { proc.stopAll(); return status(); });

    add ("seek", "Jump to a song position (beats) while the timeline is playing. Also sets where play will start.",
         Obj().add ("position", prop ("number", "Beats from the start of the song")), { "position" }, false,
         [this] (const juce::var& a)
         {
             const double pos = asNumber (getKey (a, "position"), "position");
             if (pos < 0.0) fail ("position: must be 0 or more");
             proc.cuePosition = pos;
             if (proc.transportPlaying.load())
                 proc.seekRequest = pos;
             return status();
         });

    add ("list_midi_ports", "The MIDI output and input ports on this computer (for outputDevice and clockInput).",
         noProperties, {}, true, [this] (const juce::var&)
         {
             return Obj().add ("outputs", arrayOf (midiNames (juce::MidiOutput::getAvailableDevices())))
                         .add ("inputs", arrayOf (midiNames (juce::MidiInput::getAvailableDevices())))
                         .add ("virtualPort", proc.hasVirtualPort() ? proc.getVirtualPortName() : juce::String());
         });

    add ("preview_note", "Play one note now, for 0.3 seconds (to hear a sound or check the routing).",
         Obj().add ("note", prop ("integer", "MIDI note 0-127 or a name like C3")).add ("channel", prop ("integer", "MIDI channel 1-16 (default 1)"))
              .add ("velocity", prop ("integer", "1-127 (default 100)")),
         { "note" }, false, [this] (const juce::var& a)
         {
             const int ch = hasKey (a, "channel") ? asInt (getKey (a, "channel"), "channel") : 1;
             const int vel = hasKey (a, "velocity") ? asInt (getKey (a, "velocity"), "velocity") : 100;
             if (ch < 1 || ch > 16) fail ("channel: must be 1-16");
             if (vel < 1 || vel > 127) fail ("velocity: must be 1-127");
             proc.previewNote (ch, parseNote (getKey (a, "note"), "note"), vel);
             return Obj().add ("ok", true);
         });

    // ---- project files -----------------------------------------------------
    add ("new_project", "Remove ALL devices and start an empty project. This cannot be undone. Refused while the project has "
                        "unsaved changes, unless discard_changes is true (save_project first if they matter).",
         Obj().add ("discard_changes", discardSchema()), {}, false,
         [this] (const juce::var& a)
         {
             requireNoUnsavedChanges (a);
             proc.newProject();
             return status();
         });

    add ("save_project", "Save the project as a .superpattern file (routing is not included). Without a path it saves to the project's own file.",
         Obj().add ("path", prop ("string", "Absolute file path (the .superpattern extension is added if missing)")), {}, false,
         [this] (const juce::var& a)
         {
             const auto file = hasKey (a, "path") ? checkedPath (getKey (a, "path"), "superpattern", "path") : proc.getProjectFile();
             if (file == juce::File())
                 fail ("This project has no file yet: give a \"path\"");
             file.getParentDirectory().createDirectory();
             if (! proc.saveProject (file))
                 fail ("Could not write " + file.getFullPathName());
             return Obj().add ("path", file.getFullPathName());
         });

    add ("open_project", "Open a .superpattern file. This replaces the current rack and cannot be undone. Refused while the "
                         "project has unsaved changes, unless discard_changes is true.",
         Obj().add ("path", prop ("string", "Absolute path of the project file")).add ("discard_changes", discardSchema()), { "path" }, false,
         [this] (const juce::var& a)
         {
             const auto file = checkedPath (getKey (a, "path"), {}, "path");
             requireNoUnsavedChanges (a);
             if (! file.existsAsFile())
                 fail ("No such file: " + file.getFullPathName());
             if (! proc.loadProject (file))
                 fail (file.getFullPathName() + " is not a SuperPattern project");
             return project (false);
         });

    add ("list_recent_projects", "The projects opened or saved lately, newest first.",
         noProperties, {}, true, [this] (const juce::var&)
         {
             proc.restoreRecentProjectAccess();
             juce::Array<juce::var> list;
             for (auto& path : proc.getRecentProjects())
                 list.add (Obj().add ("path", path).add ("exists", juce::File (path).existsAsFile()));
             return juce::var (list);
         });

    add ("undo", "Undo the last change to the project (one step, like Undo in the window). Each tool call that changes "
                 "something, a whole batch, and each edit in the window is one step.",
         noProperties, {}, false, [this] (const juce::var&)
         {
             if (! proc.undo())
                 fail ("Nothing to undo");
             return status();
         });

    add ("redo", "Redo the last change that was undone (one step, like Redo in the window).",
         noProperties, {}, false, [this] (const juce::var&)
         {
             if (! proc.redo())
                 fail ("Nothing to redo");
             return status();
         });

    add ("screenshot",
         "A PNG picture of SuperPattern's window, to see what the user sees. Optional crop {x, y, w, h} in window pixels "
         "and max_width (the picture is scaled down to it, default 1600).",
         Obj().add ("crop", objectSchema (Obj().add ("x", prop ("integer", "Left, in window pixels")).add ("y", prop ("integer", "Top"))
                                               .add ("w", prop ("integer", "Width")).add ("h", prop ("integer", "Height")),
                                          { "x", "y", "w", "h" }))
              .add ("max_width", prop ("integer", "Largest width of the picture in pixels (default 1600)")),
         {}, true, [this] (const juce::var& a) { return screenshot (a); });

    add ("export_project_xml",
         "The whole project as XML text (every device, pattern, track and setting; no routing). A complete backup you can restore with import_project_xml.",
         noProperties, {}, true, [this] (const juce::var&) { return juce::var (proc.exportProjectText()); });

    add ("import_project_xml", "Replace the rack with a project given as XML text (from export_project_xml). Routing stays as it is.",
         Obj().add ("xml", prop ("string", "The project XML")), { "xml" }, false,
         [this] (const juce::var& a)
         {
             if (! proc.importProjectText (getKey (a, "xml").toString()))
                 fail ("That is not a SuperPattern project (the root element must be <SuperPattern>)");
             return project (false);
         });
}

//==============================================================================
void Api::registerRackTools()
{
    add ("list_device_types",
         "The kinds of device you can add, each with its full description: settings, pattern format, actions and the clip parameters "
         "the timeline can change. Use it to learn every field a device understands.",
         noProperties, {}, true, [this] (const juce::var&)
         {
             juce::Array<juce::var> list;
             for (auto& t : sp::getDeviceTypes())
                 list.add (describeType (t));
             return juce::var (list);
         });

    add ("list_devices", "The devices in the rack, top to bottom.", noProperties, {}, true, [this] (const juce::var&)
         {
             juce::Array<juce::var> list;
             for (auto* d : proc.getDevices())
                 list.add (deviceInfo (*d));
             return juce::var (list);
         });

    add ("add_device", "Add a device at the bottom of the rack. Returns it; use its name or number in the other tools.",
         Obj().add ("type", prop ("string", "Device type, e.g. drum-pattern, melody-pattern, mono-pattern, chord-pattern, karvan-drum, karvan-melody (see list_device_types)"))
              .add ("name", prop ("string", "Name for the rack (default: the type name and a number)"))
              .add ("settings", prop ("object", "Settings to apply right away (see get_device)")),
         { "type" }, false, [this] (const juce::var& a)
         {
             const auto type = getKey (a, "type").toString().trim();
             if (sp::findDeviceType (type) == nullptr)
             {
                 juce::StringArray ids;
                 for (auto& t : sp::getDeviceTypes()) ids.add (t.id);
                 fail ("Unknown device type \"" + type + "\". Types: " + ids.joinIntoString (", "));
             }
             auto* d = proc.addDevice (type);
             if (d == nullptr)
                 fail ("The rack is full (" + juce::String (SuperPatternProcessor::kMaxDevices) + " devices). Remove one first");
             try
             {
                 if (hasKey (a, "name")) d->name = getKey (a, "name").toString().trim();
                 if (hasKey (a, "settings")) d->setSettings (getKey (a, "settings"));
             }
             catch (const ApiError&)
             {
                 proc.removeDevice (d);      // do not leave a half-made device behind
                 throw;
             }
             ++proc.rackVersion;             // the window rebuilds its rack
             return deviceInfo (*d);
         });

    add ("remove_device", "Remove a device and all its patterns for good.",
         Obj().add ("device", devicePropertySchema ("Device name or number")), { "device" }, false,
         [this] (const juce::var& a)
         {
             auto& d = device (a);
             const auto name = d.name;
             proc.removeDevice (&d);
             return Obj().add ("removed", name);
         });

    add ("move_device", "Move a device to another place in the rack.",
         Obj().add ("device", devicePropertySchema ("Device name or number"))
              .add ("position", prop ("integer", "New place, 0 = top")),
         { "device", "position" }, false, [this] (const juce::var& a)
         {
             auto& d = device (a);
             const int to = asInt (getKey (a, "position"), "position");
             const int count = (int) proc.getDevices().size();
             if (to < 0 || to >= count) fail ("position: must be 0-" + juce::String (count - 1));
             for (int at = indexOf (d); at != to; at += to > at ? 1 : -1)
                 proc.moveDevice (&d, to > at ? 1 : -1);
             juce::Array<juce::var> list;
             for (auto* x : proc.getDevices()) list.add (deviceInfo (*x));
             return juce::var (list);
         });

    add ("get_device", "One device: its settings (every one of them), its track and which patterns are in use.",
         Obj().add ("device", devicePropertySchema ("Device name or number")), { "device" }, true,
         [this] (const juce::var& a)
         {
             auto& d = device (a);
             auto info = deviceInfo (d);
             auto* o = info.getDynamicObject();
             o->setProperty ("settings", d.getSettings());
             juce::StringArray actions;
             for (auto& x : d.actions()) actions.add (x.name);
             o->setProperty ("actions", arrayOf (actions));
             if (d.numPatterns() > 0)
                 o->setProperty ("track", trackToVar (d));
             return info;
         });

    add ("update_device", "Change settings of a device (name, MIDI channel, bypass, run, gate, notes ...). Give only what changes. "
                          "Returns all its settings. See list_device_types for what each device has.",
         Obj().add ("device", devicePropertySchema ("Device name or number"))
              .add ("settings", prop ("object", "The settings to change, e.g. {\"channel\": 3, \"gate\": 0.4}")),
         { "device", "settings" }, false, [this] (const juce::var& a)
         {
             auto& d = device (a);
             d.setSettings (getKey (a, "settings"));
             ++proc.rackVersion;             // name and collapsed are shown in the rack header
             return d.getSettings();
         });
}
} // namespace sp::control
