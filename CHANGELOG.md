# Changelog

All notable changes to SuperPattern are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/) and the project uses [Semantic Versioning](https://semver.org/).

## [Unreleased]

## [2.0.0] – 2026-12-17

SuperPattern 2 grows from two pattern devices to six, and AI apps can now play it.

- **Three new devices**: the [Chord Pattern Sequencer](https://superpattern.toranux.com/guide/chord.html), [Karvan Drum](https://superpattern.toranux.com/guide/karvan-drum.html) (oriental percussion, 140 rhythms from 11 regions) and [Karvan Melody](https://superpattern.toranux.com/guide/karvan-melody.html) (85 modes with quarter tones).
- **AI control**: Claude, ChatGPT (through Codex), Cursor and other AI apps can build, arrange and play your songs. MCP is built in and stays on your computer.
- **Undo / redo** and an unsaved-changes mark.
- **New website and docs**: all documentation now lives on [superpattern.toranux.com](https://superpattern.toranux.com), with search and one page per device.

### Website and documentation
- The documentation moved from GitHub to the website, [superpattern.toranux.com](https://superpattern.toranux.com). It has search, a menu, a table of contents on each page, and the app's dark colours.
- The User Guide is now one page per device ([Drum](https://superpattern.toranux.com/guide/drum.html), [Melody](https://superpattern.toranux.com/guide/melody.html), [Mono](https://superpattern.toranux.com/guide/mono.html), [Chord](https://superpattern.toranux.com/guide/chord.html), [Karvan Drum](https://superpattern.toranux.com/guide/karvan-drum.html), [Karvan Melody](https://superpattern.toranux.com/guide/karvan-melody.html), [Timeline](https://superpattern.toranux.com/guide/timeline.html)), plus pages for the basics, projects and settings, shortcuts and the FAQ.
- A new home page shows all six devices, song mode and the AI control. The changelog and credits are on the site too.
- The files in `docs/` have new names (`install.md`, `mpc-beats.md`, `ai-control.md`, `developers/building.md`, `developers/architecture.md`, `guide/*.md`). The packages ship `install.md` in place of `PLATFORMS.md`.

### Karvan Drum (new device)
- A fifth device type in **+ ADD DEVICE**: an **automatic oriental percussion ensemble**. *Karvan* is Persian for *caravan*: it covers the rhythms along the old caravan routes.
- **140 styles in 11 regions**, grouped: **Persian** (Classical, Tehrani & Pop, Bandari & South, Kurdish, Lori & Bakhtiari, Khorasan & East, North, Sufi & Zurkhaneh: Chaharmezrab, Reng, Shesh-o-Hasht, Baba Karam, Bandari, Leva, Bushehri Dammam, Halparke, Daf Zikr, Dastmal-bazi, Chub-bazi, Gilaki, Zurkhaneh ...), **Arabic** (Maqsum, Baladi, Saidi, Malfuf, Ayyub, Masmoudi Kabir, Sama'i Thaqil, Dawr Hindi, Dabke, Chobi ...), **Khaliji**, **Maghreb** (Chaabi, Gnawa, Rai ...), **Turkish** (usul, folk and Roman: Duyek, Aksak, Curcuna, Karsilama, Zeybek, Horon, Roman Havasi, Ciftetelli ...), **Balkan** (Ruchenitsa 7/16, Kopanitsa 11/16, Buchimish 15/16, Lesnoto, Cocek ...), **Greek**, **Caucasus**, **Central Asia** (Afghan, Uzbek, Uyghur), **Indian** (Teentaal, Keherwa, Dadra, Rupak, Jhaptaal, Ektaal, Deepchandi, Bhangra, Garba, Qawwali, Carnatic talas ...) and **Modern** fusion.
- **Five parts** and **46 instruments**: hand drums (tombak, darbuka, doholak, naqqareh, mirwas, kudum, zerbaghali, tabla, dholak, mridangam), bass drums (dohol, dammam, davul, tapan, daouli, tabl, tbal, nagara, dhol), frame drums (daf, dayereh, riq, mazhar, def, bendir, tar, ghaval, doira, dap, kanjira, ghatam), metal (senj, zang, zil, sagat, qraqeb, manjira, chimta) and hands (claps, beshkan, ghashoghak, kasik, khartal, dandiya). Each names its sounds its own way (tom, bak, peleng; ge, na, tin ...).
- **A generator per tradition**: the cycle never moves; Persian bak, peleng and riz rolls; Arabic and Turkish tek-ka, ka pickups and slaps; interlocking Gulf claps; Balkan mallet and switch; Indian theka with te-ka and a **tihai** that lands on sam.
- **Sections** Groove, Variation, Fill, Break, Intro and Ending; **1, 2 or 4 cycles**; **Complexity**; **Generate** and **Vary**; **Full / Drums / Percussion** or any part alone.
- **Fine-tune**: paint strokes (dum, tek, ka, slap, pop, shake, dha, dhin, roll, flam, ghost notes), change instruments, levels; **Velocity, Accent, Ornaments, Swing, Human, Roll**.
- **Kits** (**Sounds…**): the MIDI note of every sound, to match your sampler; up to four notes per sound, played in turn (tom1, tom2 …). **Import MPC program…** reads an MPC `.xpm`, `.xty` or `.xtd` (drum kit) program and places its samples by their names (tom, tik, peleng, riz, rip, taragh, rat, khert …); **Save / Load kit** as `.karvankit` files; General MIDI by default. One channel for everything, or one per part. A loaded kit is complete: instruments it has no notes for stay silent instead of falling back to General MIDI notes (which hit the wrong pads). A sound the kit has no note for plays the closest one it has (eshare, peleng, slap → bak → tom). Complexity 0 plays the plain cycle of the style, without variations.
- Karvan Drum: Complexity 0 plays a style's cycle exactly as written; higher fills it with ornaments. Persian styles leave no beat empty from 50 % (a tom after each dum, bak on the others) and fill the steps in between with bak, the other hand and pelengs. Accent and Humanize start at 0, so strokes play as written.
- A kit's **recorded roll and flam** (the tombak's riz and rip) replace the played R and F strokes; three **extra sounds** X, Y, Z per instrument (the tombak's taragh, rat and khert).
- Odd meters: a pattern switch waits for the end of the playing loop. Timeline value lanes: volume, velocity, accent, ornaments, swing, humanize, roll and mute. Save .mid and Drag MIDI.
- The Karvan look: calm Persian night tones with a faint naghsh-o-negar ornament (eslimi scrolls, khatai flowers) behind the boxes. Karvan Drum is turquoise, Karvan Melody lapis.
- The AI control reaches all of it (`karvan-drum`; the whole catalogue in `list_device_types`).

### Karvan Melody (new device)
- A sixth device type: the **melodic partner of Karvan Drum**. The same 140 styles (rhythms), in **85 modes** with their quarter tones: Persian dastgah and avaz (Shur, Abu-Ata, Bayat-e Tork, Afshari, Dashti, Homayun, Bayat-e Esfahan, Segah, Chahargah, Mahur, Rast-Panjgah, Nava), Arabic maqamat (Rast, Bayati, Sikah, Hijaz, Saba, Nahawand, Ajam, Kurd, Huzam, Nikriz, Hijazkar, Suznak), Maghreb modes, Turkish makams, Balkan scales, Greek dromoi, Azerbaijani mugham, Central Asian maqom and Indian ragas (Yaman, Bhairav, Bhairavi, Kafi, Khamaj, Asavari, Todi, Marwa, Bhupali, Malkauns ... and Carnatic ragas).
- **Four parts**: **Lead**, a **Second voice** that plays the melody its own way (heterophony) or answers it, **Accompaniment** (ostinato on the cycle, chords on the off-beats, or a sustained echo) and **Bass / drone** (tanpura, shruti box, dam duduk). **34 instruments** set each part's register and whether it plays the tremolo.
- **A melodic generator per tradition**: phrases that ask (end on the shahed) and answer (end on the ist), stepwise lines that lean on the shahed, ragas that leave out degrees going up or down, sequences in dance tunes, ornaments by tradition (tahrir, trill, riz, mordent, slide / meend). The same sections as Karvan Drum (Intro is a taqsim / alap with long sliding notes).
- **Persian melodies learned from the radif**: in the 12 Persian modes the lead is drawn from counts measured in the radif of Mirza Abdollah and Karimi (moves from each note, phrase shapes, cadences, the ist of the next phrase, note lengths) and, for 6/8 styles, the bar rhythms of Persian 6/8 songs. No melody is stored, only counts (made by MelodyLab, `Source/KarvanPhraseModels.cpp`). The modes were corrected from the same data: Segah A-koron 500 (was 550), Bayat-e Esfahan raised seventh 1100 (was 1000), Abu-Ata shahed on the third, Dashti ist on the fifth, Afshari ist on the fourth. Each Persian style starts in its own learned mode (Baba Karam Homayun, Gilaki Dashti, Chaharmezrab Mahur ...; was Shur for almost all), and Reng and Zarbi 2/4 play their own bar rhythms from the radif.
- **Persian dance and song melodies (song kind)**: Baba Karam, Bandari, Persian Pop, Shesh-o-Hasht and the Kurdish, Lori, Khorasani, northern and Sufi dance styles no longer play radif phrases. Their lead is one short motif per bar on a rhythm measured in dance songs, repeated and varied bar after bar in 4-bar forms (AABA ...), with moves and bar starts learned from songs in that scale (counts only, made by MelodyLab). Classical styles (Chaharmezrab, Reng, Pish-daramad, Zarbi) keep the radif phrases.
- **More learned modes**: 10 Turkish makams (from SymbTr), 3 Andalusian tab' (from the Arab-Andalusian corpus) and 9 Hindustani ragas (from recordings) now draw the lead from learned phrases, like the Persian modes. Other modes keep their rules.
- **Silence between phrases**: learned leads rest after each phrase but the last, as long as the music they were learned from (taken from the last note first; a long rest moves the next phrase to the next bar).
- **Moving degrees**: Hijaz's sixth (850 up, 800 down), Hicaz's sixth (883 / 792), the seventh of Hicazkar and Nihavend (1086 / 996) and of Rasd, Khamaj and Desh (1100 / 1000) sound by direction; the next note decides.
- Turkish **Saba**'s fourth is now 430 cents (was 384), where the makam data plays it.
- **⚙ Settings → About and credits** and [Credits](https://superpattern.toranux.com/credits.html): the sources the learned melodies were measured from.
- New ornament **Chromatic** (`l`): the note a semitone under the degree above, the chromatic lower neighbour of dance songs (Baba Karam's G# under A).
- Removed the **Motrebi 2/4** style (no Motrebi song to learn from). Projects that used it open in Zarbi 2/4.
- **Quarter tones as pitch bend** (on by default, with the synth's bend range), one channel per part; off = the nearest semitone.
- **Ensemble lanes** in scale degrees: paint notes (drag to hold, up / down for another degree), chords, holds, rests and ornaments; soft notes. Mode, key and octave; **Velocity, Ornaments, Swing, Human, Gate, Speed**; Generate, Vary, Up / Down a Degree; Save .mid and Drag MIDI with the pitch bends.
- Timeline value lanes: volume, velocity, ornaments, swing, humanize, gate, key, octave and mute. The AI control reaches all of it (`karvan-melody`; notes as degree tokens).
- Karvan Drum and Karvan Melody share their styles, their transport and their look (`KarvanCommon`, `KarvanLook`).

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
- **Claude, ChatGPT and any other AI can now play and edit SuperPattern.** The plugin runs a small control server on this computer only (`127.0.0.1:7437`) that reaches everything the window can do: add and remove devices, every setting, every step of every drum, melody, mono and chord pattern, actions (shift, randomize, transpose ...), the timeline (tracks, clips, clip values, loop, end marker), MIDI routing and tempo, play / stop / seek, project files, undo, a picture of the window, and MIDI export. Wrong values are refused with a message that says what is allowed.
- **MCP is built in: nothing to install, and everything stays on this computer.** AI apps that start a program (Claude Desktop, Claude Code, Codex / ChatGPT, Cursor, Gemini CLI) run `superpattern-mcp --mcp`, a small program shipped with the app (macOS: `SuperPattern.app/Contents/MacOS/superpattern-mcp`; Windows and Linux: next to the app). It finds the running SuperPattern (app or plugin) and opens the app when none is running. Apps that take a URL use `http://127.0.0.1:7437/mcp`. The same connection as LoopLoopGo's.
- A Claude Desktop extension (`SuperPattern.mcpb`): double-click it to connect Claude to SuperPattern; nothing leaves this computer. `tools/package_claude.sh` builds it.
- **ChatGPT** connects through **Codex**, with the same `--mcp` command as Claude Code.
- **⚙ Settings → AI assistants (MCP)…** turns the control on and off, and shows the command and the URL with Copy buttons. `SUPERPATTERN_CONTROL=0` also turns it off. It is left out of the Mac App Store build.
- New tools `undo`, `redo` and `screenshot`; `new_project` and `open_project` refuse to drop unsaved changes unless `discard_changes` is true; `get_status` tells `canUndo`, `canRedo` and `unsavedChanges`. The tool list carries MCP's `annotations.readOnlyHint`.
- The AI guide explains **Repeats, Loop and End** with recipes (a clip's repeats, the loop section and its count, the end marker, what happens without an end), and the tool descriptions say how they differ.
- A test fails when the AI side is out of date with the plugin (undescribed setting, device missing from the guide).
- Docs: [AI control](https://superpattern.toranux.com/ai-control.html) (setup for Claude Desktop, Claude Code, Codex / ChatGPT and Cursor).

### Undo and unsaved changes
- **↶ Undo / Redo ↷** under the logo, and Cmd/Ctrl+Z, Cmd/Ctrl+Shift+Z in the standalone app: every edit in the window (and every AI change) is a step, up to 100.
- The project name shows **•** when there are unsaved changes, and **New** and **Open** ask before dropping them.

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
