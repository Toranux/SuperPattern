// The guide an AI reads first (get_guide). It lives here, next to the engine, so it always matches the build.
#include "ControlApi.h"

namespace sp::control
{
juce::String Api::guide()
{
    return juce::String (juce::CharPointer_UTF8 (R"GUIDE(
# SuperPattern: guide for AI

SuperPattern is a rack of MIDI pattern sequencers. It makes NO sound: it sends MIDI notes to a synth,
a sampler or a drum machine (through a MIDI port, or the plugin's MIDI out). You build music by adding
devices to the rack, writing patterns into them, and playing them. Everything the window can do, you can do.

## The basics
- Note numbers: **middle C = C3 = 60** (C1 = 36, C2 = 48, C4 = 72). Wherever a note is expected you can write a number
  (0-127) or a name like "C3", "F#1", "Bb2".
- Time is in **beats** (quarter notes). A 4/4 bar is 4 beats. A step of 1/16 is 0.25 beats.
- Patterns are named A1..A8, B1..B8, C1..C8, D1..D8 (32 per device). Numbers 0-31 also work.
- Devices are addressed by **name** or by **number** (0 = top of the rack). See `list_devices`.
- Every write tool returns the new state. Read it back and check it. Wrong values are refused with a message
  that says what is allowed, so just fix the call and try again.

## Device types (use `list_device_types` for every field)
1. **drum-pattern** (MIDI channel 10): 10 lanes x up to 64 steps. Each step is off, soft, medium or hard, and can have a flam or a tie.
   Default lane notes (General MIDI): 0 kick C1(36), 1 snare D1(38), 2 closed hat F#1(42), 3 open hat A#1(46), 4 clap D#1(39),
   5 low tom F1(41), 6 mid tom A1(45), 7 crash C#2(49), 8 ride D#2(51), 9 rim C#1(37). Change them with `laneNotes`.
   A pattern's lanes are text rows, one character per step: `.`=off `1`=soft `2`=medium `3`=hard.
   16 steps of 1/16 = one bar. Example four-on-the-floor kick: `"3...3...3...3..."`.
2. **melody-pattern** (channel 1): a rhythm ring (`hits` spread over `ring` steps, `rotate`), a second ring of `ties`,
   one chord per bar (`chords`, scale degrees 0-6), and a drawn `contour` (0 = lowest note, 1 = highest, null = rest).
   The key, mode and octave are device settings. The engine picks real notes from the scale and chord;
   `get_pattern` lists them in `notes`. Set the tonality first, then the rhythm, chords and contour.
3. **mono-pattern** (a bass or lead line): up to 32 steps, each with `note`, `velocity` (0 = no note), `tie`
   and a `curve` value that is sent as CC, pitch bend or aftertouch (`curveDest`, `curveCC`). Direction and shuffle per pattern.
4. **chord-pattern** (accompaniment, channel 1): plays FULL CHORDS like a guitarist or a pianist. The device setting
   `instrument` is "Guitar" (six-string barre voicings, strums run across the strings, `strum` = ms between strings) or
   "Piano" (bass in the left hand, close chord in the right hand). A pattern has one chord per bar (`chords`: scale degree
   0-6 and a `type`: Triad, 7th, 6th, Add9, Sus2, Sus4, Power, all built from the device's `key` and `mode`) and a
   `rhythm`: one stroke letter per step. D down strum, U up strum, X muted chuck / stab, M palm mute, R rasgueado,
   > / < rolled chord, B bass, F alternate bass, O bass octave, T upper part, P pinch, 1-9 one chord note, - hold, . rest;
   a small letter is a soft (ghost) stroke. The easy way: set `style` (e.g. "g-folk", "g-travis", "g-rasg", "p-alberti",
   "p-oompah"; `list_device_types` -> reference.styles) and then change single strokes. `sustain` = let ring.
   How it differs from melody-pattern: melody-pattern makes ONE melodic line that follows chords; chord-pattern plays the
   chords themselves (several notes at once, or broken chords). Use it under a melody or a mono bass.
5. **karvan-drum** (oriental percussion, channel 10): an AUTOMATIC ensemble for Persian, Kurdish, Arabic, Khaliji,
   Maghreb, Turkish, Balkan, Greek, Caucasus, Central Asian (Afghan, Uzbek, Uyghur), Indian and modern fusion rhythms. A pattern is a `style`
   (141 rhythmic cycles: Shesh-o-Hasht, Baba Karam, Bandari, Maqsum, Saidi, Karsilama, Ruchenitsa 7/16, Teentaal ...;
   `list_device_types` -> reference.styles, grouped by region and group) played by five parts: `drum` (tombak, darbuka,
   tabla ...), `bass` (dohol, davul, tapan, dhol ...), `frame` (daf, dayereh, riq, def ...), `metal` (senj, zang, zil,
   manjira ...) and `hands` (claps, beshkan snaps, spoons). Setting `style`, `section` (Groove, Variation, Fill, Break,
   Intro, Ending), `cycles` (1/2/4), `complexity` (0-1) or `seed` WRITES EVERY PART AGAIN. `complexity` 0 is the
   style's cycle exactly as written; higher adds that tradition's ornaments around it (Arabic tek-ka around a fixed dum-tek
   iqa; Persian: no beat left empty from 0.5, then bak, the other hand, pelengs and riz on the steps in between; Indian
   te-ka after the bols) and longer fills. Then fine-tune: `strokes` per part (D dum, T tek, K ka, S slap, P pop, J shake,
   B dha, H dhin, R roll + '-', F flam, small letter = ghost), `instruments`, `play` (which parts sound). Device settings
   shape the feel: `ornaments` (how many ghost notes), `accent` and `humanize` (both 0 by default: every stroke as written), `roll`, `levels`, `splitChannels` (one channel
   per part; off = one drum program with every sound on one channel). The KIT is `noteMap`: the MIDI note of each sound of
   each instrument (up to 4 alternates, played in turn), so the device matches the user's sampler pads. The actions
   `import_mpc_program` (reads an MPC .xpm / .xty / .xtd program and places its samples by their names: tom, tik, peleng, riz, rip,
   taragh ...), `load_kit` and `save_kit` (.karvankit files) set it from files. A kit's recorded roll / flam replace the
   R / F strokes; X Y Z are extra sounds (tombak: taragh, rat, khert).
   How it differs from drum-pattern: drum-pattern is a plain grid you fill by hand (kick, snare, hats); karvan-drum
   knows the traditions and writes whole oriental percussion parts for you, in odd meters too (7/8, 9/8, 10/8, 7/16 ...).
   Pick the section per song part: Intro -> Groove -> Variation -> Fill -> Ending, and arrange them on the timeline.
6. **karvan-melody** (oriental melodic ensemble, channel 1 + one channel per part): the melodic partner of karvan-drum.
   A pattern = a `style` (the SAME rhythm ids as karvan-drum) + a `mode` (85: Persian dastgah and avaz such as shur, homayun,
   segah, chahargah, mahur, dashti, bayat-tork; Arabic maqamat bayati, rast, sikah, hijaz, saba ...; Turkish makams; Greek
   dromoi; mugham; maqom; ragas such as yaman, bhairavi, kafi; `list_device_types` -> reference.modes with their cents).
   Four parts: `lead` (tar, santur, kamancheh, ney, oud, qanun, clarinet, sitar ...), `second` (plays the lead's melody its own
   way = heterophony, or answers it), `accomp` (ostinato on the cycle, chords, or a sustained echo) and `bass` (bass line or a
   drone: tanpura, shruti, dam). Setting `style`, `mode`, `section`, `cycles`, `complexity` or `seed` WRITES THE MELODY AGAIN
   by the rules of that tradition: phrases ask (end on the shahed) and answer (end on the ist), mostly stepwise, ragas skip
   degrees going up, dance traditions repeat motifs a degree higher or lower, ornaments by tradition (tahrir, trill, riz;
   mordent; meend). Modes with `learned: true` in reference.modes (the 12 Persian dastgahs from the radif, 10 Turkish
   makams from SymbTr, 3 Andalusian tab' from the nawba corpus, 9 Hindustani ragas from recordings) draw the lead from
   phrases LEARNED from that music (moves, cadences, phrase shapes, ist chain, note lengths, a measured silence between
   phrases; 6/8 styles: bar rhythms of Persian 6/8 songs); the last phrase ends on the mode's learned final. The other
   modes (Arabic, Greek, Balkan, Caucasus, Carnatic ...) keep the rules above. A mode's `moving` degree sounds higher
   going up than coming down (Hijaz's sixth 850 / 800, Khamaj's and Desh's Ni, Nihavend's seventh): the next note
   decides, so write it as one degree. reference.learnedFrom credits the sources. Each Persian style brings the mode learned for it (Baba Karam homayun, Gilaki dashti, pop shur ...;
   Reng and Zarbi 2/4 also their own bar rhythms). Persian DANCE and SONG styles (reference.styles -> lead "song": Baba
   Karam, Bandari, Persian Pop, Shesh-o-Hasht, Kurdish, Lori, northern ...) play the SONG kind instead of radif phrases:
   one short motif per bar on a rhythm measured in dance songs, repeated and varied bar after bar in 4-bar forms (AABA
   ...), moves and bar starts learned from songs in that scale, chromatic lower neighbours (`l`, Baba Karam's G# under A);
   classical styles (lead "radif": Chaharmezrab, Reng, Zarbi ...) keep the phrases. For the song kind, complexity only
   changes the ornaments. A style from another tradition (region + group), or a Persian
   style with another learned mode, also brings its mode and instruments; else your mode stays.
   Fine-tune with `notes` per part: one token per step, a scale DEGREE (0 = tonic, 7 = octave in a 7-note mode, -1 below),
   then marks: ~ soft, * chord, g grace, t trill, m mordent, s slide, r tremolo, l chromatic (a semitone under the
   degree above); - hold, . rest. Degrees stay in the mode, so
   quarter tones (koron, half-flats) come by themselves; they are sent as PITCH BEND (`microtones`, `bendRange` must match the
   synth, `splitChannels` keeps each part on its own channel). `key` = the tonic (G for Shur on the tar, D for Bayati).
   How it differs: melody-pattern makes one Western-scale line over chords; karvan-melody is a whole oriental ensemble in modes
   with quarter tones. Use it with a karvan-drum on the same style (and the same section) so both follow one cycle.

Each device also has: `channel` (MIDI channel 1-16), `bypass` (off), `running` (play on its own), `muted`, and a set of
sound-shaping settings (gate = note length, velocities, shuffle ...). `update_device` changes them.

)GUIDE" R"GUIDE(## Making a loop (typical flow)
1. `get_status` to see tempo and routing. `list_midi_ports` if you need to point the output somewhere (`update_settings` -> `outputDevice`).
2. `add_device` (type, name). Put different instruments on different `channel`s, one per synth.
3. `set_pattern` with the notes. Use `batch` to do several calls at once.
4. `update_settings` {"bpm": 120} then `play`. `stop` stops everything. `preview_note` plays one note to test the sound path.
5. Change the pattern while it plays: pattern edits are heard at once. `select_pattern` switches at the next bar.

Drum example:
`set_pattern` device "Drums 1", pattern "A1", data
`{"length":16,"lanes":[{"lane":0,"levels":"3...3...3...3..."},{"lane":1,"levels":"....3.......3..."},{"lane":2,"levels":"2.2.2.2.2.2.2.2."}]}`

Mono bass example:
`{"length":8,"steps":[{"note":"C1","velocity":110},{"note":"C1","velocity":80},{"note":"G1","velocity":100,"tie":true},{"note":"G1","velocity":100},
{"note":"A#1","velocity":100},{"velocity":0},{"note":"G1","velocity":90},{"note":"F1","velocity":90}]}`

Chord example (a folk guitar in G, four bars): device settings `{"instrument":"Guitar","key":"G","mode":"Major"}`, then
`{"style":"g-folk","bars":4,"chords":[0,4,5,{"degree":3,"type":"Add9"}]}`. Piano ballad: `{"style":"p-ballad"}` with
`{"instrument":"Piano"}`. The action `new_pattern` picks a style and a progression by itself; `vary` changes a few strokes.

Karvan Melody example (on top of the drums below): `add_device` {"type":"karvan-melody","settings":{"key":"G"}}, then A1
`{"style":"fa-shesh-hasht","mode":"shur","section":"Groove"}`; a sad version in Bayat-e Esfahan: `{"mode":"esfahan"}`;
change one note: read `notes`, edit the tokens, write them back.

Karvan example (a Persian 6/8 for a wedding song): `add_device` {"type":"karvan-drum"}, then pattern A1
`{"style":"fa-shesh-hasht","section":"Groove","complexity":0.5}`, A2 `{"style":"fa-shesh-hasht","section":"Fill","cycles":2}`,
A3 `{"style":"fa-shesh-hasht","section":"Ending"}`. Only tombak and daf: `{"instruments":{"frame":"daf"},"play":{"bass":false,"metal":false,"hands":false}}`
or the action `ensemble` {"preset":"drum"}. Set the tempo inside the style's range (reference.styles -> tempo).

Melody example: set the device to `{"key":"A","mode":"Minor","octave":2}`, then a pattern
`{"bars":4,"resolution":"1/16","ring":16,"hits":7,"chords":[0,5,3,4],"contour":[0.3,0.35,0.5,...]}` or use the action `new_melody`.

## Song mode: the timeline (arrangement)
Without the timeline each device plays its selected pattern forever. With it, every device has a **track**: a row of clips, each
clip = a pattern + repeats. Use it to build intros, verses, drops.
1. `set_track` {device, clips:[{"pattern":"A1","repeats":4},{"pattern":"B1","repeats":8},{"pattern":"rest"}]}
2. `update_timeline` {"enabled":true} (devices with empty tracks get one clip of their selected pattern)
3. `play`. `seek` jumps while playing. `export_song_midi` writes the arrangement as a .mid file.
A clip's `values` change parameters while it plays: volume (MIDI CC 7), gate, velocity, shuffle, mute, transpose, key ...
(`list_device_types` -> clipParameters). Example: `{"pattern":"A1","repeats":2,"values":{"gate":0.3,"volume":90}}`. Use null to remove a value.
Clip length = the pattern's length x repeats, so changing a pattern's length moves everything after it.

### Repeats, Loop and End are three different things
Positions are in **beats from the start of the song** (4/4: bar 1 = beat 0, bar 5 = beat 16, bar 17 = beat 64). Read `barBeats` and `songLengthBeats` from `get_timeline`.

1. **`repeats` of a clip** plays that one pattern several times in a row, then the next clip follows. It only builds the arrangement.
   It is NOT a loop of the song. Do not use it to make "the song repeat" or "stop after N times".
2. **Loop section** (`loop`, `loopStart`, `loopEnd`, `loopCount`): when the song reaches `loopEnd` it jumps back to `loopStart`.
   - `loopCount` = how many times the section plays IN TOTAL, then the song goes on past `loopEnd`. `0` = forever (the song never gets past the loop).
   - `loopEnd` -1 = the end of the song. `loopStart` 0 = the start. DEFAULT: loop is ON, from 0 to the end of the song, forever.
     So by default a finished arrangement just repeats from the top. Turn it off with `"loop": false` for a song that plays once.
   - Example: intro (bars 1-4), a verse (bars 5-8) that plays 4 times, then an outro (bars 9-12): `loopStart` 16, `loopEnd` 32, `loopCount` 4, `loop` true.
3. **End marker** (`endEnabled`, `endPosition`): from the end position on, everything is silent and, when SuperPattern plays on its own tempo, play stops.
   - `endPosition` -1 = the end of the song. Turn it on with `"endEnabled": true`.
   - WITHOUT the end marker the song does not stop: after the last clip every track keeps playing its LAST clip forever. So to make a song that ends,
     set `endEnabled` true (and `loop` false, or a finite `loopCount`).
   - Example, play 16 bars once and stop: `{"loop": false, "endEnabled": true, "endPosition": 64}`.

Recipes (check with `get_timeline` afterwards):
- "A loop that keeps going": set the track, `{"enabled": true}` (the default loop does the rest). Or skip the timeline and just `play` the selected patterns.
- "Play this section 4 times, then continue": `loopStart`, `loopEnd`, `loopCount: 4`.
- "Play the song once and stop at the end": `{"loop": false, "endEnabled": true}`.
- "Intro, then loop the groove forever": `loopStart` = where the groove starts, `loopEnd` = where it ends, `loopCount` 0.
- `cuePosition` (or `play` with `from`) sets where playback starts. `export_song_midi` writes the song from the start to the end: a loop that is forever is written once, a finite `loopCount` is written that many times.

## Things to know
- Output goes to the port set with `outputDevice` and/or SuperPattern's own virtual port and/or the plugin MIDI out. Without a synth listening
  you will hear nothing; `get_status` shows the routing.
- With `sync` on, SuperPattern follows an external MIDI clock or the host; then the host decides when it plays. Use `update_settings` {"sync":false}
  to play on its own tempo.
- `undo` / `redo` step back and forth, one step each, in the same history as Undo in the window: every tool call that
  changes something is one step, a whole `batch` is one step, and the user's own edits in the window are steps too.
  `get_status` shows `canUndo`, `canRedo` and `unsavedChanges`.
- `new_project` and `open_project` replace the project and cannot be undone. They are refused while there are unsaved
  changes: `save_project` first, or pass `"discard_changes": true` only when the user agreed to lose them.
  `remove_device` can be undone. `export_project_xml` is a complete backup (and `save_project` writes a file).
- `screenshot` shows you the window as the user sees it (a PNG; `crop` {x,y,w,h} and `max_width` to zoom in).
- A device can hold 64-step drum patterns at 13 resolutions from 1/2 to 1/128 (incl. triplets such as "1/16T").
- Musical hints: keep kick and bass from fighting (different steps), leave rests, vary velocity (hats 1-2, accents 3),
  use ties for long bass notes, use a different pattern slot per section and arrange them on the timeline.
- Chords and melody together: give the chord-pattern and the melody-pattern the same key, mode and `chords`, so the
  melody's notes fit the chords that play under it.
)GUIDE"));
}
} // namespace sp::control
