# Drum Pattern Sequencer

The first device type. It has 10 lanes (notes), up to 64 steps, and 32 patterns.

## Pattern area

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

## Select row and notes

- The **Select** buttons (1–10) pick the lane you edit. Each button shows that lane's note, e.g. `1 C1`.
- **Clicking a Select button plays its note** (preview), so you can hear which sound it is.
- **NOTE** sets the selected lane's note. Use **+ / −**, or type:
  - a name: `A4`, `C#3`, `Db2`, `F-1` (middle C is **C3** = 60),
  - or a number: `36`.

  The new note is previewed. Default notes follow the General MIDI drum map: 36 kick, 38 snare, 42 closed hat, 46 open hat, 39 clap, 41 / 45 toms, 49 crash, 51 ride, 37 rim.

## Step grid

![Steps](../images/steps-tie-flam.png)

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

## Long notes (Tie)

Several steps can become **one long note**:

1. Turn on **Tie**, or just hold **Cmd** (macOS) / **Ctrl** (Windows/Linux) while you drag.
2. **Click the first step and drag to the right.** The note stretches to where you release, and stops before the next note in the lane.
3. **Click a long note to remove it** in Tie mode. In normal mode, clicking any part of it also removes it.

A long note is played **once** and held across the tied steps. **Gate** shortens only its last step, so use 100 % for a fully connected note. Long notes are kept by Shift, Alter, copy/paste, MIDI export and saving.

## Edit… menu

| Item | Description |
|---|---|
| Copy / Paste Pattern | Copy the current pattern, then paste it into another pattern or another device |
| Clear Pattern | Removes every step, keeping length and resolution |
| Shift Pattern Left / Right | Rotates all lanes by one step within the length |
| Randomize Pattern | New random steps in all lanes |
| Alter Pattern | Moves the existing notes to new positions, with long notes kept whole |
| Shift / Randomize / Alter **Lane** | The same, but only for the selected lane |

## MIDI export

- **Save .mid** writes the current pattern as a one-loop MIDI file, with shuffle, flams and long notes, at the current tempo.
- **Drag MIDI**: drag this box into your DAW or Finder / Explorer to drop the pattern as a `.mid` file.
