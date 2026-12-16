# AI control

SuperPattern can be played and edited by an AI assistant (Claude, ChatGPT, or anything that speaks MCP or HTTP). Everything the window can do is reachable: add devices, write patterns step by step, change every setting, arrange the timeline, route MIDI, save and export.

```
 AI (Claude, ChatGPT, ...)  ──MCP──▶  mcp/  (Node, adapter)  ──HTTP, this computer only──▶  SuperPattern (the plugin / app)
```

- **`Source/Control/`** is the control API inside SuperPattern. It is the only place where features are described.
- **`mcp/`** is a thin adapter. It has no music logic: it turns the API's tool list into MCP tools. See [mcp/README.md](../mcp/README.md) to set it up for [Claude](../mcp/claude/README.md) or [ChatGPT](../mcp/chatgpt/README.md).

## Switching it on

It is on by default and listens on `127.0.0.1:7437` (this computer only). Turn it off in **⚙ Settings → Let AI assistants play and edit this**, or start SuperPattern with `SUPERPATTERN_CONTROL=0`. `SUPERPATTERN_PORT=n` changes the first port. If the port is taken (a second SuperPattern, for example), the next of ten ports is used. The Mac App Store build leaves the server out.

## The HTTP API

| Route | |
|---|---|
| `GET /health` | `{"ok":true,"app":"SuperPattern","version":…,"port":…,"instances":[{"id":1,"name":…}]}` |
| `GET /tools` | Every tool: `name`, `description`, `inputSchema` (JSON Schema), `readOnly` |
| `GET /openapi.json` | The same as an OpenAPI 3 document (for Custom GPT Actions and other OpenAPI tools) |
| `POST /call/<tool>` | JSON arguments in. Out: `{"ok":true,"result":…}`, or `{"ok":false,"error":"what to fix"}` with status 400 |

Pick one of several instances in a DAW with `?instance=<id>` (or the `X-SuperPattern-Instance` header). Without it the first one answers.

```bash
curl -s http://127.0.0.1:7437/call/add_device -d '{"type":"drum-pattern","name":"Drums"}'
curl -s http://127.0.0.1:7437/call/set_pattern -d '{"device":"Drums","pattern":"A1","data":{"lanes":[{"lane":0,"levels":"3...3...3...3..."}]}}'
curl -s http://127.0.0.1:7437/call/play -d '{}'
```

### Safety

- Only this computer: the server binds to `127.0.0.1`, refuses requests that carry an `Origin` header (web pages) and requests whose `Host` is not `127.0.0.1` / `localhost` (DNS rebinding).
- Files are only written where a tool is told to (`save_project`, `export_*`), as absolute paths, and always with the `.superpattern` or `.mid` extension.
- Every call runs on the UI thread, one at a time, like a click. It never touches the audio thread directly.

## The tools

`get_guide` returns the guide the AI reads first (note numbers, drum map, workflows). It lives in `Source/Control/ControlGuide.cpp`, so it always matches the build.

| Group | Tools |
|---|---|
| Overview | `get_guide`, `get_status`, `get_project`, `batch` |
| Transport & settings | `play`, `stop`, `seek`, `get_settings`, `update_settings` (tempo, sync, MIDI output port, clock input, To host, preview options), `list_midi_ports`, `preview_note` |
| Rack | `list_device_types`, `list_devices`, `add_device`, `remove_device`, `move_device`, `get_device`, `update_device` |
| Patterns | `list_patterns`, `get_pattern`, `set_pattern`, `select_pattern`, `pattern_action`, `copy_pattern`, `export_pattern_midi` |
| Song | `get_timeline`, `update_timeline`, `get_track`, `set_track`, `export_song_midi` |
| Projects | `new_project`, `save_project`, `open_project`, `list_recent_projects`, `export_project_xml`, `import_project_xml` |

`list_device_types` describes every device completely: each setting (type, range, allowed names), the pattern format, the actions and the timeline clip parameters. Nothing is hidden behind the window.

**Reading and writing.** Writes only change what you list, validate every value, and answer with the new state. A wrong value is refused with a message that says what is allowed (`resolution: unknown value "1/3". Use one of: 1/2, 1/2T, …`), so an AI corrects itself in one more call. A pattern that was read can be written back unchanged (`copy_pattern` does exactly that).

**Notes** are `0-127` or names such as `C3`, `F#1`, `Bb2` (middle C = C3 = 60). **Time** is in beats. **Patterns** are `A1`–`D8` or `0`–`31`. **Devices** are addressed by name or number.

### Drum pattern format

```json
{ "length": 16, "resolution": "1/16", "shuffle": false,
  "lanes": [ { "lane": 0, "levels": "3...3...3...3...", "flams": "................", "ties": "................" } ] }
```

One character per step. Levels: `.` off, `1` soft, `2` medium, `3` hard. A lane can also take `"clear": true` and `"hits": [{"step": 6, "level": "hard", "flam": true, "ties": 1}]` (applied last). Lane notes are the device setting `laneNotes`.

### Melody pattern format

`bars` (1, 2, 4, 8), `resolution`, `ring` (16 / 32), `hits`, `rotate`, `ties`, `tieRotate`, `arpNotes`, `arpMode`, `harmony`, `chords` (scale degree per bar), `contour` (0 = low … 1 = high, `null` = rest). A reading also has `rhythm` (the ring as text) and `notes` (the notes that really play), both read only.

### Mono pattern format

`length`, `resolution`, `direction`, `shuffle` and `steps`: `[{"note": "C1", "velocity": 100, "tie": false, "curve": 64}]`. Velocity 0 = no note; `curve` `null` = nothing drawn. A step can be addressed with `"index"`.

### Chord pattern format

`bars` (1, 2, 4, 8), `resolution` (`1/8`, `1/8T`, `1/16`, `1/16T`), `length` (1–32), `sustain` (let ring), `rhythm` and `chords`.
`rhythm` is one stroke letter per step: `D` down, `U` up, `X` muted, `M` palm mute, `R` rasgueado, `>` / `<` rolled, `B` bass, `F` alternate bass, `O` bass octave, `T` upper part, `P` pinch, `1`–`9` one chord note, `-` hold, `.` rest; a small letter is soft. Writing it also sets `length`.
`chords` is one entry per bar: a scale degree `0`–`6`, or `{"degree": 4, "type": "7th"}` (types: Triad, 7th, 6th, Add9, Sus2, Sus4, Power). A reading adds each chord's `name`, `roman` and `notes`, and `styleName` ("" once the rhythm was edited).
`style` (e.g. `"g-folk"` or `"Folk D-DU-UDU"`) writes a ready-made rhythm first, then the other values of the same call apply. `list_device_types` → `reference.styles` lists all 30 with their rhythm; the device setting `instrument` (Guitar / Piano) decides how they sound.

```json
{ "style": "g-travis", "bars": 4, "chords": [0, 5, {"degree": 3, "type": "Add9"}, 4] }
```

### Karvan pattern format

Generator values: `style` (id or name, e.g. `"fa-shesh-hasht"` or `"Baba Karam"`), `section` (Groove, Variation, Fill, Break, Intro, Ending), `cycles` (1, 2, 4), `complexity` (0–1), `seed`. Setting any of them writes every part again (the style first, then one generation).
Play values (applied after the generation): `resolution`, `swing`, `instruments` (`{"drum": "tombak", "frame": "daf", "metal": "none"}`), `play` (`{"bass": false}`) and `strokes` (`{"drum": "D.T...T.D...T..."}`, all cycles; a shorter text is filled with rests).
Strokes: `D` dum, `T` tek, `K` ka, `S` slap, `P` pop / peleng / tin, `J` shake, `B` dha (D+T), `H` dhin (D+P), `R` roll (longer with each `-`), `F` flam, `.` rest; a small letter is a ghost note.
A reading adds `styleName`, `region`, `meter`, `grouping` (beat groups in steps), `length` (steps per cycle), `totalSteps` and `beats`.
Device settings: `velocity`, `accent`, `ornaments`, `humanize`, `roll`, `levels` (per part), `splitChannels` and the kit `noteMap`: `{"tombak": {"dum": ["D3", "D#3"], "Peleng": "E3", "taragh": null}}` (one note, up to 4 alternates played in turn, or null; sounds by id `dum tek ka slap pop shake roll flam x y z` or by the instrument's own names; `{"reset": true}` = General MIDI).
Kit actions (the pattern argument is not used): `import_mpc_program` (`file`: an `.xpm`, `.xty` or `.xtd`, `instrument`: an id or a part) places a program's samples by their names; `save_kit` / `load_kit` (`file`) write and read `.karvankit` files.
Actions: `generate` (new seed; optional `section`, `complexity`, `cycles`), `vary`, `ensemble` (`full`, `drums`, `percussion` or one part), `clear`, `shift`.
`list_device_types` → `reference` lists the regions with their rules, all 140 styles (meter, grouping, cycle, tempo, instruments) and the 46 instruments with their sounds.

```json
{ "style": "ba-ruchenitsa", "section": "Fill", "cycles": 2, "complexity": 0.7 }
```

### Karvan Melody pattern format

Generator values: `style` (the same ids as karvan-drum; a style of another tradition also brings its mode and instruments), `mode` (id or name: `"shur"`, `"Bayati"`, `"yaman"` ...), `section`, `cycles`, `complexity`, `seed`. Setting any of them writes the melody again. `reference.modes` marks the modes with learned phrases (`learned`) and a `moving` degree (`{degree, up, down}`: higher going up than coming down; the next note decides). `reference.learnedFrom` credits the sources. `reference.styles` marks each Persian style's `lead`: `"song"` (dance and song styles: one motif per bar, repeated and varied in 4-bar forms) or `"radif"` (classical phrases).
Play values: `resolution`, `swing`, `instruments` (`{"lead": "tar", "second": "kamancheh", "accomp": "santur", "bass": "none"}`), `play` and `notes`.
`notes` per part is one token per step: a scale degree (`0` tonic, `7` octave in a 7-note mode, `-1` below), then marks `~` soft, `*` chord, and an ornament `g` grace, `t` trill, `m` mordent, `s` slide, `r` tremolo, `l` chromatic (a semitone under the degree above); `-` hold, `.` rest. Example: `"0 . 1 2t - - 4~ 3s 2 - - -"`.
A reading adds `styleName`, `modeName`, `meter`, `grouping`, `length`, `totalSteps`, `beats` and `scale` (the mode's notes in the device key, quarter tones in cents, e.g. `"A3-50"`).
Device settings: `key`, `octave`, `velocity`, `ornaments`, `humanize`, `gate`, `speed`, `microtones` (pitch bend), `bendRange`, `splitChannels`, `levels` and `octaves` (per part).
Actions: `generate`, `vary`, `transpose` (`degrees`), `clear`, `shift`. `list_device_types` → `reference` lists the modes (with cents, shahed, ist, seyir), the instruments and the styles.

```json
{ "style": "fa-shesh-hasht", "mode": "esfahan", "section": "Groove", "cycles": 2 }
```

### Timeline

`set_track` takes `clips`: `[{"pattern": "A1", "repeats": 4, "values": {"gate": 0.4, "volume": 90}}, {"pattern": "rest"}]`. The value ids per device are in `list_device_types` → `clipParameters`. `update_timeline` turns song mode on and sets loop, end marker and the start position.

## Adding to the API

- **A new setting on a device:** one line in its `settingsFields()` (`Source/Control/<Device>Remote.cpp`), or in `patternFields()` for a pattern value. Reading, writing, range checks and the JSON schema come from that line.
- **A new device type:** implement the remote part of `sp::Device` (`settingsFields`, `getPattern`, `setPattern`, `describePattern`, `isPatternUsed`, `actions`, and `describeExtra` for reference such as ready-made styles). The rack, pattern, timeline and export tools then work for it with no change.
- **A new tool:** add it in `Source/Control/ControlApi.cpp` or `ControlSong.cpp` with `add (name, description, properties, required, readOnly, handler)`. Write the description for an AI reader. Throw `control::fail ("what to fix")` for bad input.
- Add a test to `tests/ControlTests.cpp`, refresh the saved tool list with `SP_UPDATE_SNAPSHOT=1 ./build/SuperPatternControlTests`, and add a line to the [changelog](../CHANGELOG.md).
- **Changing or removing a feature counts too.** The AI side must follow every change to the plugin. `testAiSideIsUpToDate` fails when the saved tool list is stale, a device type is missing from the guide, or a setting has no description.

Rules that stay: tools run on the message thread; anything the audio thread reads is still an atomic that the tool writes (same as the UI); `typeID`s and XML attribute names are never changed.
