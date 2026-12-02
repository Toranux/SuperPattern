# Using SuperPattern with MPC Beats

MPC Beats (and the MPC software) has two limits that matter here:

1. A plugin's **MIDI output can't be routed** to another track. It only reaches the currently selected track.
2. Plugins **aren't told when MPC plays or stops**, and they get no song position.

SuperPattern works around both: it sends notes through a **system MIDI port** (macOS IAC Driver, or loopMIDI on Windows) and follows MPC's **MIDI clock** on that port. Each instrument track then listens to that port on its own channel.

```
            MIDI notes (per-device channel)
 SuperPattern ───────────────▶ IAC Driver Bus 1 ───▶ MPC tracks (Input Port + Input Ch, Monitor: Merge)
      ▲                                                 │
      └──────────── MIDI clock (Start/Stop/tempo) ◀─────┘  MPC Sync Output: MIDI Clock
```

---

## 1. Create the virtual MIDI port (once)

**macOS**
1. Open **Audio MIDI Setup** (Applications → Utilities).
2. Choose **Window → Show MIDI Studio**.
3. Double-click **IAC Driver**, tick **Device is online**, and click **Apply**. *IAC Driver Bus 1* now exists.

**Windows**
1. Install **loopMIDI** (free, by Tobias Erichsen).
2. Click **+** to create a port, for example *loopMIDI Port*.
3. Use that port wherever this guide says *IAC Driver Bus 1*.

Restart MPC Beats after creating the port.

## 2. MPC Beats preferences

**Preferences → MIDI / Sync**

| Setting | Value |
|---|---|
| Input Ports → *IAC Driver Bus 1* | **GLOBAL off**, **CONTROL off**, **TRACK on** |
| Output Ports → *IAC Driver Bus 1* | **SYNC on** |
| Sync Send → **Sync Output** | **MIDI Clock** |

If *GLOBAL* stays on, MPC sends everything to the selected track. That's the symptom where notes follow whichever track you click.

## 3. SuperPattern

| Setting | Value |
|---|---|
| **MIDI OUT** | *IAC Driver Bus 1* (picked automatically when the IAC bus exists) |
| **SYNC IN** | *IAC Driver Bus 1* (also automatic) |
| **SYNC** | on |
| **To host** | **off** |

Give every device its own **CH**, for example Drums on 10, Bass on 2 and Chords on 3.

## 4. Each instrument track in MPC

Open the track's channel strip (Track panel on the left):

| Field | Value |
|---|---|
| **Input Port** | *IAC Driver Bus 1* |
| **Input Ch** | the channel of the SuperPattern device that should play it |
| **Monitor** | **Merge** (or **In**) |

**Monitor = Merge** lets the track receive even when it is not selected or armed. With *Auto*, only the selected or armed track plays.

## 5. Play

Press **Play** in MPC. SuperPattern's status shows **▶ MIDI clock** with MPC's tempo, and every device starts on beat 1. **Stop** in MPC stops it.

---

## Plugin or standalone?

Both work with the setup above. The difference is how the work is saved.

| | Plugin inside MPC | Standalone app |
|---|---|---|
| How to open | Create a **Plugin** track and choose **SuperPattern**, then open its window | Open *SuperPattern.app* / *SuperPattern.exe* |
| Saved with the MPC song | ✅ automatically, so each song has its own rack | ❌ save a `.superpattern` file yourself |
| Reopening a song | Its rack comes back by itself | Open the matching project from **PROJECT ▾ → Recent** |
| Routing | IAC + MIDI clock (as above) | IAC + MIDI clock (as above) |

**Recommended: run it as a plugin inside MPC**, so every song keeps its own patterns automatically. The plugin track itself stays silent, because SuperPattern makes no sound.

When using the standalone app, give the `.superpattern` file the same name as the MPC song.

---

## Audio Mixdown and exporting

MPC's **Audio Mixdown** renders only what is in the MPC sequence. SuperPattern plays its notes live through the IAC bus, so they are **not** in the mixdown, and no setting changes that. To get the song into MPC:

1. In SuperPattern's timeline, click **EXPORT** (MIDI EXPORT box), tick the tracks and choose **PER TRACK**.
2. Click **SAVE…** and pick a folder. Each device becomes a file named after it (`Drums.mid`, `Bass.mid` …). Exporting again replaces them.
3. Load the files onto your MPC tracks with MPC's file browser. Dragging onto a track may not work in MPC.
4. While the MPC tracks play the imported notes, set SuperPattern's **MIDI OUT** to *None* (or turn **SYNC** off), so you don't hear every note twice.

Then Audio Mixdown includes everything.

## Troubleshooting

| Symptom | Fix |
|---|---|
| *IAC Driver Bus 1* isn't in MPC's Input Port list | In Preferences → MIDI/Sync, turn **TRACK** on for the port. If the port isn't listed at all, enable the IAC bus and restart MPC. |
| Notes go to whichever track is selected | Turn **GLOBAL off** for the IAC input port, and turn **To host** off in SuperPattern. |
| Only the selected track plays | Set **Monitor** to **Merge** on every instrument track. |
| SuperPattern says *stopped* while MPC plays | Set **Sync Output = MIDI Clock**, turn **SYNC on** for the IAC output port, and set **SYNC IN** to the IAC bus with **SYNC** on in SuperPattern. |
| Notes play twice | Turn **To host** off. After importing an export into MPC, also set **MIDI OUT** to *None*. |
| SuperPattern is missing from Audio Mixdown | Live MIDI is never in a mixdown. Export the song as MIDI (see above). |
| A track plays notes from another device | Its **Input Ch** is *All*. Set it to the device's channel. |
| Hanging notes in MPC 2.x | Some MPC 2 versions ignore the channel of note-offs. Update MPC, or keep devices that share a note on different ports. |
| The `SuperPattern Out` port doesn't show in MPC | MPC can't see ports created by a plugin running inside MPC. Use the IAC bus. |
