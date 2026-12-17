# Mono Pattern Sequencer

A monophonic step sequencer: one note at a time, for bass lines, acid lines, leads and modulation. Every step has four values, each in its own lane, and all lanes are shown together with their steps lined up:

1. **Note**: the pitch of the step.
2. **Tie**: hold the note into the next step.
3. **Velocity**: how hard the step plays. **0 means silent**: the step keeps its note but plays nothing.
4. **Curve**: a value 0–127 sent as a controller, pitch bend or aftertouch, independent of the notes.

![Mono Pattern Sequencer](../images/mono.png)

## Pattern, steps and playback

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

## Note lane

- One octave is shown at a time. **C1 … C5** on the right pick it (middle C = C3). A note in another octave is shown as an **arrow** at the top or bottom edge with its name.
- **Click or drag** to set the notes. A silent step gets velocity 100 when you draw a note on it.
- **Alt / Option-drag** or **right-drag** silences steps (velocity 0). The note is kept and shown as an outline.
- **Shift-drag** adds ties as you draw.
- Click a key of the small keyboard on the left to hear the note.
- With a **scale** (see below), the rows outside the scale are darker and drawn notes snap to the scale.

## Ties

The **TIE** row also shows the step numbers. Click a step to tie it to the next one, drag to tie or untie several.

- **Tie into the same pitch**: one long note, no new note-on.
- **Tie into another pitch**: **legato**. The next note starts a moment before the tied note ends. On a mono synth with legato or portamento this slides into the new note (an acid slide).
- **Tie into a silent step**: the note is held one step longer.
- A tie on a silent step does nothing (shown faded).

## Velocity lane

Drag the bars up and down. Drag a bar to the floor (or Alt / right-drag) to silence a step. Shift-drag also ties.

## Curve lane

One value per step, drawn like the velocity. Alt / right-drag empties a step. **CURVE OUT** sets where it goes:

| Control | Description |
|---|---|
| Destination | **Off**, **CC** (pick the number, e.g. 74 = cutoff on many synths, 1 = mod wheel), **Pitch bend** or **Aftertouch** (channel pressure). |
| **Uni / Bi** | **Unipolar**: the curve goes up from 0, empty steps send 0. **Bipolar**: 0 is in the middle, the curve goes up and down from it, empty steps send the middle (no bend, centre pan). |
| **Smooth** | Glide from each step to the next instead of jumping. |

A value is only sent when it changes. The curve plays on every step, also on silent ones, and isn't changed by Transpose.

## Scale

| Control | Description |
|---|---|
| **KEY** and scale | **Chromatic** (all notes, the default) or one of 12 scales. With a scale, drawn notes snap to it, the rows outside it are darker, and Random and Alter only use its notes. |
| **TRANSP** | Transposes the output by ±24 semitones. The pattern stays as drawn. Can be changed per clip on the timeline. |

## Tools and Edit… menu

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

## On the timeline

Value lanes on the Mono track: MIDI volume, gate, velocity (as a percentage), shuffle, transpose and mute.
