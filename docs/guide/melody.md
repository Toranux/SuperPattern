# Melody Pattern Sequencer

A melodic device for bass lines, leads and arpeggios. You don't enter notes one by one. You shape the part with a few controls and the device works out the notes, always in key and on the chords.

![Drums, a Melody bass and a collapsed Melody lead, playing](../images/melody-rack.png)

## How a note is made

Every step of the loop goes through the same questions:

1. **Is there a rhythm note on this step?** (Rhythm ring) If yes, a new note starts.
2. **If not, is there a tie?** (Ties ring) If yes, no new note starts. The note that is sounding is held and its pitch **slides** to the new pitch with MIDI pitch bend.
3. **Which pitch?** The melody line on the pitch pad gives a height. It is snapped to the **tonality** (key + mode), and by default to a note of **this bar's chord** (harmony).
4. **Arpeggio on?** Then each note or tie moves to the next note of a 2–5 note chord built from that pitch.

Rhythm, ties, harmony and melody are generated for you. Everything can be changed by dragging, and every pattern keeps its own.

The range is always **three octaves** and the scale always has **7 notes per octave** (or all 12 in *Atonal*), so there are no range or scale-step settings.

![Melody Pattern Sequencer](../images/melody.png)

## Pattern area

![Melody controls](../images/melody-controls.png)

The PATTERN box is the same on every device: **Bank A–D** and **1–8** pick one of 32 patterns, **Pattern on / off** mutes playback, and while playing the change waits for the next bar. Each pattern keeps its own loop: bars, rhythm, ties, arpeggio, harmony and melody.

## Rhythm and Ties rings

![Rhythm and Ties rings](../images/melody-rings.png)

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

## Loop

| Control | Description |
|---|---|
| **BARS** | Loop length: 1, 2, 4 or 8 bars. One chord per bar. |
| **RING** | Size of the rhythm ring: 16 steps, or 32 for a longer, double-size rhythm. |
| **STEP** | Length of one step: 1/8, 1/16 or 1/32. |

## Tonality

| Control | Description |
|---|---|
| **KEY** | Root note, C to B. |
| **RANGE** | Where the three-octave range starts, for example `C2-C5` for a bass or `C4-C7` for a lead. |
| Top row | The seven diatonic modes: Major, Dorian, Phrygian, Lydian, Mixolydian, Minor, Locrian. |
| Bottom row | Colour modes: Harmonic minor, Melodic minor, Phrygian dominant, Lydian dominant, Mixolydian b6, plus **Atonal** (all 12 notes, no chords). |

The tonality belongs to the device, so all its patterns use it. Chord names update when you change it.

## Arpeggio and notes

| Control | Description |
|---|---|
| **ARPEGGIO** | **Off** plays the melody line. **2–5**: every note or tie moves to the next note of a 2–5 note chord built upward from the melody note, so ties make a sliding arpeggio. |
| Arp order | Up, Down, Up-Down or Random. |
| **NOTES FROM** | *Chord tones*: every note is in the bar's chord. *Chord on beats*: chord notes on the beat, any scale note in between. *Whole scale*: any scale note. |

## Harmony

The **HARMONY** row shows the chord of each bar (name and roman numeral, e.g. `Am  i`). The playing bar has a white frame.

| Action | Result |
|---|---|
| **Click** a chord | Choose a chord from the list |
| Drag a chord **up / down** | Steps through the chords of the key |
| Drag a chord **onto another bar** | Swaps the two chords |
| **New harmony** | A new progression made from common patterns |

You hear the chord when you change it, as long as preview is on and the device is not playing.

## Pitch pad (melody)

![Harmony and pitch pad](../images/melody-pad.png)

The large area below the harmony is the melody: **time from left to right, pitch from bottom to top**, across the whole loop. The lit rows are the notes of each bar's chord, and the darker lines are the roots.

- **Drag** to draw the melody line (the thin line). The blocks show the notes that actually play after rhythm, ties, harmony and arpeggio are applied. Violet blocks are played notes, and pink lines and blocks show the same note bent to a new pitch at a tie.
- **Alt / Option-drag** or **right-drag** erases. Erased parts are silent, so you can leave space between phrases.
- **New melody** writes a new line: a short motif repeated over the loop with a small answer.

## Feel

| Control | Description |
|---|---|
| **GATE** | Note length as a part of the time until the next note, 5–95 %. A note is always held through its ties. |
| **GLIDE** | Slide time of a tie, 0–200 % of a step. |
| **BEND RANGE** | Pitch-bend range in semitones (±1–48). Must match the synth. |
| **VELOCITY** | Velocity of all notes. |
| **ACCENT** | Extra velocity on the beat. |
| **SWING** | Delays every second step, 0–100 %. |

## Edit… menu and export

| Item | Description |
|---|---|
| Copy / Paste Pattern | The whole pattern, also between devices |
| Shift Left / Right | Moves the melody and the rhythm by one step |
| Random Rhythm | New note count and turn, new ties |
| New / Copy / Paste Harmony | Copy a progression to another pattern or another Melody device, so a bass and a lead play the same chords |
| New Melody / Clear Melody | New line, or silence everywhere (then draw your own) |

**Save .mid** and **Drag MIDI** export the current pattern, with ties, arpeggio and swing, as one full loop.
