# Changelog

All notable changes to SuperPattern are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/) and the project uses [Semantic Versioning](https://semver.org/).

## [Unreleased]

### Chord Pattern Sequencer (new device)
- A fourth device type in **+ ADD DEVICE**: chords played like a **guitarist** or a **pianist**. Pick **Guitar** (six-string barre voicings, strums run across the strings) or **Piano** (bass in the left hand, chord in the right hand near middle C).
- **30 ready-made styles** in techniques. Guitar: **Strumming** (downstrokes, upstrokes, down-up, folk D-DU-UDU, pop 16ths, ballad), **Arpeggios** (ascending, descending, Travis picking, p-i-m-a fingerpicking, pinch), **Percussive** (palm muting, chucking, rasgueado, funk scratch) and **Pulgar** (thumb + chord, pulgar melody, thumb + strum). Piano: **Block chords** (solid, rolled up / down, quarter pulse, eighth pumping), **Arpeggios** (ascending, descending, cross-hand sweep, Alberti bass) and **Bass + chord** (oom-pah / stride, ballad split 1-5-8, syncopated comping).
- A style is only a start: the **rhythm row** (1–32 steps, 1/8, 1/8T, 1/16, 1/16T) can be painted stroke by stroke: down / up strum, muted chuck, palm mute, rasgueado, rolled up / down, bass, alternate bass, bass octave, upper part, pinch, single chord notes 1–9, hold and rest. Soft (ghost) strokes with **Soft** or Shift.
- **One chord per bar** (1, 2, 4 or 8 bars) from the key and mode, with a type per bar: triad, 7th, 6th, add9, sus2, sus4 or power chord. Drag a chord up or down, or click it for a menu.
- **Automatic**: **Auto** picks a style and a progression, **New chords** a new progression, **Vary** changes a few strokes.
- **Let ring** per pattern, and **Velocity, Gate, Strum** (ms between strings), **Swing** and **Human** (small changes of timing and velocity that repeat the same on every pass).
- **What plays** shows the notes of the pattern under its chords. Save .mid and Drag MIDI export it.
- Timeline value lanes: volume, gate, velocity, strum, swing, humanize, key, octave and mute.
- A new look for it: a 1960s console in walnut with black-wood boxes, a brushed-aluminium plate with chrome knobs, and copper lamps.
- The AI control reaches all of it (`chord-pattern`; styles by name or id, rhythm as text, chords as degree + type).

### AI control (MCP)
- **Claude, ChatGPT and any other AI can now play and edit SuperPattern.** The plugin runs a small control server on this computer only (`127.0.0.1:7437`) that reaches everything the window can do: add and remove devices, every setting, every step of every drum, melody, mono and chord pattern, actions (shift, randomize, transpose ...), the timeline (tracks, clips, clip values, loop, end marker), MIDI routing and tempo, play / stop / seek, project files, and MIDI export. Wrong values are refused with a message that says what is allowed.
- The new `mcp/` folder holds the MCP server (Node.js) that turns this into tools for AI apps: `mcp/claude/` (Claude Desktop and Claude Code) and `mcp/chatgpt/` (ChatGPT, over a tunnel). The tool list comes from the plugin, so a new feature needs no change there. Other AIs can use the same two entry points (stdio and HTTP) or the OpenAPI file at `/openapi.json`.
- **⚙ Settings → Let AI assistants play and edit this** turns it off (also: environment variable `SUPERPATTERN_CONTROL=0`). It is left out of the Mac App Store build.
- The AI guide explains **Repeats, Loop and End** with recipes (a clip's repeats, the loop section and its count, the end marker, what happens without an end), and the tool descriptions say how they differ.
- A test now fails when the AI side is out of date with the plugin (stale tool list, undescribed setting, device missing from the guide).
- Docs: [AI control](docs/AI_CONTROL.md), [mcp/README.md](mcp/README.md).

## [1.2.0] – 2026-12-02

### Mono Pattern Sequencer (new device)
- A third device type in **+ ADD DEVICE**: a monophonic step sequencer for bass lines, acid lines and modulation. Each step has a note, a tie, a velocity (0 = silent) and a curve value, and all four lanes are shown at once.
- 1–32 steps (hidden steps are kept), 32 patterns (A–D × 1–8, switched on the next bar), resolution 1/2 to 1/128 with triplets, shuffle per pattern.
- Ties: the same pitch makes one long note; another pitch plays legato, for slides on a mono synth with portamento.
- The note lane shows one octave (C1–C5); notes in other octaves are shown as arrows with their name.
- The curve lane goes out as any CC, pitch bend or aftertouch, unipolar or bipolar, stepped or smooth.
- Play order: forward, backward, ping-pong or a fixed random order.
- Scale lock (key + scale): drawn notes snap to the scale; Random and Alter stay in it. Transpose ±24 on the output.
- Random, Alter, Copy / Cut / Paste / Clear, Shift, Reverse, Double Length, Transpose, Octave, Clear Curve; Save .mid and Drag MIDI with notes and curve.
- Timeline value lanes: volume, gate, velocity, shuffle, transpose and mute.

### Same PATTERN box on every device
- The drum, melody and mono devices now share one PATTERN box: **Bank A–D** on top, patterns **1–8** in one row, and a **Pattern on / off** button that says which it is. Only the colours follow each device.
- The boxes along the top of each device now share the same top edge and height. The drum device is 14 px taller for it.

### Timeline (song mode)
- New **Timeline** checkbox in the toolbar. It opens a panel at the bottom of the window with one track per device, and the tracks choose which pattern each device plays while the transport runs.
- A track is a row of clips: a pattern (A1–D8) or a Rest bar, repeated 1–64 times. Clips are as long as their pattern, so when a pattern's length changes, its clips and everything after them move.
- Add the current pattern with the **+** slot, move clips by dragging, drag the right edge for repeats, double-click or right-click to change the pattern, duplicate, insert or delete. Delete, Cmd/Ctrl+D and the arrow keys work on the selected clip.
- **Value lanes** per track change settings per clip: MIDI volume (CC 7) on every device; gate, velocity, shuffle, flam time and mute on drums; gate, velocity, accent, swing, glide, key, octave and mute on melodies.
- **Loop section**: drag its start and end in the ruler (snaps to bars, Shift for beats, drag the band to move it). The song plays from bar 1, and at the loop end it jumps back to the loop start. **REPEAT** plays the loop forever or a set number of times, then the song goes on past it.
- **END** marker: with PLAY ALL the transport stops at the red flag; following MIDI clock or the host, the devices are silent from there until it stops. Without it, tracks hold their last clip after the song.
- On stop, the devices go back to their own settings and the MIDI volume (CC 7) back to 100 if a Volume lane changed it.
- **HOST**: when the host plays a loop (cycle) range, the loop section plays as many times as fit before the host loops back (REPEAT stays the maximum). The host's loop end is shown in the ruler. Turn it off to ignore the host.
- **Move the playhead**: click or drag in the ruler. Stopped, play starts there next time (with PLAY ALL, MIDI clock or the host); playing, the song jumps there and stays in time. Double-click the ruler to go back to bar 1.
- Playhead with the current loop pass, **FOLLOW**, zoom (−, +, FIT, Cmd/Ctrl + wheel) and a drag grip to resize the panel.
- **RUN** on a device while the transport is stopped plays its selected pattern, not its track, so you can work on a pattern without playing the song.
- When the timeline is turned on, empty tracks start with the device's current pattern. The timeline is saved in projects and host sessions.

### MIDI export
- **MIDI EXPORT** in the timeline panel writes the whole song as MIDI, as you hear it: loop passes, repeats, END, value lanes, ties and glides. Tick the tracks to include, choose **ONE FILE** (a track per device) or **PER TRACK** (a file per device), then drag it out or **SAVE…** it. Use it to get the song into your DAW, whose audio export doesn't include live MIDI.

### Toolbars
- The main toolbar and the timeline toolbar group related controls in small labelled boxes on a grid whose edges line up: TRANSPORT, TEMPO, MIDI IN (CLOCK), MIDI OUT on top, PROJECT, RACK, OPTIONS, STATUS below; LOOP, SONG, VIEW, MIDI EXPORT in the timeline.
- The drum and melody devices put a few related controls in small inset boxes: PATTERN, SHUFFLE and DYNAMICS / VELOCITY (drum), PATTERN, TONALITY and ARPEGGIO (melody). On the drum device each Hard / Medium / Soft button now sits next to its velocity slider. Some boxes are brushed-metal plates (steel on the drum device, aluminium and graphite on the melody device).
- Fixed: the "Audio / MIDI device settings…" menu item showed garbled characters instead of "…".

### Window
- The standalone app now uses the operating system's own window: resize from any edge, maximise and full screen from the title bar. Its audio / MIDI device settings moved to **⚙ Settings**.
- The window size is remembered (standalone and plugin), and the largest size is no longer limited to 2600 × 2000.
- Tooltips are now shown when you hover over a control.

### Fixed
- Windows: the app and the VST3 no longer need the Visual C++ Redistributable. Before, they didn't start on PCs without it.

## [1.1.1] – 2026-12-01

### App icon
- SuperPattern now has its own app icon (four step pads), shown in the Dock, Finder and on Windows.

### Mac App Store
- New Mac App Store edition: the Standalone app with an **AUv3** plugin inside, sandboxed, for macOS 12+.
- Recent projects keep working in the sandbox (the app remembers access to each recent file).

### macOS installer
- New **`SuperPattern-x.y.z-macOS.pkg`** installer for AU, VST3 and the Standalone app (each optional). It installs into `/Library/Audio/Plug-Ins` and `/Applications`.
- macOS builds are signed with a Developer ID and notarized by Apple, so the `xattr` quarantine step is no longer needed.

### Project
- New website: [superpattern.toranux.com](https://superpattern.toranux.com).
- The project moved to [github.com/Toranux/SuperPattern](https://github.com/Toranux/SuperPattern). Plugin hosts now list SuperPattern under **Toranux** (was OmidID).
- macOS bundle ID is now `com.toranux.superpattern`. Saved projects, host sessions and plugin identity (AU/VST3 codes) are unchanged.

## [1.1.0] – 2026-12-01

### Melody Pattern Sequencer (new device)
- Melodic pattern device for bass lines, leads and arpeggios, in **+ ADD DEVICE**.
- **Rhythm ring** (notes spread evenly over 16 or 32 steps, drag to change or turn) and an independent **Ties ring**. Rhythm steps play notes. Tie steps play no note: they hold the sounding note and slide its pitch to the next one with MIDI pitch bend (**Glide** time, **Bend range** to match the synth). There can be more ties than notes, and a rhythm note wins on a shared step.
- **Tonality**: key, 7 diatonic and 5 colour modes, and Atonal. Fixed 3-octave range with a selectable start, 7 notes per octave.
- **Harmony** per pattern: one chord per bar (1/2/4/8 bars), generated automatically. Click, drag up/down, or drag onto another bar to swap.
- **Pitch pad** to draw the melody line. It snaps to chord tones, chord tones on beats, or the whole scale, and erased parts are silent.
- **Automatic arpeggio** over 2–5 chord notes (up, down, up-down, random).
- Docs: "How it works" in the README and User Guide, with new screenshots.
- 32 patterns (A–D × 1–8), gate, velocity, accent, swing, Edit menu (copy/paste pattern or harmony, shift, random rhythm, new melody), Save .mid and Drag MIDI.

## [1.0.0] – 2026-12-01

First public release.

### Rack
- Empty rack with **+ ADD DEVICE**. New devices go to the bottom and are named *Pattern N*.
- Device header: collapse/expand with a one-line live summary, rename by double-click, MIDI channel per device, **RUN** (play only this device), **BYPASS**, move up/down, remove.
- **Collapse all / Expand all**.
- Device architecture (`sp::Device` plus registries) ready for more device types.

### Drum Pattern Sequencer
- 10 lanes with their own notes, 1–64 steps, 32 patterns (banks A–D), pattern change on the next bar.
- Resolution from 1/2 to 1/128 including triplets, per-pattern shuffle with an amount knob, flam with flam time, gate.
- Three dynamics (Hard / Medium / Soft) with editable velocities, plus Shift / Option click shortcuts and drag painting.
- **Tie**: long notes over several steps (Tie button or Cmd/Ctrl-drag).
- Note names can be typed (`A4`, `C#3`, `Bb2`, middle C = C3) or entered as numbers.
- **Note preview** when clicking Select buttons and changing notes (each can be turned off in Settings).
- Edit menu: copy / paste / clear / shift / randomize / alter, for the whole pattern or one lane.
- MIDI export: **Save .mid** and **Drag MIDI**.

### Transport & sync
- **PLAY ALL / STOP ALL**, **SYNC** on/off, internal BPM.
- MIDI clock input (**SYNC IN**): Start, Stop, Continue, Song Position Pointer, tempo.
- Works with hosts that don't report transport to plugins (MPC Beats).

### MIDI routing
- **MIDI OUT** to any port (IAC Driver, loopMIDI, hardware), a built-in virtual port on macOS and Linux, and optional plugin MIDI out (**To host**).

### Projects
- `.superpattern` project files: New, Open, Save, Save as, plus the **20 most recent** projects.
- The host saves the complete rack with its own project.
- Old 0.x sessions load automatically.

### Build
- AU / VST3 / Standalone for macOS (universal), Windows and Linux.
- Engine tests (CTest), screenshot renderer, GitHub Actions build and release.
