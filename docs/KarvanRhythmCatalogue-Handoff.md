# Karvan rhythm catalogue handoff for Claude

## Why this bundle exists

The JSON beside this file is an exact extraction of the rhythm styles currently declared in `Source/KarvanCatalogue.cpp`. It contains 140 styles from 11 regions, including each style's ID, meter, grouping, step resolution, current cycle (`skeleton`), default instruments, literal per-part strings when present, tempo range, swing, and help text.

**This is an inventory of the current code, not a verified collection of authentic regional rhythms.** Do not treat descriptions, comments, or generated notes as sources of musical truth.

## What the current code actually stores

- A style stores one cycle string (`skeleton`) and optional per-part strings. Null per-part entries are derived procedurally.
- It does not store a bank of complete authored phrases for Groove, Variation, Fill, Break, Intro, and Ending.
- `KarvanDrum.cpp` adds notes and constructs several section behaviors with generic rules and random choices. Those outputs are not a catalogue of source-verified traditional phrases.
- Style IDs are persisted in projects. Preserve every existing ID and existing project compatibility.

## Requested implementation

Replace guessed phrase generation with a data-driven phrase library. A phrase must contain a complete, aligned step string for each active ensemble role (drum, bass, frame, metal, hands), plus its `styleId`, section, name/variant, meter/grouping identity, and source/reference. Selection may vary by a deterministic seed, but it must choose only among authored phrases for that style and section. Do not edit the selected phrase by adding guessed notes afterward.

When a style/section has no verified phrase data:

1. Keep the existing canonical groove available as the base cycle.
2. Do not fabricate a variation, fill, break, intro, or ending from generic rules.
3. Mark that section as not yet sourced/available in the UI or returned metadata.
4. Never substitute a phrase from a similar style, region, meter, or filename.

Validate phrase lengths against the style's step count and meter/grouping; validate stroke characters against `KarvanCommon.h`; make seeded selection repeatable; keep authored sources and uncertainty explicit. Prefer small source-backed batches over filling empty slots from model memory.

## Existing stroke notation in the code

`D` dum, `T` tek, `K` ka, `S` slap, `P` pop/open tone, `J` shake, `B` combined D+T, `H` combined D+P, `R` roll start, `-` roll continuation, `F` flam, `X/Y/Z` instrument-specific sounds, `.` rest, lowercase soft/ghost stroke. Confirm instrument mappings in `KarvanCatalogue.cpp` and `KarvanDrum.h`; do not assume the same letter has the same physical sound on every instrument.

## Files to read

- `docs/KarvanRhythmCatalogue-Handoff.json` — exact current catalogue inventory.
- `Source/KarvanCatalogue.cpp` — current style and instrument definitions.
- `Source/KarvanCommon.h` — style/phrase-related types and notation.
- `Source/KarvanDrum.cpp` — current generator and section rules.
- `Source/KarvanDrum.h` — pattern/device model.

If you use external references to add real rhythms, cite the source for every authored phrase, preserve different regional variants where sources disagree, and leave the phrase unavailable when the source does not establish a complete pattern. Do not claim that audio listening confirmed a rhythm unless the audio was actually auditioned and checked.
