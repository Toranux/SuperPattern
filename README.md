<div align="center">

# SuperPattern

**A rack of MIDI pattern sequencers that can play any instrument.**

SuperPattern makes no sound of its own. You program patterns, and it sends them as MIDI notes to any instrument, drum kit or synth in your DAW, MPC Beats, or hardware.

**Website: [superpattern.toranux.com](https://superpattern.toranux.com)**

[![Build](https://github.com/Toranux/SuperPattern/actions/workflows/build.yml/badge.svg)](https://github.com/Toranux/SuperPattern/actions/workflows/build.yml)
[![Release](https://img.shields.io/github/v/release/Toranux/SuperPattern?include_prereleases)](https://github.com/Toranux/SuperPattern/releases)
![Formats](https://img.shields.io/badge/formats-AU%20%7C%20VST3%20%7C%20Standalone-4fd1c5)
![Platforms](https://img.shields.io/badge/platforms-macOS%20%7C%20Windows%20%7C%20Linux-ffb454)
[![License: AGPL v3](https://img.shields.io/badge/license-AGPL--3.0-blue)](LICENSE)

![SuperPattern: a drum pattern and a melody bass playing, with a melody lead collapsed](docs/images/melody-rack.png)

</div>

---

## Contents

- [Why SuperPattern](#why-superpattern)
- [Features](#features)
- [Download & install](#download--install)
- [Quick start](#quick-start)
- [Using it with MPC Beats](#using-it-with-mpc-beats)
- [Play it with an AI](#play-it-with-an-ai)
- [Documentation](#documentation)
- [Building from source](#building-from-source)
- [Platform support](#platform-support)
- [Roadmap](#roadmap)
- [License](#license)

---

## Why SuperPattern

Classic drum-machine step sequencers are fast and fun, but they are usually tied to the drum sounds that come with them. SuperPattern is only the sequencer. It sends MIDI, so the same quick workflow can drive a kick from one plugin, a bass from another and chords from a hardware synth, all from one window and in sync.

## Features

### The rack
- **Starts empty.** **+ ADD DEVICE** adds devices, and each new one goes to the bottom. You can have up to 32.
- New devices are named *Pattern 1*, *Pattern 2*, and so on. **Double-click a name to rename it.**
- **Collapse / expand** each device (▼ / ▶, or double-click the header). A collapsed device takes a single line and shows its pattern, length, resolution and a **live mini step view**.
- **Move** devices up and down, or **remove** them.
- **Collapse all / Expand all** buttons.
- Six device types: the **Drum Pattern Sequencer**, the **Melody Pattern Sequencer**, the **Mono Pattern Sequencer**, the **Chord Pattern Sequencer**, **Karvan Drum** and **Karvan Melody**. The rack is built for more (see [Architecture](https://superpattern.toranux.com/developers/architecture.html)).

### Per device
| Control | What it does |
|---|---|
| **CH** | MIDI channel (1–16) that the device plays on |
| **RUN** | Runs only this device while the main transport is stopped. It lights whenever the device is playing. |
| **BYPASS** | Turns the device off completely, so it sends nothing |
| Colour strip | Green while playing, red when bypassed |

### Drum Pattern Sequencer
![Steps, long notes and flams](docs/images/steps-tie-flam.png)

- **10 lanes.** Use the **Select** row to pick a lane. Each lane has its own **note**: type `A4`, `C#3`, `Bb2` or `36`, or use **+ / −**.
- **Note preview** plays a lane's note when you click its Select button or change its note. Each preview can be turned off in ⚙ Settings.
- **1–64 steps** per pattern, edited in pages of 16 (**Edit Steps**). Steps past the pattern length are kept.
- **32 patterns per device**: banks **A–D** × **1–8**. While playing, a pattern change waits for the **next bar**, and the waiting pattern blinks.
- **Resolution** from 1/2 to 1/128, including triplets.
- **Dynamic** (velocity) has three levels: Hard, Medium and Soft, and you can set the velocity value of each. Click to enter a step with the selected level, **Shift-click** for Hard, **Option/Alt-click** for Soft, and **drag** to paint several steps.
- **Tie (long notes)**: turn on **Tie** (or hold **Cmd/Ctrl**), click a step and drag to the right. Those steps become **one long note**. Click a long note to remove it.
- **Flam**: turn on Flam to add a flam to new steps, or click the small dot above any step. **Flam time** is set in ms.
- **Shuffle** is set per pattern, with an amount knob.
- **Gate** sets the note length as a percentage of a step. On long notes, only the last step is shortened.
- **Pattern on / off** mutes playback while the sequencer keeps running.
- **Edit… menu**: copy, paste, clear, shift left/right, randomize and alter, for the whole pattern or only the selected lane. *Alter* moves notes around but keeps long notes in one piece.
- **Save .mid / Drag MIDI**: export the current pattern as a MIDI file, or drag it straight into your DAW.

### Melody Pattern Sequencer
![Melody Pattern Sequencer: rhythm and ties rings, tonality, harmony and pitch pad](docs/images/melody.png)

For **bass lines, leads and arpeggios**. You don't place notes one by one. You shape the part with a few controls and the device picks the notes, always in key and on the chords.

#### How it works

![Rhythm and Ties rings](docs/images/melody-rings.png)

1. **Rhythm ring: when a note is played.** The rhythm's notes are spread as evenly as possible over **16 or 32 steps**: 4 of 16 is four on the floor, and 6 or 7 of 16 is a syncopated groove. Drag up/down for more or fewer notes, sideways to turn the pattern.
2. **Ties ring: when the note slides.** A second, independent ring, with as many ties as you like. A tie plays **no new note**. The note that is sounding is held and its **pitch glides** (MIDI pitch bend) to the next note of the melody, like a finger sliding on a string. When a note and a tie fall on the same step, the note wins.
3. **Tonality: which notes exist.** Key plus 7 diatonic modes (Major … Locrian), 5 colour modes (harmonic/melodic minor, Phrygian dominant, …) or Atonal. The range is always 3 octaves; you only choose where it starts.
4. **Harmony: which chord each bar uses.** One chord per bar (1, 2, 4 or 8 bars) is generated from common progressions such as *i – VI – III – VII*. Click a chord to pick another, drag it up/down, or drag it onto another bar to swap.
5. **Pitch pad: where the melody goes.** A melody line runs through the loop (made for you with **New melody**, or drawn with the mouse). At each note it snaps to a **chord tone** of that bar (or to any scale note), so it always fits the harmony.
6. **Arpeggio (optional):** each note or tie steps through 2–5 notes of the chord (up, down, up-down, random).

![Harmony and pitch pad: violet notes are played, pink lines are pitch slides at ties](docs/images/melody-pad.png)

- **Violet** blocks on the pad are played notes. **Pink** lines are the slides at ties. The lit rows are the notes of each bar's chord.
- **Glide** sets the slide time, and **Bend range** must match your synth's pitch-bend range (default ±12).
- 32 patterns (A–D × 1–8), each with its own loop, rhythm, ties and harmony, plus gate, velocity, accent and swing.
- **Copy / Paste Harmony** gives a bass and a lead the same chords. **Save .mid / Drag MIDI** export the pattern, including the pitch bends.

![Melody controls](docs/images/melody-controls.png)

### Mono Pattern Sequencer
![Mono Pattern Sequencer: note, tie, velocity and curve lanes](docs/images/mono.png)

A classic **monophonic step sequencer** for bass lines, acid lines and modulation. Every step has a **note**, a **velocity** (0 = silent), a **tie** and a **curve** value, and you see all four lanes at once.

- **1–32 steps** per pattern, **32 patterns** (A–D × 1–8), resolution 1/2 to 1/128 with triplets, shuffle per pattern. Steps past the length are kept.
- **Note lane**: one octave at a time, picked with **C1–C5** on the right. Notes in other octaves show as arrows with their name.
- **Ties**: same pitch, one long note; another pitch, **legato** (the next note starts before the tied one ends, so a mono synth with portamento slides).
- **Curve lane** goes out as a **CC** (any number), **pitch bend** or **aftertouch**, unipolar or bipolar, stepped or **Smooth**.
- **Play order**: forward, backward, ping-pong or random (a fixed random order, so the timeline and exports repeat it).
- **Scale lock**: pick a key and scale and drawn notes snap to it; Random and Alter stay in it.
- **Transpose** the output (also per clip on the timeline), **Random**, **Alter**, reverse, double, shift, and **Save .mid / Drag MIDI** (notes and curve).

### Chord Pattern Sequencer
![Chord Pattern Sequencer: a folk guitar strum over four chords](docs/images/chord.png)

**Chords played like a guitarist or a pianist.** Pick **Guitar** or **Piano**, a technique and a style, and the chords of your key play in that style.

- **Guitar**: strumming (down, up, down-up, folk, pop 16ths, ballad), arpeggios (Travis picking, p-i-m-a fingerpicking, pinch ...), percussive (palm muting, chucking, rasgueado, funk scratch) and pulgar (thumb bass).
- **Piano**: block chords (solid, rolled, pulse, pumping), arpeggios (ascending, descending, cross-hand sweep, Alberti bass) and bass + chord (oom-pah / stride, ballad split, syncopated comping).
- **Rhythm row**: paint your own strokes (strums, chucks, palm mutes, rasgueado, rolls, bass notes, single chord notes, holds, ghost strokes).
- **One chord per bar** from the key and mode, with triads, 7ths, 6ths, add9, sus and power chords. **Auto**, **New chords** and **Vary** write them for you.
- **Strum** speed, **Let ring**, **Swing** and **Human** feel; **What plays** shows the notes; **Save .mid / Drag MIDI**.

### Karvan Drum
![Karvan Drum: a Persian 6/8 with tombak, dayereh and snaps](docs/images/karvan.png)

**An automatic oriental percussion ensemble.** Karvan (Persian for *caravan*) knows 140 rhythms from 11 regions: Persian (with Kurdish, Bandari, Lori, Khorasani, northern and Sufi styles: Shesh-o-Hasht, Baba Karam, Bandari, Daf Zikr ...), Arabic, Khaliji, Maghreb, Turkish, Balkan, Greek, Caucasus, Central Asia and Afghanistan, Indian talas and modern fusion.

- **Five parts**: hand drum, bass drum, frame drum, metal and hands, with 46 instruments (tombak, daf, dayereh, dohol, doholak, senj, zang, beshkan, ghashoghak, darbuka, riq, tabl, davul, zil, tapan, tabla, dhol, manjira and more).
- **Generated by the rules of each tradition**: Arabic tek-ka around a fixed iqa, Persian pelengs and riz rolls, Balkan mallet and switch, Indian theka and tihai, interlocking Gulf claps. Odd meters (7/8, 9/8, 10/8, 7/16, 11/16, 15/16 ...) included.
- **Sections** for a song: Groove, Variation, Fill, Break, Intro, Ending. **Complexity**, 1/2/4 **cycles**, **Generate** and **Vary**.
- **Fine-tune**: paint strokes (dum, tek, ka, slap, peleng, shake, dha, dhin, roll, flam, ghost notes), swap instruments, mute parts; **Ornaments, Accent, Swing, Human, Roll** knobs.
- **Sounds…** maps every sound to a MIDI note (General MIDI by default); one channel per part if you want.

### Karvan Melody
![Karvan Melody: Shur on the tar, kamancheh and santur over a Chaharmezrab](docs/images/karvan-melody.png)

**The melodic partner of Karvan Drum.** The same 140 styles, in 85 modes with their quarter tones: Persian dastgah and avaz (Shur, Homayun, Segah, Chahargah, Mahur, Dashti, Bayat-e Esfahan ...), Arabic maqamat, Turkish makams, Greek dromoi, mugham, maqom and Indian ragas.

- **Four parts**: lead, a second voice that plays the melody its own way (heterophony), accompaniment and bass or drone, with 34 instruments (tar, santur, kamancheh, ney, oud, qanun, sitar, duduk, tanpura ...).
- **Melodies by the rules of each tradition**: phrases that ask and answer on the shahed and the ist, ragas that skip degrees, sequences in dance tunes, ornaments (tahrir, trill, riz, mordent, slide).
- **Learned melodies**: 34 modes (Persian dastgahs, Turkish makams, Andalusian tab', Hindustani ragas) play phrases learned from their music, and Persian dance styles play song motifs learned from dance songs. Only counts are stored; the sources are in [CREDITS.md](CREDITS.md).
- **Quarter tones as pitch bend**, one channel per part. Paint notes as scale degrees, so they stay in the mode.

### Timeline (song mode)
![Timeline](docs/images/timeline-panel.png)

- Tick **Timeline** in the toolbar to arrange a song. A resizable panel at the bottom gets **one track per device**.
- A track is a row of **pattern clips** (A1–D8, or Rest) with **repeats**. A clip is as long as its pattern, so when a pattern gets longer or shorter, the track follows.
- Click **+** after a track to add the device's current pattern, drag a clip to move it, drag its right edge to repeat it, double-click to change the pattern.
- **Value lanes** under a track change settings per clip: **MIDI volume (CC 7)** for every device, plus gate, velocity, shuffle, flam, swing, accent, glide, key, octave or mute.
- **Loop section** with draggable start and end in the ruler: the song plays from bar 1, then loops that section **forever or N times** and goes on. An optional **END** marker stops the song. Follows MIDI clock, the host or PLAY ALL, and **HOST** fits the loop into the host's loop range.
- **Drag the playhead** in the ruler to play from any bar, or to jump there while playing.
- **MIDI export** of the whole song (one file, or one per device), to drag or save into your DAW.

### Transport & sync
![Toolbar](docs/images/toolbar.png)

- **PLAY ALL / STOP ALL** start or stop every device together. STOP ALL also stops devices started with RUN.
- **SYNC** follows **MIDI clock** (Start / Stop / Continue / Song Position / tempo) from any MIDI port, or the host transport. Turn it off to use SuperPattern's own **BPM** and the PLAY / STOP buttons.
- Works with hosts that **don't tell plugins when they play**, such as MPC Beats, through MIDI clock or by watching the song position.
- The status shows what is driving playback (MIDI clock, host or internal), the tempo, and how many devices are playing.

### MIDI routing
- **MIDI OUT**: send to any MIDI port, for example the macOS **IAC Driver**, **loopMIDI** on Windows, or hardware.
- **Virtual port** `SuperPattern Out` (macOS and Linux). It is created automatically, so other apps can pick it as an input.
- **To host**: also send notes on the plugin's own MIDI output, for hosts that route plugin MIDI.
- **MIDI IN**: the port to take MIDI clock from.

### Projects
- **PROJECT ▾** menu: New, Open…, Save, Save as…, and a list of the **20 most recent projects**.
- Projects are `.superpattern` files (XML), so they are easy to back up, share or version.
- When used as a plugin, the **host also saves the whole rack inside its own project**. Reopening a song brings everything back without opening any file.
- Old SuperPattern 0.x sessions are converted automatically.

<details>
<summary><b>More screenshots</b></summary>

**Timeline with the rack**

![Timeline](docs/images/timeline.png)

**All devices collapsed** (one line each, with a live mini step view)

![Collapsed rack](docs/images/collapsed.png)

**Empty rack**

![Empty rack](docs/images/empty-rack.png)

</details>

---

## Download & install

Get the latest build from the **[Releases page](https://github.com/Toranux/SuperPattern/releases)**.

| Platform | Download | Contents |
|---|---|---|
| macOS 11+ (Apple Silicon & Intel) | `SuperPattern-x.y.z-macOS.pkg` (installer, signed & notarized) or `-macOS.zip` | `SuperPattern.component` (AU), `SuperPattern.vst3`, `SuperPattern.app` |
| Windows 10/11 (64-bit) | `SuperPattern-x.y.z-Windows.zip` | `SuperPattern.vst3`, `SuperPattern.exe` |
| Linux x86-64 | `SuperPattern-x.y.z-Linux.tar.gz` | `SuperPattern.vst3`, `SuperPattern` (standalone) |

Install folders, first-run steps and MIDI routing for each OS are in **[Install & MIDI routing](https://superpattern.toranux.com/install.html)**.

## Quick start

1. **Load SuperPattern** in your host (as an instrument, AU or VST3), or open the **standalone app**.
2. Click **+ ADD DEVICE → Drum Pattern Sequencer**.
3. Set **MIDI OUT** to where your instrument listens: a virtual port (IAC / loopMIDI), hardware, or **To host**.
4. Pick a **CH**annel and make your instrument track listen to that port and channel.
5. Click some steps and press **PLAY ALL**, or press Play in your host with **SYNC** on.

The [User Guide](https://superpattern.toranux.com/guide/index.html) explains every control.

## Using it with MPC Beats

MPC Beats can't route a plugin's MIDI output to another track, and it doesn't tell plugins when it is playing. SuperPattern works around both with the macOS **IAC Driver** (or **loopMIDI** on Windows) and **MIDI clock**:

1. Turn on the IAC bus (Audio MIDI Setup → MIDI Studio → IAC Driver → *Device is online*).
2. In MPC Beats, open **Preferences → MIDI/Sync**:
   - next to *IAC Driver Bus 1* under **Input Ports**, turn **GLOBAL** off and **TRACK** on,
   - under **Output Ports**, turn **SYNC** on for *IAC Driver Bus 1*,
   - set **Sync Output** to **MIDI Clock**.
3. In SuperPattern, set **MIDI OUT** and **MIDI IN** to *IAC Driver Bus 1* and turn **To host** off.
4. On each instrument track, set **Input Port** to *IAC Driver Bus 1*, set **Input Ch** to the device's channel, and set **Monitor** to **Merge**.

The step-by-step guide, with plugin vs standalone and troubleshooting, is in **[MPC Beats guide](https://superpattern.toranux.com/mpc-beats.html)**.

---

## Play it with an AI

Claude, ChatGPT (through Codex), Cursor and other AI assistants can build and play patterns for you. MCP is built into SuperPattern, so there is nothing else to install. Ask *"make a dark minor techno loop at 128 bpm and play it"* and the AI adds the devices, writes every step, sets the tempo and presses play. It can reach every control the window has, undo its steps, and look at the window.

Add SuperPattern to your AI app as an MCP server with this command (it opens SuperPattern when it is not running):

```bash
claude mcp add superpattern -- /Applications/SuperPattern.app/Contents/MacOS/superpattern-mcp --mcp
```

Setup for Claude Desktop, Codex (ChatGPT) and Cursor is in [AI control](https://superpattern.toranux.com/ai-control.html#connecting-an-ai-app). **⚙ Settings → AI assistants** shows the command for your computer and turns it off.

---

## Documentation

All documentation lives on the website, **[superpattern.toranux.com](https://superpattern.toranux.com)**, with search and one page per device. Its sources are the Markdown files in [`docs/`](docs).

| Document | For |
|---|---|
| [User Guide](https://superpattern.toranux.com/guide/index.html) | Every control, shortcut and workflow |
| [Install & MIDI routing](https://superpattern.toranux.com/install.html) | Installing and routing MIDI on macOS, Windows and Linux |
| [MPC Beats guide](https://superpattern.toranux.com/mpc-beats.html) | Setup, plugin vs standalone, troubleshooting |
| [Building](https://superpattern.toranux.com/developers/building.html) | Compiling, tests, screenshots, releases |
| [AI control](https://superpattern.toranux.com/ai-control.html) | The control API and the MCP server for Claude, ChatGPT and other AIs |
| [Architecture](https://superpattern.toranux.com/developers/architecture.html) | How the code works and how to add a new device type |
| [Changelog](https://superpattern.toranux.com/changelog.html) | What changed in each version |
| [Contributing](CONTRIBUTING.md) | How to send changes |

## Building from source

```bash
git clone https://github.com/Toranux/SuperPattern.git
cd SuperPattern
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

On macOS, `./build_mac.sh` does the same and installs the plugins. JUCE 8 is downloaded automatically. See [Building](https://superpattern.toranux.com/developers/building.html) for requirements, tests and options.

## Platform support

| | macOS | Windows | Linux |
|---|---|---|---|
| AU | ✅ | — | — |
| VST3 | ✅ | ✅ | ✅ |
| Standalone app | ✅ | ✅ | ✅ |
| Built-in virtual MIDI port | ✅ | ❌ (use loopMIDI) | ✅ (ALSA) |
| MIDI clock sync | ✅ | ✅ | ✅ |
| Tested by hand | ✅ MPC Beats, macOS | builds in CI | builds and tests in CI |

## Roadmap

- More device types (the architecture is ready for them)
- Per-lane mute / solo and per-lane velocity curves
- Ramps (gradual changes) in timeline value lanes
- Keyboard shortcuts

Ideas and bug reports are welcome in [Issues](https://github.com/Toranux/SuperPattern/issues).

## License

SuperPattern is free software under the **GNU Affero General Public License v3.0**. See [LICENSE](LICENSE).

It is built with [JUCE](https://juce.com), which is used here under JUCE's AGPLv3 option. VST is a trademark of Steinberg Media Technologies GmbH. Audio Units is a trademark of Apple Inc. MPC is a trademark of inMusic Brands. SuperPattern is not affiliated with any of them.

Karvan Melody's learned melodies were measured from open corpora of Persian, Turkish, Arab-Andalusian and Indian music (counts only, no melody stored). The sources are credited in [CREDITS.md](CREDITS.md).
