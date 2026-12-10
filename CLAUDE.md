# CLAUDE.md

Guidance for Claude (and other AI coding assistants) working in this repository.

## What this is

**SuperPattern** is a JUCE 8 audio plugin (AU / VST3 / Standalone, C++17, CMake). It is a *rack* of MIDI pattern sequencers. It produces **no audio**, only MIDI. Its notes go to a MIDI port (IAC Driver / loopMIDI / hardware / its own virtual port) and/or the plugin MIDI out. It syncs to MIDI clock or the host.

The main user runs it on **macOS with MPC Beats**. MPC can't route plugin MIDI to other tracks and doesn't report transport to plugins, which is why the IAC + MIDI clock design exists. Don't "simplify" that away.

## Commands

```bash
# configure + build (downloads JUCE 8.0.9 on first run; add -DJUCE_PATH=… to use a local copy)
cmake -B build -DCMAKE_BUILD_TYPE=Release -DSP_BUILD_TESTS=ON -DSP_COPY_PLUGINS=OFF
cmake --build build --config Release --parallel

# tests (headless Linux needs xvfb)
ctest --test-dir build -C Release --output-on-failure
xvfb-run -a ctest --test-dir build --output-on-failure

# re-render docs/images after UI changes
cmake -B build -DSP_BUILD_SCREENSHOTS=ON && cmake --build build --target SuperPatternScreenshots
xvfb-run -a ./build/SuperPatternScreenshots docs/images

# macOS: build + install plugins for the user
./build_mac.sh
```

Artefacts: `build/SuperPattern_artefacts/Release/{AU,VST3,Standalone}`.

## Layout

- `Source/PluginProcessor.*`: transport (clock / host / internal), rack slots, MIDI ports, state XML, project files and recent list.
- `Source/Device.h`: `sp::Device` base, `sp::Block`, device-type registry API.
- `Source/DeviceRegistry.cpp` and `Source/UI/DeviceUIRegistry.cpp`: register new device types (engine and panel).
- `Source/DrumSequencer.*` and `Source/UI/DrumSequencerUI.*`: the drum pattern device (10 lanes, 64 steps, 32 patterns, ties, flams).
- `Source/MelodySequencer.*` and `Source/UI/MelodySequencerUI.*`: the melody device (rhythm + ties rings, tonality, harmony per bar, drawn contour, arpeggio; 32 patterns).
- `Source/MonoSequencer.*` and `Source/UI/MonoSequencerUI.*`: the mono step device (note, tie, velocity and curve lanes per step, 1-32 steps, 32 patterns; curve goes out as CC / pitch bend / aftertouch).
- `Source/ChordSequencer.*` and `Source/UI/ChordSequencerUI.*`: the chord device (Guitar / Piano voicings, styles grouped by technique, a rhythm row of stroke letters, one chord + chord type per bar; 32 patterns; 1960s wood look with its own `VintageLookAndFeel`).
- `Source/KarvanCommon.*` and `Source/KarvanCatalogue.cpp`: what the Karvan family shares (141 styles in 11 regions, rhythm, sections, `KarvanDevice` transport: pattern switches wait for the end of the loop). `Source/UI/KarvanLook.*`: their calm Persian look (per-device accent) and style browser.
- `Source/KarvanDrum.*` and `Source/UI/KarvanDrumUI.*`: Karvan Drum, all oriental percussion (5 parts, a generator per tradition, sections; turquoise). `Source/KarvanKit.*`: its kits (note per sound with alternates, MPC `.xpm` / `.xty` import by sample names, `.karvankit` files).
- `Source/KarvanMelody.*`, `Source/KarvanMelodyCatalogue.cpp` and `Source/UI/KarvanMelodyUI.*`: Karvan Melody (modes with quarter tones as pitch bend, lead / second / accompaniment / bass-drone, melodic generator per tradition; lapis).
- `Source/Timeline.*` and `Source/UI/TimelinePanel.*`: song mode (per-device tracks of pattern clips + per-clip parameter values) and its bottom panel.
- `Source/SongExport.*`: MIDI export of the timeline (offline render on device copies).
- `Source/Control/`: the AI control API (tools as JSON, HTTP server on 127.0.0.1) and `mcp/`: the MCP adapter for Claude, ChatGPT and others. See `docs/AI_CONTROL.md`.
- `Source/StandaloneApp.cpp`: custom Standalone app (native OS window). Enabled by `JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1`.
- `Source/PluginEditor.*`: toolbar + scrollable rack + timeline panel. `Source/UI/DeviceComponent.*`: generic device header and collapse.
- `tests/EngineTests.cpp`: headless engine tests. `tests/ControlTests.cpp`: control API and server tests. `tools/RenderScreenshots.cpp`: doc screenshots.
- `docs/`: user and developer docs. `README.md` is the landing page.

## Rules that matter

1. **Audio thread** (`processBlock`, `Device::render`, `processDue`): no allocation (beyond the pre-reserved vectors), no locks except `ScopedTryLock`, no UI, no file I/O. Anything the audio thread reads must be `std::atomic`.
2. **Removing devices** goes through `removeDevice()` (slot cleared, then the graveyard frees it later). Never `delete` a device directly.
3. **Device `typeID`s and XML attribute names are persisted** in user projects and host sessions. Don't rename them. Add new attributes with defaults and keep `loadState` backward-compatible. Version-1 migration must keep working (there is a test).
4. **Project files exclude routing** (MIDI ports, To host). Host state includes it.
5. Note names use **middle C = C3 (60)** everywhere (display and parsing).
6. UI callbacks that destroy their own component (e.g. remove device) must be deferred (`MessageManager::callAsync` + `SafePointer`).
7. Keep the UI original. Don't copy the look of commercial products.
8. Code style: JUCE style (4 spaces, a space before `(` in calls, braces on their own line, `juce::` prefixes).

## When changing things

- **The AI side must always follow the plugin.** Any feature you add, change or remove (a setting, a control, a device, a pattern field, a timeline option, a menu item) must be updated in the control API in the same change: `settingsFields()` / `patternFields()` in `Source/Control/*Remote.cpp`, or a tool in `ControlApi.cpp` / `ControlSong.cpp`. Also update the descriptions the AI reads (field help, tool descriptions, and `Source/Control/ControlGuide.cpp`, which must explain what it does and how it differs from similar things), add a check to `tests/ControlTests.cpp`, and refresh the saved tool list: `SP_UPDATE_SNAPSHOT=1 ./build/SuperPatternControlTests`. The test `testAiSideIsUpToDate` fails when the tool list is stale, a device type is missing from the guide, or a field has no description. The AI must never be able to do less than the UI, and removed features must be removed there too. Then update `docs/AI_CONTROL.md` and `CHANGELOG.md`.

- Engine change: add or adjust a test in `tests/EngineTests.cpp`, then run ctest.
- UI change: re-render the screenshots, and update `docs/USER_GUIDE.md` and `README.md` if a control changed.
- Every user-visible change goes into `CHANGELOG.md`.
- Release: bump `project(... VERSION x.y.z)` in `CMakeLists.txt`, add a CHANGELOG section, then tag `vx.y.z`. CI builds, tests and publishes the GitHub Release (`.github/workflows/build.yml`). Tag and CMake version must match.

## Platform notes

- macOS: AU + VST3 + Standalone, universal binary in CI. `packaging/macos/make_pkg.sh` builds the `.pkg` installer; CI signs it with Developer ID and notarizes it (secrets listed in `docs/BUILDING.md`). Tag builds fail without those secrets.
- Mac App Store: `-DSP_APP_STORE=ON` with `-G Xcode` builds the sandboxed Standalone + AUv3 (macOS 12+). `packaging/appstore/make_appstore.sh` signs and uploads it; the CI job `appstore` uploads on tags. Files the user picked are reopened through security-scoped bookmarks (`Source/SandboxAccess.*`), so never read a recent-project path without `restoreRecentProjectAccess()` first. JUCE is used under the Starter licence for this build (see `LICENSING.md`).
- Windows: no virtual MIDI ports (`MidiOutput::createNewDevice` returns null). Users need loopMIDI.
- Linux: ALSA virtual port works. Tests need an X display (`xvfb-run`).
