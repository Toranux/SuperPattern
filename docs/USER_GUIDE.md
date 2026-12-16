# SuperPattern User Guide

This guide covers every control in SuperPattern. For installation and MIDI routing on your computer, see [PLATFORMS.md](PLATFORMS.md). For MPC Beats, see [MPC_BEATS.md](MPC_BEATS.md).

- [Concepts](#concepts)
- [The toolbar](#the-toolbar)
- [Devices in the rack](#devices-in-the-rack)
- [Drum Pattern Sequencer](#drum-pattern-sequencer)
- [Melody Pattern Sequencer](#melody-pattern-sequencer)
- [Mono Pattern Sequencer](#mono-pattern-sequencer)
- [Chord Pattern Sequencer](#chord-pattern-sequencer)
- [Karvan Drum](#karvan-drum)
- [Karvan Melody](#karvan-melody)
- [Timeline (song mode)](#timeline-song-mode)
- [Projects and saving](#projects-and-saving)
- [Settings](#settings)
- [The window](#the-window)
- [Mouse & keyboard reference](#mouse--keyboard-reference)
- [FAQ](#faq)

---

## Concepts

- **SuperPattern only sends MIDI.** It never makes sound. Route its output to the instruments that should play.
- The window is a **rack**. You add **devices** to it, and every device is an independent sequencer with its own patterns and its own **MIDI channel**.
- All devices share one **transport**. It can come from MIDI clock, the host, or SuperPattern's own clock. A single device can also be started by itself with **RUN**.

![Main window](images/main.png)

---

## The toolbar

![Toolbar](images/toolbar.png)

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

Under the logo, **↶ Undo** and **Redo ↷** step through your edits (see [Projects](#projects-and-saving)).

### Row 2

| Box | Control | Description |
|---|---|---|
| **PROJECT** | **PROJECT ▾** | New, Open…, Save, Save as…, and the 20 most recent projects. See [Projects](#projects-and-saving). |
| | Project name | Name of the current `.superpattern` file, or *Untitled project*; **•** = unsaved changes. Hover to see the full path. |
| **RACK** | **+ ADD DEVICE ▾** | Adds a device of the chosen type at the bottom of the rack. |
| | **Collapse all / Expand all** | Fold or unfold every device. |
| **OPTIONS** | **Timeline** | Turns on song mode and shows the [timeline](#timeline-song-mode) at the bottom of the window. Off: every device plays its selected pattern, as before. |
| | **⚙ Settings** | Preview options, AI assistants (and the audio / MIDI device settings in the standalone app). See [Settings](#settings). |
| **STATUS** | | What drives playback (`▶ MIDI clock`, `▶ host`, `▶ internal` or `■ stopped`), the current BPM, and how many devices are playing. |

### How playback is chosen

SuperPattern picks the first source in this list that applies:

1. **MIDI clock** on MIDI IN is running (needs SYNC on).
2. The **host** is playing (needs SYNC on). This includes hosts that only move the song position without saying "playing".
3. **PLAY ALL** is on, using the internal BPM.
4. Otherwise, only devices started with **RUN** play, each from its own beginning, at the current tempo.

When the transport starts, every non-bypassed device starts at step 1. A pattern change requested during playback happens on the next bar line.

---

## Devices in the rack

![Collapsed rack](images/collapsed.png)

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

---

## Drum Pattern Sequencer

The first device type. It has 10 lanes (notes), up to 64 steps, and 32 patterns.

### Pattern area

Three groups sit in small boxes: **PATTERN** (Bank A–D, 1–8, Pattern on/off), **SHUFFLE** (Shuffle and its amount) and **DYNAMICS / VELOCITY** (each level next to its velocity).

| Control | Description |
|---|---|
| **Bank A–D** | Choose a bank. Pick the bank first, then the pattern number. |
| **1–8** | Select a pattern in the current bank. While playing, the change waits for the next bar, and the waiting pattern blinks. |
| **Pattern on / off** | Pattern playback on/off. When off, the device keeps time but sends no notes, which is useful for muting a part in sync. |
| **STEPS** | Pattern length, 1–64. Steps past the length are kept, just not played. |
| **Tie** | Long-note mode. See [Long notes](#long-notes-tie). |
| **RESOLUTION** | How long one step is: 1/2, 1/4, 1/8, 1/16, 1/32, 1/64 and 1/128, plus triplet versions (T). |
| **Shuffle** | Swing on/off for this pattern. |
| Shuffle amount (knob) | How much every second step is delayed, shared by all patterns of the device. 0 % is straight and 100 % is a half-step delay. |
| **EDIT STEPS** | Which 16 steps you see: 1–16, 17–32, 33–48 or 49–64. Pages past the length are dimmed but can still be edited. |
| **Hard / Medium / Soft** | Velocity level for new steps. |
| **Flam** | When lit, new steps get a flam. |
| **FLAM TIME** | Delay between the grace hit and the main hit, 1–80 ms. Several flams in a row sound like a roll. |
| **GATE** | Note length as a percentage of one step, 5–100 %. |
| Velocity sliders | The MIDI velocity sent for Hard, Medium and Soft steps; each slider is on the row of its level. |

### Select row and notes

- The **Select** buttons (1–10) pick the lane you edit. Each button shows that lane's note, e.g. `1 C1`.
- **Clicking a Select button plays its note** (preview), so you can hear which sound it is.
- **NOTE** sets the selected lane's note. Use **+ / −**, or type:
  - a name: `A4`, `C#3`, `Db2`, `F-1` (middle C is **C3** = 60),
  - or a number: `36`.

  The new note is previewed. Default notes follow the General MIDI drum map: 36 kick, 38 snare, 42 closed hat, 46 open hat, 39 clap, 41 / 45 toms, 49 crash, 51 ride, 37 rim.

### Step grid

![Steps](images/steps-tie-flam.png)

| Action | Result |
|---|---|
| Click an empty step | Adds a hit with the selected **Dynamic** |
| **Shift**-click | Adds a **Hard** hit |
| **Option / Alt**-click | Adds a **Soft** hit |
| Click a step with the same dynamic | Removes it |
| Click a step with another dynamic | Changes its dynamic |
| Click and **drag** | Paints or erases across several steps |
| Click the **dot above a step** | Turns flam on or off for that step (drag works too) |

Colours: **amber** is Hard, **teal** is Medium and **dark teal** is Soft. The step that is playing has a **white frame**.

### Long notes (Tie)

Several steps can become **one long note**:

1. Turn on **Tie**, or just hold **Cmd** (macOS) / **Ctrl** (Windows/Linux) while you drag.
2. **Click the first step and drag to the right.** The note stretches to where you release, and stops before the next note in the lane.
3. **Click a long note to remove it** in Tie mode. In normal mode, clicking any part of it also removes it.

A long note is played **once** and held across the tied steps. **Gate** shortens only its last step, so use 100 % for a fully connected note. Long notes are kept by Shift, Alter, copy/paste, MIDI export and saving.

### Edit… menu

| Item | Description |
|---|---|
| Copy / Paste Pattern | Copy the current pattern, then paste it into another pattern or another device |
| Clear Pattern | Removes every step, keeping length and resolution |
| Shift Pattern Left / Right | Rotates all lanes by one step within the length |
| Randomize Pattern | New random steps in all lanes |
| Alter Pattern | Moves the existing notes to new positions, with long notes kept whole |
| Shift / Randomize / Alter **Lane** | The same, but only for the selected lane |

### MIDI export

- **Save .mid** writes the current pattern as a one-loop MIDI file, with shuffle, flams and long notes, at the current tempo.
- **Drag MIDI**: drag this box into your DAW or Finder / Explorer to drop the pattern as a `.mid` file.

---

## Melody Pattern Sequencer

A melodic device for bass lines, leads and arpeggios. You don't enter notes one by one. You shape the part with a few controls and the device works out the notes, always in key and on the chords.

![Drums, a Melody bass and a collapsed Melody lead, playing](images/melody-rack.png)

### How a note is made

Every step of the loop goes through the same questions:

1. **Is there a rhythm note on this step?** (Rhythm ring) If yes, a new note starts.
2. **If not, is there a tie?** (Ties ring) If yes, no new note starts. The note that is sounding is held and its pitch **slides** to the new pitch with MIDI pitch bend.
3. **Which pitch?** The melody line on the pitch pad gives a height. It is snapped to the **tonality** (key + mode), and by default to a note of **this bar's chord** (harmony).
4. **Arpeggio on?** Then each note or tie moves to the next note of a 2–5 note chord built from that pitch.

Rhythm, ties, harmony and melody are generated for you. Everything can be changed by dragging, and every pattern keeps its own.

The range is always **three octaves** and the scale always has **7 notes per octave** (or all 12 in *Atonal*), so there are no range or scale-step settings.

![Melody Pattern Sequencer](images/melody.png)

### Pattern area

![Melody controls](images/melody-controls.png)

The PATTERN box is the same on every device: **Bank A–D** and **1–8** pick one of 32 patterns, **Pattern on / off** mutes playback, and while playing the change waits for the next bar. Each pattern keeps its own loop: bars, rhythm, ties, arpeggio, harmony and melody.

### Rhythm and Ties rings

![Rhythm and Ties rings](images/melody-rings.png)

| Action | Rhythm ring | Ties ring |
|---|---|---|
| Drag **up / down** (or mouse wheel) | More or fewer notes in the ring | More or fewer ties in the ring |
| Drag **sideways** | Turns the rhythm (moves every note by one step) | Turns the ties |
| **Double-click** | Back to the start (no turn) | Back to the start |

The number in the middle is the note count (rhythm) or the tie count (**OFF** = no ties). Each ring spreads its steps as evenly as possible, so 4 of 16 is four on the floor and 7 of 16 gives a syncopated groove.

The two rings are independent, and you can have **more ties than notes**:

- A **rhythm** step **plays a note** (note-on). It is the only thing that starts a note.
- A **tie** step **does not play a note**. The note that is already sounding is held, and its **pitch slides with pitch bend** from its current pitch to the melody's pitch at the tie, so note 1 becomes note 2 in one continuous sound. If the pitch is the same, the note simply keeps sounding.
- When a step has both, **the rhythm wins** and a new note is played. On the Ties ring these overridden ties are faded. Before every new note the pitch bend goes back to the centre.
- Ties need a note to bend, so ties alone (0 rhythm notes) are silent, and a tie inside an erased part of the melody ends the note.

**GLIDE** (right of the pad) sets how long the slide takes, in % of a step (0 % jumps). A slide always finishes before the next note or tie. **BEND RANGE** must match the pitch-bend range of your synth (default ±12 semitones). Set the synth to the same value, or the bends land on the wrong note. Larger jumps than the range stop at the range.

On the pitch pad, violet is the played note and pink lines show where it slides to a new pitch.

### Loop

| Control | Description |
|---|---|
| **BARS** | Loop length: 1, 2, 4 or 8 bars. One chord per bar. |
| **RING** | Size of the rhythm ring: 16 steps, or 32 for a longer, double-size rhythm. |
| **STEP** | Length of one step: 1/8, 1/16 or 1/32. |

### Tonality

| Control | Description |
|---|---|
| **KEY** | Root note, C to B. |
| **RANGE** | Where the three-octave range starts, for example `C2-C5` for a bass or `C4-C7` for a lead. |
| Top row | The seven diatonic modes: Major, Dorian, Phrygian, Lydian, Mixolydian, Minor, Locrian. |
| Bottom row | Colour modes: Harmonic minor, Melodic minor, Phrygian dominant, Lydian dominant, Mixolydian b6, plus **Atonal** (all 12 notes, no chords). |

The tonality belongs to the device, so all its patterns use it. Chord names update when you change it.

### Arpeggio and notes

| Control | Description |
|---|---|
| **ARPEGGIO** | **Off** plays the melody line. **2–5**: every note or tie moves to the next note of a 2–5 note chord built upward from the melody note, so ties make a sliding arpeggio. |
| Arp order | Up, Down, Up-Down or Random. |
| **NOTES FROM** | *Chord tones*: every note is in the bar's chord. *Chord on beats*: chord notes on the beat, any scale note in between. *Whole scale*: any scale note. |

### Harmony

The **HARMONY** row shows the chord of each bar (name and roman numeral, e.g. `Am  i`). The playing bar has a white frame.

| Action | Result |
|---|---|
| **Click** a chord | Choose a chord from the list |
| Drag a chord **up / down** | Steps through the chords of the key |
| Drag a chord **onto another bar** | Swaps the two chords |
| **New harmony** | A new progression made from common patterns |

You hear the chord when you change it, as long as preview is on and the device is not playing.

### Pitch pad (melody)

![Harmony and pitch pad](images/melody-pad.png)

The large area below the harmony is the melody: **time from left to right, pitch from bottom to top**, across the whole loop. The lit rows are the notes of each bar's chord, and the darker lines are the roots.

- **Drag** to draw the melody line (the thin line). The blocks show the notes that actually play after rhythm, ties, harmony and arpeggio are applied. Violet blocks are played notes, and pink lines and blocks show the same note bent to a new pitch at a tie.
- **Alt / Option-drag** or **right-drag** erases. Erased parts are silent, so you can leave space between phrases.
- **New melody** writes a new line: a short motif repeated over the loop with a small answer.

### Feel

| Control | Description |
|---|---|
| **GATE** | Note length as a part of the time until the next note, 5–95 %. A note is always held through its ties. |
| **GLIDE** | Slide time of a tie, 0–200 % of a step. |
| **BEND RANGE** | Pitch-bend range in semitones (±1–48). Must match the synth. |
| **VELOCITY** | Velocity of all notes. |
| **ACCENT** | Extra velocity on the beat. |
| **SWING** | Delays every second step, 0–100 %. |

### Edit… menu and export

| Item | Description |
|---|---|
| Copy / Paste Pattern | The whole pattern, also between devices |
| Shift Left / Right | Moves the melody and the rhythm by one step |
| Random Rhythm | New note count and turn, new ties |
| New / Copy / Paste Harmony | Copy a progression to another pattern or another Melody device, so a bass and a lead play the same chords |
| New Melody / Clear Melody | New line, or silence everywhere (then draw your own) |

**Save .mid** and **Drag MIDI** export the current pattern, with ties, arpeggio and swing, as one full loop.

---

## Mono Pattern Sequencer

A monophonic step sequencer: one note at a time, for bass lines, acid lines, leads and modulation. Every step has four values, each in its own lane, and all lanes are shown together with their steps lined up:

1. **Note**: the pitch of the step.
2. **Tie**: hold the note into the next step.
3. **Velocity**: how hard the step plays. **0 means silent**: the step keeps its note but plays nothing.
4. **Curve**: a value 0–127 sent as a controller, pitch bend or aftertouch, independent of the notes.

![Mono Pattern Sequencer](images/mono.png)

### Pattern, steps and playback

| Control | Description |
|---|---|
| **Bank A–D**, **1–8** | Pick one of 32 patterns. While playing, the change waits for the next bar and the waiting pattern blinks. |
| **Pattern on / off** | Off: the pattern is silent from now on, the sequencer keeps counting. |
| **STEPS** | 1–32 steps (or the **8 / 12 / 16 / 32** shortcuts). A shorter pattern keeps the hidden steps; they come back when you make it longer. |
| **RATE** | Length of one step, 1/2 to 1/128, with triplets. |
| **ORDER** | **Forward**, **Backward**, **Ping-pong** (there and back, the end steps once) or **Random**. Random is a fixed random order, so the same bar always plays the same way, on the timeline and in exports. |
| **Shuffle** | Shuffle for this pattern: every second step comes later. The amount is **SWING**. |
| **GATE LENGTH** | Length of a note that isn't tied, 5–95 % of a step. |
| **SWING** | Shuffle amount for the patterns that have Shuffle on. |

### Note lane

- One octave is shown at a time. **C1 … C5** on the right pick it (middle C = C3). A note in another octave is shown as an **arrow** at the top or bottom edge with its name.
- **Click or drag** to set the notes. A silent step gets velocity 100 when you draw a note on it.
- **Alt / Option-drag** or **right-drag** silences steps (velocity 0). The note is kept and shown as an outline.
- **Shift-drag** adds ties as you draw.
- Click a key of the small keyboard on the left to hear the note.
- With a **scale** (see below), the rows outside the scale are darker and drawn notes snap to the scale.

### Ties

The **TIE** row also shows the step numbers. Click a step to tie it to the next one, drag to tie or untie several.

- **Tie into the same pitch**: one long note, no new note-on.
- **Tie into another pitch**: **legato**. The next note starts a moment before the tied note ends. On a mono synth with legato or portamento this slides into the new note (an acid slide).
- **Tie into a silent step**: the note is held one step longer.
- A tie on a silent step does nothing (shown faded).

### Velocity lane

Drag the bars up and down. Drag a bar to the floor (or Alt / right-drag) to silence a step. Shift-drag also ties.

### Curve lane

One value per step, drawn like the velocity. Alt / right-drag empties a step. **CURVE OUT** sets where it goes:

| Control | Description |
|---|---|
| Destination | **Off**, **CC** (pick the number, e.g. 74 = cutoff on many synths, 1 = mod wheel), **Pitch bend** or **Aftertouch** (channel pressure). |
| **Uni / Bi** | **Unipolar**: the curve goes up from 0, empty steps send 0. **Bipolar**: 0 is in the middle, the curve goes up and down from it, empty steps send the middle (no bend, centre pan). |
| **Smooth** | Glide from each step to the next instead of jumping. |

A value is only sent when it changes. The curve plays on every step, also on silent ones, and isn't changed by Transpose.

### Scale

| Control | Description |
|---|---|
| **KEY** and scale | **Chromatic** (all notes, the default) or one of 12 scales. With a scale, drawn notes snap to it, the rows outside it are darker, and Random and Alter only use its notes. |
| **TRANSP** | Transposes the output by ±24 semitones. The pattern stays as drawn. Can be changed per clip on the timeline. |

### Tools and Edit… menu

| Item | Description |
|---|---|
| **Random** | A new pattern around the shown octave: notes (in the scale), velocities, ties and a curve. |
| **Alter** | Changes some steps a little: other notes from the pattern or the next scale note, velocities, a few ties and curve values. An empty pattern stays empty. |
| Copy / Cut / Paste / Clear Pattern | The whole pattern, also between Mono devices. Clear keeps length, rate, order and shuffle. |
| Shift Left / Right | Moves every lane by one step (wraps around). |
| Reverse | Plays the pattern backwards, ties included. |
| Double Length | Copies the steps after themselves (up to 32). |
| Transpose Up / Down, Octave Up / Down | Moves the notes. The curve stays. |
| Clear Curve | Empties the curve lane only. |

**Save .mid** and **Drag MIDI** export the current pattern as one full pass (ping-pong: there and back), with notes, ties, velocity and the curve.

### On the timeline

Value lanes on the Mono track: MIDI volume, gate, velocity (as a percentage), shuffle, transpose and mute.

---

## Chord Pattern Sequencer

Chords played like a guitarist or a pianist. Each bar has one chord from your key, and a **rhythm row** says how the chord is played: strums, single notes, muted chucks, bass notes, rolls. Ready-made **styles** fill the row in for you, grouped by technique.

![Chord Pattern Sequencer](images/chord.png)

### Pattern, instrument and tonality

| Control | Description |
|---|---|
| **Bank A–D**, **1–8** | Pick one of 32 patterns. While playing, the change waits for the next bar and the waiting pattern blinks. |
| **Pattern on / off** | Off: the pattern is silent from now on, the sequencer keeps counting. |
| **GUITAR** | Six strings, a barre shape with the root on the low string (E1 to D#2). Strums run across the strings, a few ms apart. |
| **PIANO** | The root in the left hand (C1 to B1), the chord in the right hand, in the inversion closest to middle C, so chord changes move little. |
| **KEY** and scale | The chords come from this key and scale (12 modes). |
| **OCTAVE** | Moves every chord up or down by octaves (−2 to +2). |

### Style

The top row shows the techniques of the instrument, the row under it the styles of one technique. Click a style to write its rhythm, step size and Let ring into the pattern. The text on the right says what it does and shows its rhythm. Once you change a stroke, the pattern has its own rhythm (the style button goes dark).

| Instrument | Technique | Styles |
|---|---|---|
| Guitar | **Strumming** | Downstrokes, Upstrokes (off-beat skank), Down-up 8ths, Folk D-DU-UDU, Pop 16ths, Ballad |
| Guitar | **Arpeggios** | Ascending, Descending, Travis picking, Fingerpicking (p-i-m-a), Pinch |
| Guitar | **Percussive** | Palm muting, Chucking (slap on 2 and 4), Rasgueado, Funk scratch |
| Guitar | **Pulgar** | Thumb + chord, Pulgar melody, Thumb + strum |
| Piano | **Block chords** | Solid block, Rolled up, Rolled down (harp), Quarter pulse, Eighth pumping |
| Piano | **Arpeggios** | Ascending, Descending, Cross-hand sweep, Alberti bass |
| Piano | **Bass + chord** | Oom-pah / stride, Ballad split (1-5-8 + chord), Syncopated comping |

### Chords

- **BARS** sets the loop: 1, 2, 4 or 8 bars, one chord per bar.
- Each label shows the roman numeral and the chord name. The playing chord is lit in copper.
- **Drag a chord up or down** for another chord of the scale. **Click** it for a menu: the 7 chords of the scale and the **chord type**: Triad, 7th, 6th, Add9, Sus2, Sus4 or Power (root and fifth). Types are built from the scale, so they always fit the key. **Use … on every bar** gives all bars the same type.

### What plays

The window under the chords shows the notes the pattern plays, bar by bar, so you see the strums, the arpeggios and how long notes ring. It is read only and follows every change.

### Rhythm row

One cell per step. **Click or drag** to paint the stroke picked in the row below it. **Shift** paints it soft (a ghost note, 60 % velocity), **Alt / Option** or **right-drag** paints a rest. The rhythm repeats over the bars and starts again at the start of the loop. The step size (**1/8, 1/8T, 1/16, 1/16T**) and the number of steps (**1–32**) are on the left; steps past the length are kept for later.

| Stroke | Guitar | Piano |
|---|---|---|
| **D** down | All six strings, low to high | The whole chord at once |
| **U** up | The top four strings, high to low | The right hand |
| **X** muted | A chuck: all strings, short and dead | A short stab of the right hand |
| **M** palm mute | The three low strings, short | The bass note, short |
| **R** rasgueado | Four fast strums in one step | Four fast chords in one step |
| **>** / **<** rolled | A slow roll up / down over half a step | A harp roll up / down |
| **B** bass | The root on the low string | The left-hand root |
| **F** alternate bass | The fifth on the next string | The fifth above the root |
| **O** bass octave | The root an octave up | The root an octave up |
| **T** upper part | The top four strings together | The right hand together |
| **P** pinch | Bass and top string together | Bass and top note together |
| **1–9** | One string, 1 = the lowest | One note, 1 = the bass |
| **-** hold | The stroke before rings on | |
| **.** rest | Silence | |

Digits past the top of the chord climb on in octaves, so `1234567898765432` sweeps over several octaves.

**Let ring** (per pattern): notes sound on until a rest, a muted stroke (X, M), a new chord, or the same string again. Off: each stroke ends at the **Gate** before the next one.

### Feel

| Knob | Description |
|---|---|
| **VELOCITY** | Velocity of a normal stroke. Soft strokes play at 60 %, up strums a little softer than down strums. |
| **GATE** | Note length when Let ring is off, 5–100 % of the time to the next stroke. |
| **STRUM** | Time between two strings of a strum, 0–60 ms. A piano plays its chords almost together. |
| **SWING** | Delays every second step. |
| **HUMAN** | Small changes of timing and velocity, like a player. They are the same on every pass, so the timeline and exports repeat them. |

### Tools and Edit… menu

| Item | Description |
|---|---|
| **Auto** | A random style of the instrument and a new chord progression. |
| **New chords** | A new progression from the key and scale, mostly plain chords with a few 7ths, sus and add9. The rhythm stays. |
| **Vary** | Changes a few strokes: soft ↔ accent, a hold, a stroke borrowed from elsewhere. The first stroke stays. |
| Copy / Cut / Paste Pattern | The whole pattern, also between Chord devices. |
| Clear Rhythm | Rests only. Chords, length and step size stay. |
| Shift Left / Right | Rotates the rhythm by one step. |
| Back to *style* | Writes the style's rhythm again. |
| Every Bar Becomes | One chord type for all bars. |

**Save .mid** and **Drag MIDI** export one pass of the loop.

### On the timeline

Value lanes on the Chord track: MIDI volume, gate, velocity, strum, swing, humanize, key, octave and mute.

## Karvan Drum

**An automatic oriental percussion ensemble.** Karvan (Persian for *caravan*) covers the rhythms along the old caravan routes: Persian, Kurdish, Arabic, Khaliji, Maghreb, Turkish, Balkan, Greek, Caucasus, Central Asia and Afghanistan, India, and modern fusion. Pick a region and a style; the device writes every part of the ensemble by the rules of that tradition. Then fine-tune by hand.

![Karvan Drum](images/karvan.png)

### How it works

1. **A style is a rhythmic cycle**: an *iqa* (Arabic), an *usul* (Turkish), a *zarb* pattern (Persian), a *tala* (Indian), an aksak dance meter (Balkan). Its beat groups (e.g. 2+2+3 in a 7/16 Ruchenitsa) are drawn as lines in the grid.
2. **Five parts play it**: **Drum** (hand drum: tombak, darbuka, tabla, doholak ...), **Bass drum** (dohol, davul, tapan, dhol, tabl ...), **Frame drum** (daf, dayereh, riq, def, bendir ...), **Metal** (senj, zang, zil, sagat, manjira, chimta, qraqeb) and **Hands** (claps, beshkan snaps, ghashoghak spoons, khartal, dandiya sticks). Each style comes with its own instruments.
3. **The generator follows the tradition's rules.** The cycle itself never moves. Around it:
   - **Persian**: bak strokes, the snapped *peleng* and finger strokes; phrases end in a *riz* (a fast roll). Snaps on the off-beats, dohol on the dotted beats in Bandari.
   - **Arabic, Khaliji, Maghreb, Turkish**: *tek-ka* between the strokes (right hand on the even steps, left on the odd), a *ka* just before a dum, slaps in variations, tek-ka streams as fills. In the Gulf two groups of claps interlock.
   - **Balkan, Greek, Caucasus**: the big drum's mallet marks each beat group, the thin switch runs on the off-beats; fills hammer the beats and roll.
   - **Indian**: the *theka* (the bols) stays as it is; variations add *te-ka* between the bols; the fill is a *tihai*, a phrase played three times that lands on *sam*.
4. **Fine-tune**: paint strokes, swap instruments, switch parts on and off, and shape the feel with the knobs.

### Pattern, region and style

| Control | Description |
|---|---|
| **Bank A–D**, **1–8** | 32 patterns. Each starts with another style (A Persian, B Arabic and the Gulf, C Turkish, Balkan and Greek, D India and Central Asia). While playing, a new pattern starts when the playing one has finished its loop (odd meters don't fill whole bars). |
| **REGION** | Shows the groups and styles of a region. Nothing changes until you click a style. |
| **STYLE** | The top row: the groups of the region (e.g. Persian: Classical, Tehrani & Pop, Bandari & South, Kurdish, Lori & Bakhtiari, Khorasan & East, North, Sufi & Zurkhaneh). Below: the styles of a group. Click one to take its cycle, step size, swing and instruments, and write the pattern. The text on the right shows its meter, tempo range and instruments. |

| Region | Group | Styles |
|---|---|---|
| Persian | Classical | Chaharmezrab (6/8), Reng (6/8), Zarbi 2/4 (2/4), Pish-daramad (4/4), Zarbi 7/8 (7/8 (3+2+2)), Zarbi 5/8 (5/8 (2+3)), Tasnif 6/8 (slow) (6/8) |
| Persian | Tehrani & Pop | Shesh-o-Hasht (6/8), Baba Karam (6/8 (2 bars)), Persian Pop 6/8 (6/8), Persian Pop 4/4 (4/4) |
| Persian | Bandari & South | Bandari (6/8), Bandari 2/4 (2/4), Leva (12/8), Bushehri Dammam (4/4) |
| Persian | Kurdish | Halparke (Garyan) (2/4), Se Pey (3/4), Chapi (2/4), Kurdish 7/8 (7/8 (2+2+3)), Daf Zikr (4/4), Daf 6/8 (6/8) |
| Persian | Lori & Bakhtiari | Dastmal-bazi (6/8), Chub-bazi (2/4), Sangin Sama (6/8), Se-pa (3/4) |
| Persian | Khorasan & East | Kormanji (6/8), Khorasani 7/8 (7/8 (3+2+2)), Baluchi (6/8) |
| Persian | North | Gilaki (6/8), Mazandarani (2/4), Shomali Pop (6/8), Turkmen (2/4) |
| Persian | Sufi & Zurkhaneh | Zurkhaneh: Mil (6/8), Zurkhaneh: Charkh (2/4), Sama' 6/8 (6/8) |
| Arabic | Egyptian | Maqsum (4/4), Baladi (4/4), Saidi (4/4), Malfuf (2/4), Ayyub (2/4), Fallahi (2/4), Zaffa (4/4), Karachi (2/4), Wahda (4/4) |
| Arabic | Classical (Tarab) | Masmoudi Kabir (8/4), Sama'i Thaqil (10/8), Sama'i Darij (3/4), Dawr Hindi (7/8 (3+2+2)), Jurjina (10/16 (3+2+2+3)), Nawakht (7/8 (2+2+3)) |
| Arabic | Levant & Iraq | Dabke (4/4), Chobi (2/4), Hecha (2/4) |
| Khaliji (Gulf) | Gulf | Khaliji (2/4 (3+3+2)), Samri (2/4), Adani (2/4), Sawt (4/4), Ardah (4/4), Liwa (12/8) |
| Maghreb | Morocco | Chaabi (6/8), Gnawa (12/8), Aissawa (6/8), Ahidous (6/8) |
| Maghreb | Algeria, Tunisia, Libya | Rai (4/4), Fazzani (6/8) |
| Turkish | Classical usul | Sofyan (4/4), Duyek (8/8), Semai (3/4), Turk Aksagi (5/8 (2+3)), Devr-i Hindi (7/8 (3+2+2)), Aksak (9/8 (2+2+2+3)), Aksak Semai (10/8 (3+2+2+3)), Curcuna (10/8 (3+2+2+3)) |
| Turkish | Folk (Halk) | Halay (4/4), Karsilama (9/8 (2+2+2+3)), Zeybek (9/4 (2+2+2+3)), Horon (7/16 (2+2+3)), Bar (2/4), Teke Zortlatmasi (9/8 (2+2+2+3)) |
| Turkish | Roman | Roman Havasi (9/8 (2+2+2+3)), Ciftetelli (8/8) |
| Balkan | Bulgarian & Macedonian | Ruchenitsa (7/16 (2+2+3)), Paidushko (5/16 (2+3)), Daychovo (9/16 (2+2+2+3)), Kopanitsa (Gankino) (11/16 (2+2+3+2+2)), Buchimish (15/16 (2+2+2+2+3+2+2)), Eleno Mome (13/16 (2+2+2+3+2+2)), Lesnoto (7/8 (3+2+2)) |
| Balkan | Roma & Serbian | Cocek (4/4), Cocek 9/8 (9/8 (2+2+2+3)), Kolo (2/4) |
| Balkan | Romanian & Albanian | Sarba (2/4), Hora (6/8), Valle (7/8 (3+2+2)) |
| Greek | Mainland & Islands | Kalamatianos (7/8 (3+2+2)), Syrtos (4/4), Tsamiko (3/4), Karsilamas (9/8 (2+2+2+3)), Ballos (2/4) |
| Greek | Rebetiko | Zeibekiko (9/4 (2+2+2+3)), Hasapiko (4/4), Hasaposerviko (2/4), Tsifteteli (4/4) |
| Greek | Crete & Pontus | Pentozali (2/4), Tik (5/8 (2+3)) |
| Caucasus | Azerbaijan | Yalli (6/8), Uzundara (6/8) |
| Caucasus | Armenia & Georgia | Kochari (2/4), Shalakho (6/8), Tamzara (9/8 (2+2+2+3)) |
| Caucasus | North Caucasus | Lezginka (6/8) |
| Central Asia | Afghanistan | Attan (6/8), Logari (2/4), Mogholi (6/8), Qataghani (7/8 (3+2+2)) |
| Central Asia | Uzbek & Tajik | Lazgi (6/8), Doira Usul (4/4) |
| Central Asia | Uyghur | Sanam (2/4) |
| Indian | Hindustani tala | Teentaal (16 beats (4+4+4+4)), Keherwa (8 beats (4+4)), Dadra (6 beats (3+3)), Rupak (7 beats (3+2+2)), Jhaptaal (10 beats (2+3+2+3)), Ektaal (12 beats (2+2+2+2+2+2)), Deepchandi (14 beats (3+4+3+4)) |
| Indian | Folk & Bhangra | Bhangra (Chaal) (4/4 (shuffle)), Dhamal (4/4), Garba (6/8), Dandiya Raas (6/8), Lavani (8 beats) |
| Indian | Devotional | Bhajani (8 beats (4+4)), Qawwali (8 beats (4+4)) |
| Indian | Carnatic | Adi Tala (8 beats (4+2+2)), Misra Chapu (7 beats (3+2+2)), Khanda Chapu (5 beats (2+3)) |
| Modern | Fusion | Arabic Pop (4/4), Oriental Trap (4/4 (half time)), Mahraganat (4/4), Turkish Pop (4/4), Bhangra Pop (4/4) |

### Section, cycles, complexity

| Control | Description |
|---|---|
| **Groove** | The rhythm; at complexity 0 exactly as written, above it with the tradition's ornaments (every second cycle varied). |
| **Variation** | Busier: more ornaments, slaps and short rolls. |
| **Fill** | The last cycle ends in a fill, the way the tradition does it. |
| **Break** | The bare cycle on the drum, the others stop after one stroke; a pickup leads back. |
| **Intro** | Percussion first, the drums come in for the last cycle. |
| **Ending** | Everyone stops together on one stroke. |
| **CYCLES 1 / 2 / 4** | How many times the cycle is written out. A long cycle allows fewer (at most 64 steps). |
| **COMPLEXITY** | 0 = the bare cycle, exactly as written. Higher fills it with ornaments: ghost strokes, the ka before a dum, slaps, rolls, longer fills. In Persian styles no beat stays empty from 50 % (a tom after each dum, bak on the others), and the steps in between fill with bak, the other hand and pelengs. |
| **PLAYERS** | **Full**, **Drums** (drum + bass drum) or **Percussion** (frame drum, metal, hands). Each part also has its own on / off button. |

Changing the style, section, cycles or complexity writes the pattern again (your hand edits are replaced), so edit strokes last. **Generate** writes it again with a new variation.

### Ensemble

One lane per part, one cell per step over all cycles. **Click a lane** to pick it; the stroke keys below then show what its instrument calls each sound (e.g. on the tombak: *Tom, Bak, Bak (left), Eshare, Peleng*; on the tabla: *Ge, Na, Ke, Te, Tin*). **Click or drag** to paint the picked stroke, **Shift** (or **Ghost**) for a ghost note, **Alt / Option** or **right-drag** for a rest. When the transport is stopped you hear each stroke you paint.

Left of each lane: the part's **on / off** button, its **instrument** (any instrument of that kind; the strokes stay, a sound the instrument doesn't have falls back to the closest one) and its **level**.

| Stroke | Sound |
|---|---|
| **D** | Dum: the low stroke in the centre of the head (tom, ge, dagga, the mallet) |
| **T** | Tek: the high stroke on the edge (bak, na, the stick) |
| **K** | Ka: the same with the other hand |
| **S** | Slap |
| **P** | Pop / open tone: peleng, tin, a snap |
| **J** | Shake: rings and jingles |
| **B** | Dum + tek together (dha) |
| **H** | Dum + pop together (dhin) |
| **R** | Roll (riz). Each **-** after it makes it one step longer. If the kit has a recorded roll (the tombak's *riz* sample), that plays instead. |
| **F** | Flam: a grace note, then tek, or the kit's recorded flam (the tombak's *rip*) |
| **X**, **Y**, **Z** | Extra sounds an instrument names, e.g. the tombak's *taragh*, *rat* and *khert*. Silent until the kit gives them a note. |
| **.** | Rest |

A small letter is a **ghost note**: soft, and the **Ornaments** knob decides how many of them play.

### Feel

| Knob | Description |
|---|---|
| **VELOCITY** | Velocity of a normal dum; the other sounds and ghost notes are softer. |
| **ACCENT** | How much the first step of each beat group (and more, of the cycle) stands out. |
| **ORNAMENTS** | How many ghost notes play: 0 = only the main strokes, 100 % = all. The same ones on every pass. |
| **SWING** | Swing of this pattern. The Gulf styles bring their own. |
| **HUMAN** | Small changes of timing and velocity, the same on every pass. |
| **ROLL** | Roll speed, strokes per beat (8 = 32nd notes). |

### Tools, sounds and Edit… menu

| Item | Description |
|---|---|
| **Generate** | Writes the pattern again with a new variation of its style, section and complexity. |
| **Vary** | Changes a few ornaments of the drum and frame drum; the cycle itself stays. |
| **Sounds…** | The **kit**: which note plays each sound, to match your sampler (see below). **Split channels** puts each part on its own channel: drum = the device channel, bass drum +1, frame drum +2, metal +3, hands +4. |
| Copy / Cut / Paste Pattern | The whole pattern, also between Karvan devices. |
| Clear, Shift Left / Right, Vary | Edit the strokes. |
| Write Again | Undoes your stroke edits: the pattern as the generator wrote it. |
| Instruments of the Style | Back to the style's instruments; the strokes stay. |

**Save .mid** and **Drag MIDI** export one pass of the pattern.

### Kits: matching your sampler

Karvan Drum sends MIDI notes; your sampler decides what they sound like. The **kit** says which note each sound sends, for every instrument: *Tom*, *Bak*, *Peleng*, *Riz* … of the tombak, *Dum*, *Tek*, *Ka* of the darbuka, and so on. Open it with **Sounds…**:

- Each sound of the pattern's instruments has a box with its note (middle C = C3). Type **several notes** (`D3 D#3`) and they are played in turn, like *tom1* and *tom2*; leave it **empty** for none. Click the sound's name to hear it.
- **Import MPC program…** reads an MPC program (`.xpm` of MPC 2, or a `.xty` / `.xtd` track of MPC 3) and puts its samples on the sounds of the instrument you pick, **by their names**: *tom* → Tom, *tik* / *bak* → Bak, *peleng* → Peleng, *riz* → the recorded roll, *rip* → the recorded flam, *taragh*, *rat*, *khert* → the tombak's extra sounds. Several samples of one sound become alternates. Samples whose names say nothing (*ZARB 7*, *Daff A3*) are listed with their keys: listen to them and type their note into the right sound.
- **Save kit…** / **Load kit…** keep a kit as a `.karvankit` file for other projects. A kit is complete: instruments it has no notes for stay silent, so they never hit the wrong pad of your sampler. A sound left empty plays the closest one the kit has (eshare, peleng, slap → bak → tom), so a small kit still plays every stroke. **General MIDI** goes back to the defaults, which play something sensible on any GM drum kit.

**One channel or several?** With **Split channels off**, every part plays on one channel: build one drum program that holds all the sounds you use (tombak, daf, senj, claps …) and give the kit its notes. With it **on**, each part (drum, bass drum, frame drum, metal, hands) has its own channel and track, and each program only needs its own instrument's sounds.

### On the timeline

Arrange the sections: Intro → Groove → Variation → Fill → Ending, each in its own pattern slot. Value lanes on the Karvan track: MIDI volume, velocity, accent, ornaments, swing, humanize, roll and mute.

## Karvan Melody

**The melodic half of the Karvan family.** It plays the same styles (rhythms) as Karvan Drum, in a **mode** of the tradition: a Persian dastgah or avaz, an Arabic maqam, a Turkish makam, a Greek dromos, an Azerbaijani mugham, a Central Asian maqom or an Indian raga. Quarter tones (koron, half-flats, Turkish commas) are included. Four parts play like a small ensemble, and the generator writes them by the rules of each tradition.

![Karvan Melody](images/karvan-melody.png)

### How it works

1. **Rhythm**: pick a region and a style, exactly as in Karvan Drum. A style of another tradition (region and group) also brings that tradition's **mode** and **instruments**; inside the same group your choices stay.
2. **Mode** (the MODE box): 85 modes grouped by tradition, with the **key** (the tonic: G for Shur on the tar, D for Bayati) and the **octave**. The notes of the mode in that key are shown on the ENSEMBLE title line; quarter tones show their cents (e.g. `A3-50` = A koron).
3. **Four parts**, 34 instruments:
   - **Lead**: the melody (tar, setar, santur, kamancheh, ney, oud, qanun, violin, clarinet, kaval, baglama, bouzouki, sorna, duduk, balaban, tanbur, dotar, rubab, gheychak, sitar, bansuri, sarangi, shehnai, accordion, keyboard, harmonium).
   - **Second voice**: plays the lead's melody its own way, with other ornaments and fewer notes (*heterophony*, the way Middle Eastern ensembles play). In dance traditions it answers the lead instead.
   - **Accompaniment**: an ostinato on the strokes of the cycle (root on the dums, fifth on the teks, the santur's riz on long notes), chords on the off-beats (Balkan, Greek, pop), or a sustained echo of the melody (the Indian harmonium).
   - **Bass / drone**: a bass line on the dums, or a drone (tanpura, shruti box, dam duduk: Pa and Sa held).
4. **The rules of the melody**: phrases **ask** (end on the *shahed*, *ghammaz* or *vadi*) and **answer** (end on the *ist*, *qarar* or Sa). The line moves mostly by step and leans on the shahed on the beat; ragas leave out degrees going up or down (aroha / avaroha); Balkan, Greek and Gulf tunes repeat a motif a degree higher or lower. Ornaments come from the tradition: Persian *tahrir* (grace notes), trills and the *riz*; Arabic and Turkish mordents and slides; Indian *meend* and *kan*.
5. **Learned modes.** For the 12 Persian modes the lead is drawn from what was measured in the radif (Mirza Abdollah, Karimi): which note follows which, how a phrase rises and falls, its cadence, where the next phrase rests, how long each note is given the one before, and how long the silence after a phrase is. 10 Turkish makams (Hicaz, Hicazkar, Huseyni, Karcigar, Kurdi, Muhayyer, Nihavend, Rast, Saba, Ussak), 3 Andalusian tab' (Hijaz, Rasd, Raml al-Maya) and 9 Hindustani ragas (Yaman, Bhairav, Khamaj, Todi, Marwa, Bhupali, Malkauns, Desh, Mohanam) learn the same way from their own music. The other modes (Arabic, Greek, Balkan, Caucasus, Carnatic ...) play by the rules of their tradition. Only these counts are inside the plugin, no melody of the recordings (sources: **⚙ Settings → About and credits**). 6/8 styles take their bar rhythms from Persian 6/8 songs. The last phrase ends where that music ends the mode. Each Persian style also starts in the mode it is usually played in (Baba Karam in Homayun, Gilaki in Dashti, Persian pop in Shur ...), and Reng and Zarbi 2/4 have their own bar rhythms, learned from the radif. The modes were checked against the same data: Segah has A-koron (500), Bayat-e Esfahan the raised seventh (1100), Abu-Ata leans on the third, Dashti and Afshari rest on the fifth and the fourth, Turkish Saba's fourth is 430. Some modes have a **moving degree** that sounds higher going up than coming down: Hijaz's sixth (850 / 800), Hicaz's sixth, the seventh of Hicazkar, Nihavend and Rasd, and Ni in Khamaj and Desh. The next note decides, so you write it as one degree.
6. **Dance and song styles play like songs.** Baba Karam, Bandari, Persian Pop, Shesh-o-Hasht and the Kurdish, Lori, Khorasani, northern and Sufi dance styles don't play radif phrases. Their lead plays one short motif per bar, on a rhythm measured in dance songs. The motif comes back bar after bar, the same or a little changed, in 4-bar forms (AABA, ABAB ...), and its moves come from songs in that scale. Now and then a lower neighbour is played a semitone under the note (the G# under A of Baba Karam). A loop ends where the songs end a 4-bar block; the Ending section brings it home. Here **Complexity** only changes the ornaments. Classical styles (Chaharmezrab, Reng, Pish-daramad, Zarbi) keep the radif phrases.

| Tradition | Modes |
|---|---|
| Persian | Shur, Abu-Ata, Bayat-e Tork, Afshari, Dashti, Homayun, Bayat-e Esfahan, Segah, Chahargah, Mahur, Rast-Panjgah, Nava |
| Arabic | Rast, Bayati, Sikah, Hijaz, Saba, Nahawand, Ajam, Kurd, Huzam, Nikriz, Hijazkar, Suznak |
| Maghreb | Hijaz (Maghreb), Gnawa pentatonic, Raml al-Maya, Rasd, Sika (Maghreb) |
| Turkish | Rast (makam), Ussak, Huseyni, Muhayyer, Hicaz, Hicazkar, Nihavend, Kurdi, Saba (makam), Karcigar |
| Balkan | Major, Minor, Harmonic minor, Hijaz (Balkan), Romanian minor, Double harmonic, Mixolydian |
| Greek | Hitzaz, Hitzazkiar, Ousak, Kiourdi, Sabah, Rast (dromos), Nikriz (dromos) |
| Caucasus | Rast (mugham), Shur (mugham), Segah (mugham), Chahargah (mugham), Armenian minor |
| Central Asia | Buzruk, Rost, Navo, Dugoh, Segoh, Iroq |
| Indian | Yaman, Bhairav, Bhairavi, Kafi, Khamaj, Asavari, Todi, Marwa, Bhupali, Malkauns, Durga, Desh, Kalyani, Mohanam, Shankarabharanam, Mayamalavagowla |
| Modern | Phrygian dominant, Harmonic minor (pop), Minor (pop), Major (pop), Double harmonic (pop) |

### Section, cycles, complexity

The same as Karvan Drum, for a melody: **Groove** (phrases that ask and answer), **Variation** (busier, higher), **Fill** (the last cycle ends in a run that lands home), **Break** (one long note, then a run back in), **Intro** (accompaniment and drone first; the lead comes in with long, sliding notes, like a *taqsim* or an *alap*), **Ending** (a cadence to the stop note, everyone together, then silence). **Cycles** 1, 2 or 4, and **Complexity** (more notes, ornaments and sequences; in the modes with learned phrases, below 0.3 they move in quarters, above in eighths). Use the same style and section as the Karvan Drum next to it, and both follow one cycle.

### Ensemble lanes

One lane per part: time across, **scale degrees** up (the tonic rows are lit, a faint line marks the shahed). Notes are bars; a small letter on a bar is its ornament. Pick a tool under the lanes and paint:

| Tool | What it does |
|---|---|
| **Note** | Click a degree. Drag right to hold it longer, up or down (on its own step) for another degree. **Shift** or **Soft**: a soft note. |
| **Chord** | The degree with the mode's 3rd and 5th above (for the accompaniment). |
| **Hold** / **Rest** | The note before goes on / silence. **Alt** or **right-drag** paints rests with any tool. |
| **Plain** | Takes the ornament off a note. |
| **Grace**, **Trill**, **Mordent**, **Slide**, **Tremolo**, **Chrom** | Puts that ornament on the note under the mouse. A slide is a pitch bend from the degree below. Chrom plays the note a semitone under the degree above (a chromatic lower neighbour). |

Notes are degrees of the mode, so they always stay in it; change the mode and the same melody sounds in the new one. When the transport is stopped you hear each note you paint.

### Feel, tools and output

| Control | Description |
|---|---|
| **VELOCITY**, **HUMAN** | As in the other devices. Soft notes play at 62 %. |
| **ORNAMENTS** | How many of the written ornaments play: 0 = plain notes. The same ones on every pass. |
| **SWING** | Swing of this pattern. |
| **GATE** | Note length: 100 % = legato. |
| **SPEED** | Notes per beat of trills and tremolos. |
| **Generate**, **Vary** | Write the melody again with a new variation / change a few notes and ornaments (the phrase ends stay). |
| **Output…** | **Quarter tones (pitch bend)** on or off (off: the nearest semitone, for synths without pitch bend), the synth's **bend range** (it must match; most use 2), **Split channels** (on by default: lead on the device channel, second voice +1, accompaniment +2, bass +3; pitch bends need their own channel) and the **octave** of each part. |
| Edit… menu | Copy / Cut / Paste, Clear, Shift, **Up / Down a Degree**, Vary, Write Again (undo your edits), Mode and Instruments of the Style. |

**Save .mid** and **Drag MIDI** export one pass with the pitch bends. On the timeline: volume, velocity, ornaments, swing, humanize, gate, key, octave and mute.

**Tip for MPC Beats**: put each part on its own track (channels 1–4) with a keygroup program whose pitch bend range matches **Output… → bend range**.

---

## Timeline (song mode)

![Timeline](images/timeline.png)

The timeline arranges your patterns into a song. Tick **Timeline** in the toolbar. A panel opens at the bottom of the window with one **track** per device. While the transport plays, each track picks the pattern its device plays, so you no longer switch patterns by hand.

The panel's toolbar has four boxes: **LOOP** (LOOP, REPEAT, HOST), **SONG** (END), **VIEW** (FOLLOW, zoom, FIT) and **MIDI EXPORT**. The text on the right shows the song length and, while playing, the loop pass and position.

### Tracks and clips

- A track is a row of **clips** played one after another, with no gaps. A clip is a pattern number (**A1**–**D8**) and how many times it **repeats** (`A2 ×4`). Thin marks inside a clip show each repeat.
- **A clip is as long as its pattern.** A 16-step 1/16 drum pattern is one bar, and a 4-bar melody is four bars. When you change a pattern's length later, every clip that uses it resizes and everything after it moves.
- A **Rest** clip is one bar of silence per repeat. Use it to start a part later.
- When you turn the timeline on, every empty track gets one clip with the device's current pattern, so nothing changes until you edit. An empty track (after **Clear track**) plays the device's selected pattern as usual.
- The **song** is as long as the longest track (thin line in the ruler). A shorter track keeps playing its last clip until the song ends.
- The playing clip has a white outline, and the device panel follows it. While the timeline plays, the timeline decides the pattern; the pattern buttons on a device select a pattern for editing when the transport is stopped.

The song position comes from the transport: MIDI clock (with Song Position Pointer), the host, or **PLAY ALL**. Play starts at bar 1, or where you put the playhead. A device started with **RUN** while the transport is stopped ignores its track: it plays its selected pattern with its own settings, so you can build a new pattern without playing the song.

### Loop and end

The top strip of the ruler holds the **loop** (a teal band with a handle at each end) and the **end** (a red **END** flag).

The song plays from bar 1. With **LOOP** on, when it reaches the loop end it jumps back to the loop start, not to bar 1. **REPEAT** sets how many times the loop section plays: **∞** (forever, the default) or a number. With **×3** the section plays three times, then the song goes on past the loop end.

With **END** on, the song ends at the END flag:

- With **PLAY ALL** (not following MIDI clock or the host), the transport stops there.
- Following MIDI clock or the host, the host decides when to stop, so every device stays silent from the flag until it does.

With END off, every track keeps playing its last clip after the song.

When the transport stops, everything goes back to normal: the devices use their own settings again, and if a Volume lane changed the MIDI volume, CC 7 goes back to 100 (the MIDI default).

**HOST** (next to REPEAT) fits the loop into the host. When the host plays a loop (cycle) range, the loop section plays as many times as fit before the host loops back: the button then shows the number of passes (**HOST ×6**) and the host's loop end appears as an orange dashed line. REPEAT stays the maximum. Hosts don't report how long the song is, only their loop range, and MIDI clock (MPC) reports neither, so without a host loop range the button is faint and the song plays as set. Turn HOST off to ignore the host.

| Where | Gesture | Action |
|---|---|---|
| Loop start / end handle | Drag | Move it. Snaps to bars; hold **Shift** for beats |
| Loop band | Drag | Move the whole loop |
| END flag | Drag | Move the end |
| Loop start handle | Double-click | Back to bar 1 |
| Loop end handle / END flag | Double-click | Back to the end of the song (it then follows the song length) |
| Ruler (bar numbers) | Click / drag | Move the playhead (see *Moving the playhead*) |
| Ruler | Double-click | Playhead back to bar 1 |
| Ruler | Right-click | Play from here, Play from the start, Loop on / off, Play the loop (∞, 2–16 times), Loop start / end here, Loop the whole song, End marker on / off, End here |
| REPEAT | Click − / +, or double-click and type | Number of passes (0 = ∞) |
| HOST | Click | Fit the loop passes into the host's loop range (on by default) |

By default the loop covers the whole song and plays forever. The panel shows the current pass (`loop 2 / 3`) and `ended` after the end.

### Moving the playhead

Click or drag in the ruler (the bar numbers) to move the playhead. It snaps to bars; hold **Shift** for beats.

- **Stopped:** play starts there the next time, whatever starts the transport (PLAY ALL, MIDI clock or the host). A hollow triangle marks the spot, and the panel shows `from bar 9.1`. It stays there for the next plays too, until you move it again.
- **Playing:** the song jumps there when you let go. The position within the bar is kept, so the devices stay in time with MPC or the host.
- **Double-click** the ruler, or right-click › **Play from the start**, to go back to bar 1.

With a loop that plays forever, the part after the loop end can't be reached: a jump there lands in the loop.

### MIDI export

Your DAW's audio export (MPC's **Audio Mixdown**, for example) renders only what is in its own sequence. Notes that SuperPattern plays live through a MIDI port are not part of it. To put the song into the DAW, export it as MIDI.

![MIDI export](images/timeline-export.png)

1. Click **EXPORT** in the **MIDI EXPORT** box. A checkbox appears on every track. Untick the tracks you don't want (they are dimmed).
2. Choose **ONE FILE** (one MIDI file with a track per device) or **PER TRACK** (one file per device, named after it, e.g. `Drums.mid`).
3. Either **drag** **DRAG** onto a DAW track or the desktop, or click **SAVE…** to pick a file (ONE FILE) or a folder (PER TRACK; files with the same names are replaced, so exporting again updates them).

The export plays the song from bar 1 to the END flag, or to the song end when END is off, the way you hear it: loop passes (a loop set to ∞ is exported once), repeats, value lanes (CC 7 volume, gate, velocity …), ties and glides. Each device's notes are on its MIDI channel, at the current tempo. The info on the right shows how many tracks and bars will be exported.

In MPC, dragging a file onto a track may not do anything. Use **SAVE…** and load the `.mid` with MPC's file browser instead.

### Editing clips

| Where | Gesture | Action |
|---|---|---|
| Dashed **+ A2** slot after a track | Click | Add the device's current pattern at the end |
| Empty area of a track | Double-click | Same as above |
| Clip | Click | Select it (and show its pattern in the device when stopped) |
| Clip | Drag left / right | Move it to another place in the track |
| Right edge of a clip | Drag | Change the number of repeats |
| Clip | Double-click | Choose its pattern (or Rest) |
| Clip | Right-click | Change pattern, Repeats, Duplicate, Insert the current pattern before / after, Clear values, Delete |
| Selected clip | Delete / Backspace | Delete it |
| Selected clip | Cmd/Ctrl + D | Duplicate it |
| Selected clip | ← / → | Select the previous / next clip |
| Track name | Right-click | Add the current pattern, Clear track, Value lanes |

### Value lanes

Click **+** next to a track name to open a **value lane** under it. A lane gives every clip its own value for one setting. While the clip plays, that value replaces the device's own setting. A clip showing **—** leaves the device's setting as it is.

| Device | Lanes |
|---|---|
| Every device | **Volume (CC 7)**: sends MIDI volume on the device's channel when the clip starts (only when it changes) |
| Drum Pattern Sequencer | Gate, Velocity (scales Soft / Medium / Hard, 0–200 %), Shuffle, Flam time, Mute |
| Melody Pattern Sequencer | Gate, Velocity, Accent, Swing, Glide, Key, Octave, Mute |

- **Drag up / down** in a clip to set its value. Mute switches on / off with a click.
- **Double-click** a value, or right-click → **Use the device's own value here**, to clear it.
- Right-click a lane for **Same value in every clip**, **Clear the whole lane** and **Hide lane**. **✕** also hides the lane. Its values are kept and still apply while it is hidden.

### Navigating

- **Mouse wheel** scrolls up and down, **Shift + wheel** (or a sideways swipe) scrolls left and right, and **Cmd/Ctrl + wheel** zooms. You can also use **−**, **+** and **FIT** (the whole song).
- **FOLLOW** keeps the playhead in view while playing.
- **Drag the grip** on the top edge of the panel to make it taller or shorter.

The timeline, its tracks, the loop, REPEAT, the end, the panel height and the zoom are saved with the project and with the host session.

---

## Projects and saving

There are two ways your work is kept:

1. **Inside the host project (plugin).** When SuperPattern runs as a plugin, the host saves the complete rack (devices, patterns, routing) with its own song. Reopening the song restores it, and no files are needed.
2. **`.superpattern` project files.** These work in the standalone app and in plugins:
   - **PROJECT ▾ → Save / Save as…** writes the rack, patterns, timeline, BPM, SYNC state and preview settings. MIDI port choices are not saved in project files, because they belong to each computer.
   - **Open…** or a **recent project** replaces the rack with the file's contents.
   - **New project** empties the rack, after asking.
   - The project name in the toolbar shows **•** when something changed since it was opened or saved. **New** and **Open** ask before they drop those changes.
   - The **recent list** keeps the last **20** projects, newest first, and is shared by all SuperPattern windows. A missing file is removed from the list when you click it.

**↶ Undo** and **Redo ↷** (under the logo) step back and forth through your edits: every click that changes the project, every AI change, up to 100 steps. In the standalone app, Cmd+Z and Cmd+Shift+Z (Ctrl on Windows and Linux) do the same; in a DAW, use the buttons (the host keeps its own shortcuts). Opening or starting a project starts a new history. Selecting a pattern, collapsing a device and zooming are not steps.

The standalone app also remembers its last state when you quit and restores it on the next launch. The window size is remembered too, in the standalone app and in plugin hosts.

> **Tip (standalone + MPC):** name the `.superpattern` file after your MPC song and keep it in the song's folder. Then the recent list shows which one belongs where.

---

## Settings

**⚙ Settings** in the toolbar:

| Option | Default |
|---|---|
| Play note when a Select button is clicked | On |
| Play note when the Note value changes | On |
| AI assistants (MCP)… | On (this computer only; see below) |

Previews last about 300 ms, go to the device's channel, and work even while stopped. Both preview options are saved with the project.

### AI assistants

**AI assistants (MCP)…** opens this panel:

![AI assistants settings](images/ai-settings.png)

| | |
|---|---|
| **Let AI assistants play and edit this** | On: AI apps on this computer can use SuperPattern (port 7437, or the next free one). |
| The command | What to add to Claude Desktop, Claude Code, Codex (ChatGPT) or Cursor as an MCP server. **Copy** puts it on the clipboard. |
| The URL | For apps that take a URL instead (`http://127.0.0.1:7437/mcp`). |

**Claude Desktop, the easy way:** double-click `SuperPattern.mcpb` (download it beside the app) and press **Install**. It finds SuperPattern in Applications; if it is somewhere else, pick the program in the extension's settings. Nothing leaves this computer.

These are app settings, shared by every SuperPattern on this computer. The setup of each AI app is in [AI control](AI_CONTROL.md#connecting-an-ai-app).

In the **standalone app**, the menu also has **Audio / MIDI device settings…** (the audio device drives SuperPattern's timing).

**About and credits…** shows the version and the sources Karvan Melody's learned melodies were measured from (also in [CREDITS.md](../CREDITS.md)).

## The window

- **Standalone app:** a normal window of your operating system. Resize it from any edge or corner, and use the title bar buttons to maximise it (on macOS the green button goes full screen, and Option-click on it zooms).
- **Plugin:** drag the grip in the bottom-right corner. Hosts that resize plugin windows from their edges (for example Logic) also work.
- The smallest size is 1240 × 420. The rack scrolls when it does not fit.

---

## Mouse & keyboard reference

| Where | Gesture | Action |
|---|---|---|
| Step | Click / drag | Add or remove hits with the selected dynamic |
| Step | Shift-click | Hard hit |
| Step | Option/Alt-click | Soft hit |
| Step | Cmd/Ctrl-drag | Draw a long note (tie) |
| Dot above step | Click / drag | Flam on/off |
| Mono note lane | Click / drag | Set notes (a silent step gets velocity 100) |
| Mono note lane | Alt / right-drag | Silence steps |
| Mono note / velocity lane | Shift-drag | Draw and tie |
| Mono tie row | Click / drag | Tie steps on or off |
| Mono velocity / curve lane | Drag; Alt / right-drag | Draw values; silence / empty |
| Chord label | Drag up / down; click | Another chord; menu with chord and chord type |
| Chord rhythm row | Click / drag; Shift; Alt / right-drag | Paint the picked stroke; soft; rest |
| Device name | Double-click | Rename |
| Device header | Double-click | Collapse / expand |
| BPM / Note fields | Double-click | Type a value |
| Timeline | See [Editing clips](#editing-clips) | Add, move, repeat and change clips |

---

## FAQ

**Nothing plays.**
Check that **MIDI OUT** is set, that the receiving track listens to that port and to the device's **CH**, and that the device isn't **BYPASS**ed or muted with **Pattern on / off**. Press **RUN** on the device to test it without the host.

**It only plays when I press RUN, not with my host's Play.**
Your host probably doesn't send transport to plugins (MPC Beats doesn't). Use MIDI clock: set the host to send **MIDI Clock** to a port and choose that port in **MIDI IN**. See [MPC_BEATS.md](MPC_BEATS.md).

**Notes play twice.**
**To host** is on and you also use a MIDI port that leads to the same track. Turn one of them off.

**The note I typed jumped to another note.**
Names use **middle C = C3**. `C4` is 72, not 60. You can always type the number instead.

**Can two lanes go to two different instruments?**
A device has one MIDI channel. Use two devices on two channels, one per instrument.
