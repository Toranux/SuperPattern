# User guide

This guide covers every control in SuperPattern. Start here for the ideas, the toolbar and the device header, then open the page of the device you use. To install it and route MIDI on your computer, see [Install & MIDI routing](../install.md). For MPC Beats, see the [MPC Beats guide](../mpc-beats.md).

<div class="grid cards" markdown>

- [**Drum Pattern Sequencer**](drum.md): 10 lanes of steps with ties and flams
- [**Melody Pattern Sequencer**](melody.md): rhythm rings, harmony and a drawn line
- [**Mono Pattern Sequencer**](mono.md): note, tie, velocity and curve lanes
- [**Chord Pattern Sequencer**](chord.md): guitar and piano styles
- [**Karvan Drum**](karvan-drum.md): oriental percussion ensemble
- [**Karvan Melody**](karvan-melody.md): modes with quarter tones
- [**Timeline**](timeline.md): arrange a song from pattern clips
- [**Projects and settings**](projects.md): saving, settings and the window

</div>

## Concepts

- **SuperPattern only sends MIDI.** It never makes sound. Route its output to the instruments that should play.
- The window is a **rack**. You add **devices** to it, and every device is an independent sequencer with its own patterns and its own **MIDI channel**.
- All devices share one **transport**. It can come from MIDI clock, the host, or SuperPattern's own clock. A single device can also be started by itself with **RUN**.

![Main window](../images/main.png)

## The toolbar

![Toolbar](../images/toolbar.png)

Related controls sit together in small boxes, each with its name on top. The boxes form a grid: the top row is about playing and MIDI ports, the bottom row about the project and the rack.

### Row 1

| Box | Control | Description |
|---|---|---|
| **TRANSPORT** | **▶ PLAY ALL** | Starts the internal transport. Every device that is not bypassed plays from the start. The button lights while the transport runs, whatever started it. |
| | **■ STOP ALL** | Stops the internal transport **and** every device started with RUN. |
| **TEMPO** | **SYNC** | **On** (amber): follow MIDI clock from the MIDI IN port, or the host's transport. **Off**: ignore clock and host, and use the BPM field with PLAY / STOP. |
| | **BPM** | Internal tempo. Drag it, or double-click and type. While an external clock or host is driving playback, it shows the incoming tempo and is greyed out. |
| **MIDI IN (CLOCK)** | Port | MIDI input that SuperPattern listens to for clock: Start, Stop, Continue, Song Position Pointer and 24-PPQN clock. Notes on this port are ignored. |
| | **↻** | Re-reads the lists of MIDI ports (in and out), for example after you plug in a device or create a loopMIDI port. |
| **MIDI OUT** | Port | Where notes go. *None*, *SuperPattern Out (virtual)* (macOS and Linux), or any MIDI output on your computer (IAC Driver bus, loopMIDI port, hardware interface…). |
| | **To host** | Also send notes to the plugin's own MIDI output, for hosts that can route it (Ableton Live, Bitwig, Reaper…). **Keep it off in MPC Beats**, where it reaches only the selected track. |

Under the logo, **↶ Undo** and **Redo ↷** step through your edits (see [Projects](projects.md#projects-and-saving)).

### Row 2

| Box | Control | Description |
|---|---|---|
| **PROJECT** | **PROJECT ▾** | New, Open…, Save, Save as…, and the 20 most recent projects. See [Projects](projects.md#projects-and-saving). |
| | Project name | Name of the current `.superpattern` file, or *Untitled project*; **•** = unsaved changes. Hover to see the full path. |
| **RACK** | **+ ADD DEVICE ▾** | Adds a device of the chosen type at the bottom of the rack. |
| | **Collapse all / Expand all** | Fold or unfold every device. |
| **OPTIONS** | **Timeline** | Turns on song mode and shows the [timeline](timeline.md#timeline-song-mode) at the bottom of the window. Off: every device plays its selected pattern, as before. |
| | **⚙ Settings** | Preview options, AI assistants (and the audio / MIDI device settings in the standalone app). See [Settings](projects.md#settings). |
| **STATUS** | | What drives playback (`▶ MIDI clock`, `▶ host`, `▶ internal` or `■ stopped`), the current BPM, and how many devices are playing. |

### How playback is chosen

SuperPattern picks the first source in this list that applies:

1. **MIDI clock** on MIDI IN is running (needs SYNC on).
2. The **host** is playing (needs SYNC on). This includes hosts that only move the song position without saying "playing".
3. **PLAY ALL** is on, using the internal BPM.
4. Otherwise, only devices started with **RUN** play, each from its own beginning, at the current tempo.

When the transport starts, every non-bypassed device starts at step 1. A pattern change requested during playback happens on the next bar line.

## Devices in the rack

![Collapsed rack](../images/collapsed.png)

Every device has the same header:

| Control | Description |
|---|---|
| **▼ / ▶** | Collapse or expand. You can also **double-click the empty part of the header**. |
| **Name** | **Double-click to rename.** New devices are called *Pattern 1*, *Pattern 2*, and so on. |
| **CH** | MIDI channel 1–16 that this device sends on. |
| **RUN** | Starts **only this device** while the transport is stopped, so you can audition one part. It lights whenever the device is playing, including with the main transport. |
| **BYPASS** | Turns the device off. It sends nothing until you turn it back on. |
| **▲ ▼** | Move the device up or down. Order is only visual and has no effect on timing. |
| **✕** | Remove the device. You are asked to confirm. |

The thin strip on the left is **green** while the device plays and **red** when it is bypassed.

A **collapsed** device shows on one line: the current pattern (e.g. `A1`), its length and resolution, *shuffle* and *muted* flags, and a **mini step view** of the current page with the playhead.
