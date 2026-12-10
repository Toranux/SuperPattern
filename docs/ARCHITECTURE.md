# Architecture

This document explains how SuperPattern works inside and how to add a new device type.

## Source layout

```
Source/
├── PluginProcessor.{h,cpp}   Audio engine: transport, sync, rack slots, MIDI I/O, state & projects
├── Device.h                  sp::Device base class, sp::Block timing info, device-type registry API
├── DeviceRegistry.cpp        List of device types (engine side)
├── DrumSequencer.{h,cpp}     The Drum Pattern Sequencer device (patterns, ties, flams, export)
├── MelodySequencer.{h,cpp}   The Melody Pattern Sequencer device
├── MonoSequencer.{h,cpp}     The Mono Pattern Sequencer device (note, tie, velocity and curve lanes)
├── ChordSequencer.{h,cpp}    The Chord Pattern Sequencer device (guitar / piano voicings, styles, stroke rhythm)
├── KarvanCommon.{h,cpp}      Shared by the Karvan devices: styles and regions, rhythm, sections, KarvanDevice (transport)
├── KarvanCatalogue.cpp       Karvan catalogue: regions with their rules, styles, Karvan Drum's instruments
├── KarvanDrum.{h,cpp}        The Karvan Drum device (five percussion parts, generator per tradition, playback)
├── KarvanKit.{h,cpp}         Karvan Drum kits: MPC program import (.xpm / .xty / .xtd), sample-name matching, .karvankit files
├── KarvanMelody.{h,cpp}      The Karvan Melody device (modes, four parts, melodic generator, quarter tones as pitch bend)
├── KarvanMelodyCatalogue.cpp Karvan Melody catalogue: modes, melodic instruments, melodic rules, defaults per tradition
├── Timeline.{h,cpp}          Song mode: per-device tracks of pattern clips and clip values
├── Control/                  Remote control for AIs and scripts (see AI_CONTROL.md)
│   ├── Remote.h                  FieldList: one line per setting gives read, write, checks and JSON schema
│   ├── ControlApi.{h,cpp}        The tools (rack, transport, routing, projects); ControlSong.cpp: patterns, timeline, export
│   ├── ControlServer.{h,cpp}     HTTP server on 127.0.0.1; runs every call on the message thread
│   ├── ControlGuide.cpp          The guide an AI reads first (get_guide)
│   └── *Remote.cpp               Each device's settings, pattern format and actions as JSON
├── StandaloneApp.cpp         Standalone app with a native OS window (replaces JUCE's default app)
├── PluginEditor.{h,cpp}      Main window: toolbar, project menu, scrollable rack, timeline panel
└── UI/
    ├── Theme.{h,cpp}             Colours, LookAndFeel, small helpers
    ├── DeviceComponent.{h,cpp}   Generic rack unit: header (collapse, name, CH, RUN, BYPASS, move, remove) + body
    ├── DeviceUIRegistry.cpp      Maps a device to its panel (UI side)
    ├── DrumSequencerUI.{h,cpp}   Drum sequencer panel, step grid, MIDI drag area
    ├── MelodySequencerUI.{h,cpp} Melody sequencer panel
    ├── MonoSequencerUI.{h,cpp}   Mono sequencer panel and its lanes
    ├── ChordSequencerUI.{h,cpp}  Chord sequencer panel (1960s look: VintageLookAndFeel, chord labels, stroke row)
    └── KarvanDrumUI.{h,cpp} Karvan Drum panel (ensemble grid, sounds panel)
    ├── KarvanLook.{h,cpp}        Look of the Karvan family: KarvanLookAndFeel (per-device accent), boxes, naghsh-o-negar backdrop
tests/EngineTests.cpp         Headless engine tests (CTest)
tests/ControlTests.cpp        Tests of the control API and its HTTP server (CTest)
mcp/                          MCP server for AI apps (Node.js); claude/ and chatgpt/ hold the setup for each
tools/RenderScreenshots.cpp   Renders docs/images
```

## Threads and data flow

```
 Message thread (UI)                 Audio thread (processBlock)            MIDI threads
 ───────────────────                 ───────────────────────────            ────────────
 edits std::atomic fields  ───────▶  reads atomics, renders devices  ───▶  MidiOutput background thread
 add/remove/move devices             (lock-free: slots[] of Device*)        (IAC / loopMIDI / virtual)
 open/close MIDI ports               try-lock on the output port
 project files, recent list          ◀── handleIncomingMidiMessage ◀── MIDI IN port (clock)
```

Rules:

- **Everything the audio thread reads is `std::atomic`.** That covers steps, notes, lengths, channel, flags and tempo. The UI writes them directly.
- **The rack is a fixed array of `std::atomic<sp::Device*>` slots** (`kMaxDevices = 32`). Adding a device fills a free slot. Removing one clears the slot, moves the object to a *graveyard*, and deletes it only after the audio thread has finished at least two more blocks (or after 2 s if audio isn't running). This avoids locks on the audio thread.
- `order` (display order) and the `owned` list live on the message thread under `rackLock`.
- The MIDI output port is swapped under a `SpinLock`. The audio thread only uses `ScopedTryLock` and skips the block if the port is being replaced.
- Fields that only the message thread uses (`Device::name`, `Device::collapsed`) are plain members.

## Remote control

`Source/Control/` lets an AI do everything the window does. It sits next to the engine, not in the UI: the tools call the same functions the panels call (`addDevice`, `restore`, `Track::setClips` ...), on the message thread, so the audio-thread rules above hold unchanged.

- A device lists its settings once as a `control::FieldList` (`settingsFields()`); the list reads, writes (with range checks) and describes them (JSON schema). Patterns are read and written as JSON through `getPattern` / `setPattern`, which edit a `PatternData` copy and `restore()` it, so the same clamping applies as in the UI.
- `control::Api` is the list of tools (`Tool`: name, description, schema, handler). It knows nothing about networking, so the tests call it directly.
- `control::Server` is one HTTP server per process (`127.0.0.1`, ports 7437-7446). A request is queued to the message thread, run there, and the reply goes back. All processors in the process register with it.
- The adapter in `mcp/` reads `GET /tools`. Adding a tool or a device setting needs no change in `mcp/`.

## Transport

`processBlock` works out one transport position per block, from the first source in this order:

1. **MIDI clock** on MIDI IN, when SYNC is on and ticks arrive within the last 500 ms. Start resets the position to 0. The position follows the tick count, with small corrections and a snap on jumps. Tempo is the averaged tick interval.
2. **Host**, when SYNC is on. "Playing" means `isPlaying`, **or the song position moving for 2 blocks** (hosts like MPC never report playing). Steps missed while detecting this are caught up.
3. **PLAY ALL**: the internal position at the internal BPM.

Each device then gets a `sp::Block` (`fromPpq … toPpq`, `blockStartPpq`, samples per quarter, `justStarted`, time signature). A device that isn't following the transport but has **RUN** on plays relative to `runOrigin`, a free-running counter captured when it started, so it begins at its own step 1.

Note-offs and delayed flam hits are queued per device (`Device::schedule`) in absolute samples and emitted by `Device::processDue`. When a device stops, `Device::stopped()` sends its pending note-offs.

## Timeline

With **Timeline** on, the processor renders each device through `Device::renderTimeline()` instead of `render()`:

- Every device owns a `timeline::Track`: up to 256 clips (`pattern`, `repeats`, one value per parameter) in fixed arrays of atomics. The UI edits a copy (`getClips()` / `setClips()`); `setClips` writes the entries before the count.
- A clip's length is `patternBeats (pattern) × repeats` (a Rest clip uses the bar length), computed on every block, so clips follow pattern length changes.
- The song length is the longest track. `timeline::Song::place (t)` maps a transport position to a song position: linear up to the loop end, then back to the loop start for `loopCount` passes (0 = forever), then linear again; past the end marker it reports `ended`. It also says how long the mapping stays linear. `timeOf (pos, pass)` is its inverse, and `passesWithin (beats)` gives the passes that fit when the host reports a loop range (`hostLoopEnd`; used by `currentSong()` when `fitToHost` is on).
- Song time = transport time + `songOffset` (audio thread). At transport start the offset puts the song at `cuePosition`; a `seekRequest` from the UI moves it while playing, keeping the position within the bar so the grid stays on the clock. Devices are rendered in song time.
- At the end marker, PLAY ALL is switched off; with MIDI clock or the host the devices are just silent. When the transport stops, `Device::resetTimeline` clears the values and sends CC 7 = 100 if the timeline changed the volume.
- `renderTimeline` cuts the block into half-open segments at clip boundaries, loop jumps and the end, and calls `renderPattern (p, from, to, originPpq)` for each. `originPpq` is the transport time of the clip's first step, so a clip starts at its pattern's first step (and resumes mid-pattern when a loop starts inside it). After its last clip a track keeps playing that clip.
- Clip values go into `Device::automation[]` at each segment; devices read their settings through `automated (param, ownValue)`. Volume (parameter 0) is sent as CC 7 when it changes. Turning the timeline off clears the values.
- MIDI export (`SongExport.*`) copies each device (`saveState` into a fresh instance from the registry), then runs `renderTimeline` offline over the song at 48 kHz and writes the events to a format-1 file (960 ticks per quarter). The live device is never touched, so export works while playing. `exportSong()` makes the loop finite (∞ = one pass) and sets the end.
- A device takes part by overriding `numPatterns`, `patternBeats`, `currentPattern`, `followTimeline`, `renderPattern` and `getParams` (parameter ids are stored in projects).

## State and files

- Host state (`getStateInformation`) is XML: `<SuperPattern version="2" …>` with one `<Device type="…">` child per device, in display order. Each device writes its own attributes and children (`saveState` / `loadState`).
- Project files (`*.superpattern`) contain the same XML **without** machine-specific routing (MIDI ports, To host). The host state also keeps a link to the project file.
- Version 1 sessions (one sequencer on the root element) are converted into one Drum Pattern Sequencer.
- A device's timeline is a `<Track lanes="gate,mute">` child with `<Clip pattern="0" repeats="2" gate="0.5"/>` entries (`pattern="-1"` is a rest). Root attributes: `timeline`, `timelineLoop`, `loopStart`, `loopEnd`, `loopCount`, `timelineEnd`, `endPosition` (beats; `-1` = the end of the song), `fitToHost`, `timelineHeight`, `timelineZoom`; the host state also stores `editorWidth` / `editorHeight`.
- Drum patterns are stored as strings per lane: `lN` holds levels (`0`–`3`), `fN` flams, and `tN` ties, with 64 characters each.
- The recent-projects list (max 20) is kept in an app-wide `PropertiesFile` (see [PLATFORMS.md](PLATFORMS.md#where-settings-live)). The `SUPERPATTERN_SETTINGS_DIR` environment variable overrides its folder.

---

## Adding a new device type

Say you want a **"Euclid"** device that spreads N hits over M steps.

### 1. Engine: `Source/EuclidDevice.h/.cpp`

```cpp
#include "Device.h"

namespace sp
{
class EuclidDevice : public Device
{
public:
    static constexpr const char* typeID = "euclid";      // stored in projects, never change it
    EuclidDevice() : Device (typeID) {}

    std::atomic<int> steps { 16 }, pulses { 5 }, note { 36 };

    void render (const Block& b, juce::MidiBuffer& out) override
    {
        const double stepLen = 0.25;                                   // 1/16
        for (long long k = (long long) std::floor (b.fromPpq / stepLen); k * stepLen < b.toPpq; ++k)
        {
            const double t = k * stepLen;
            if (t < b.fromPpq) continue;
            const int s = (int) (k % steps.load());
            if ((s * pulses.load()) % steps.load() < pulses.load())    // Bresenham-style spread
            {
                const int off = b.offsetFor (t);
                out.addEvent (juce::MidiMessage::noteOn (channel.load(), note.load(), (juce::uint8) 100), off);
                schedule (b.sampleCounter + off + (juce::int64) (stepLen * 0.5 * b.samplesPerQuarter),
                          juce::MidiMessage::noteOff (channel.load(), note.load()));
            }
        }
    }

    void saveState (juce::XmlElement& e) const override
    {
        Device::saveState (e);                                          // name, channel, bypass, collapsed
        e.setAttribute ("steps", steps.load());
        e.setAttribute ("pulses", pulses.load());
        e.setAttribute ("note", note.load());
    }

    void loadState (const juce::XmlElement& e) override
    {
        Device::loadState (e);
        steps  = e.getIntAttribute ("steps", 16);
        pulses = e.getIntAttribute ("pulses", 5);
        note   = e.getIntAttribute ("note", 36);
    }
};
}
```

Rules for `render()`: it runs on the **audio thread**. Don't allocate, lock, or touch UI there. Read your parameters from atomics, and use `schedule()` for anything that happens later (note-offs).

To take part in the [timeline](#timeline), also override the timeline functions listed there. A device that doesn't (`numPatterns() == 0`) gets no track and plays as usual.

### 2. Register the engine: `Source/DeviceRegistry.cpp`

```cpp
{ EuclidDevice::typeID, "Euclidean Rhythm", "Euclid",
  [] { return std::make_unique<EuclidDevice>(); } },
```

The device now appears in **+ ADD DEVICE** and is saved and restored with projects.

### 3. Panel: `Source/UI/EuclidUI.h/.cpp`

```cpp
class EuclidBody : public sp::ui::DeviceBody
{
public:
    EuclidBody (SuperPatternProcessor&, sp::EuclidDevice&);
    int  getBodyHeight() const override { return 120; }
    void refresh (int blink) override;                                  // 30 Hz, update from the engine
    void paintSummary (juce::Graphics&, juce::Rectangle<int>) override; // one line when collapsed
    void resized() override;
};
```

The generic header (collapse, name, CH, RUN, BYPASS, move, remove) comes from `DeviceComponent`, so you don't write it.

### 4. Register the panel: `Source/UI/DeviceUIRegistry.cpp`

```cpp
if (auto* e = dynamic_cast<EuclidDevice*> (&device))
    return std::make_unique<EuclidBody> (proc, *e);
```

### 5. Add the sources to `CMakeLists.txt`

Put the engine file in `SP_ENGINE_SOURCES` and the UI file in `SP_UI_SOURCES`. Add tests for the engine in `tests/EngineTests.cpp`.
