#pragma once
#include "KarvanDrum.h"

/**
    Kits for Karvan Drum: which note plays each sound of each instrument, so the device matches the
    pads or keys of your sampler.

    - Import an MPC program (.xpm from MPC 2, or a .xty / .xtd track from MPC 3): the samples' names
      say which sound they are (tombak_tom1 -> Tom, tombak_peleng2 -> Peleng ...), the program says
      which key or pad plays them. Several samples of one sound become alternates (played in turn).
      In a kit of several instruments, samples named after another one ("Daf Tom 1") are left out.
    - Save a whole kit as a .karvankit file (JSON) and load it into any project.
*/
namespace sp::karvan
{
/** One sample of a program and the key that plays it. */
struct KitSample
{
    juce::String name;
    int note = 0;
};

/** The samples of an MPC program, in program order. Empty with `error` set if the file can't be read. */
std::vector<KitSample> readMpcProgram (const juce::File&, juce::String& error);
/** The same from the program's text (XML of an .xpm, or the JSON of an .xty / .xtd after its header). */
std::vector<KitSample> parseMpcProgram (const juce::String& text, juce::String& error);

/** Which samples are which sounds of an instrument. */
struct KitMatch
{
    std::array<std::vector<int>, kArticulations> notes;   // per sound, up to kAlternates notes
    std::vector<KitSample> unmatched;                     // samples whose name says nothing we know
    int matched = 0;
};
KitMatch matchSamples (int instrument, const std::vector<KitSample>&);

/** A kit file: every instrument that has a note, with "others": "silent" (the rest plays nothing). */
juce::var kitToJson (const KitNotes&, const juce::String& name);
/** Reads a kit file into `kit`. With "others": "silent" the instruments it doesn't name play nothing,
    else they keep their notes. False with `error` set if it isn't one. */
bool kitFromJson (const juce::var&, KitNotes& kit, juce::String& error);
/** General MIDI: the notes every kit starts from. */
KitNotes generalMidiKit();
} // namespace sp::karvan
