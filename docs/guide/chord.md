# Chord Pattern Sequencer

Chords played like a guitarist or a pianist. Each bar has one chord from your key, and a **rhythm row** says how the chord is played: strums, single notes, muted chucks, bass notes, rolls. Ready-made **styles** fill the row in for you, grouped by technique.

![Chord Pattern Sequencer](../images/chord.png)

## Pattern, instrument and tonality

| Control | Description |
|---|---|
| **Bank A–D**, **1–8** | Pick one of 32 patterns. While playing, the change waits for the next bar and the waiting pattern blinks. |
| **Pattern on / off** | Off: the pattern is silent from now on, the sequencer keeps counting. |
| **GUITAR** | Six strings, a barre shape with the root on the low string (E1 to D#2). Strums run across the strings, a few ms apart. |
| **PIANO** | The root in the left hand (C1 to B1), the chord in the right hand, in the inversion closest to middle C, so chord changes move little. |
| **KEY** and scale | The chords come from this key and scale (12 modes). |
| **OCTAVE** | Moves every chord up or down by octaves (−2 to +2). |

## Style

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

## Chords

- **BARS** sets the loop: 1, 2, 4 or 8 bars, one chord per bar.
- Each label shows the roman numeral and the chord name. The playing chord is lit in copper.
- **Drag a chord up or down** for another chord of the scale. **Click** it for a menu: the 7 chords of the scale and the **chord type**: Triad, 7th, 6th, Add9, Sus2, Sus4 or Power (root and fifth). Types are built from the scale, so they always fit the key. **Use … on every bar** gives all bars the same type.

## What plays

The window under the chords shows the notes the pattern plays, bar by bar, so you see the strums, the arpeggios and how long notes ring. It is read only and follows every change.

## Rhythm row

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

## Feel

| Knob | Description |
|---|---|
| **VELOCITY** | Velocity of a normal stroke. Soft strokes play at 60 %, up strums a little softer than down strums. |
| **GATE** | Note length when Let ring is off, 5–100 % of the time to the next stroke. |
| **STRUM** | Time between two strings of a strum, 0–60 ms. A piano plays its chords almost together. |
| **SWING** | Delays every second step. |
| **HUMAN** | Small changes of timing and velocity, like a player. They are the same on every pass, so the timeline and exports repeat them. |

## Tools and Edit… menu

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

## On the timeline

Value lanes on the Chord track: MIDI volume, gate, velocity, strum, swing, humanize, key, octave and mute.
