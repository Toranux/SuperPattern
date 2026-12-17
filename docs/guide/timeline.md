# Timeline (song mode)

![Timeline](../images/timeline.png)

The timeline arranges your patterns into a song. Tick **Timeline** in the toolbar. A panel opens at the bottom of the window with one **track** per device. While the transport plays, each track picks the pattern its device plays, so you no longer switch patterns by hand.

The panel's toolbar has four boxes: **LOOP** (LOOP, REPEAT, HOST), **SONG** (END), **VIEW** (FOLLOW, zoom, FIT) and **MIDI EXPORT**. The text on the right shows the song length and, while playing, the loop pass and position.

## Tracks and clips

- A track is a row of **clips** played one after another, with no gaps. A clip is a pattern number (**A1**–**D8**) and how many times it **repeats** (`A2 ×4`). Thin marks inside a clip show each repeat.
- **A clip is as long as its pattern.** A 16-step 1/16 drum pattern is one bar, and a 4-bar melody is four bars. When you change a pattern's length later, every clip that uses it resizes and everything after it moves.
- A **Rest** clip is one bar of silence per repeat. Use it to start a part later.
- When you turn the timeline on, every empty track gets one clip with the device's current pattern, so nothing changes until you edit. An empty track (after **Clear track**) plays the device's selected pattern as usual.
- The **song** is as long as the longest track (thin line in the ruler). A shorter track keeps playing its last clip until the song ends.
- The playing clip has a white outline, and the device panel follows it. While the timeline plays, the timeline decides the pattern; the pattern buttons on a device select a pattern for editing when the transport is stopped.

The song position comes from the transport: MIDI clock (with Song Position Pointer), the host, or **PLAY ALL**. Play starts at bar 1, or where you put the playhead. A device started with **RUN** while the transport is stopped ignores its track: it plays its selected pattern with its own settings, so you can build a new pattern without playing the song.

## Loop and end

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

## Moving the playhead

Click or drag in the ruler (the bar numbers) to move the playhead. It snaps to bars; hold **Shift** for beats.

- **Stopped:** play starts there the next time, whatever starts the transport (PLAY ALL, MIDI clock or the host). A hollow triangle marks the spot, and the panel shows `from bar 9.1`. It stays there for the next plays too, until you move it again.
- **Playing:** the song jumps there when you let go. The position within the bar is kept, so the devices stay in time with MPC or the host.
- **Double-click** the ruler, or right-click › **Play from the start**, to go back to bar 1.

With a loop that plays forever, the part after the loop end can't be reached: a jump there lands in the loop.

## MIDI export

Your DAW's audio export (MPC's **Audio Mixdown**, for example) renders only what is in its own sequence. Notes that SuperPattern plays live through a MIDI port are not part of it. To put the song into the DAW, export it as MIDI.

![MIDI export](../images/timeline-export.png)

1. Click **EXPORT** in the **MIDI EXPORT** box. A checkbox appears on every track. Untick the tracks you don't want (they are dimmed).
2. Choose **ONE FILE** (one MIDI file with a track per device) or **PER TRACK** (one file per device, named after it, e.g. `Drums.mid`).
3. Either **drag** **DRAG** onto a DAW track or the desktop, or click **SAVE…** to pick a file (ONE FILE) or a folder (PER TRACK; files with the same names are replaced, so exporting again updates them).

The export plays the song from bar 1 to the END flag, or to the song end when END is off, the way you hear it: loop passes (a loop set to ∞ is exported once), repeats, value lanes (CC 7 volume, gate, velocity …), ties and glides. Each device's notes are on its MIDI channel, at the current tempo. The info on the right shows how many tracks and bars will be exported.

In MPC, dragging a file onto a track may not do anything. Use **SAVE…** and load the `.mid` with MPC's file browser instead.

## Editing clips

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

## Value lanes

Click **+** next to a track name to open a **value lane** under it. A lane gives every clip its own value for one setting. While the clip plays, that value replaces the device's own setting. A clip showing **—** leaves the device's setting as it is.

| Device | Lanes |
|---|---|
| Every device | **Volume (CC 7)**: sends MIDI volume on the device's channel when the clip starts (only when it changes) |
| Drum Pattern Sequencer | Gate, Velocity (scales Soft / Medium / Hard, 0–200 %), Shuffle, Flam time, Mute |
| Melody Pattern Sequencer | Gate, Velocity, Accent, Swing, Glide, Key, Octave, Mute |

- **Drag up / down** in a clip to set its value. Mute switches on / off with a click.
- **Double-click** a value, or right-click → **Use the device's own value here**, to clear it.
- Right-click a lane for **Same value in every clip**, **Clear the whole lane** and **Hide lane**. **✕** also hides the lane. Its values are kept and still apply while it is hidden.

## Navigating

- **Mouse wheel** scrolls up and down, **Shift + wheel** (or a sideways swipe) scrolls left and right, and **Cmd/Ctrl + wheel** zooms. You can also use **−**, **+** and **FIT** (the whole song).
- **FOLLOW** keeps the playhead in view while playing.
- **Drag the grip** on the top edge of the panel to make it taller or shorter.

The timeline, its tracks, the loop, REPEAT, the end, the panel height and the zoom are saved with the project and with the host session.
