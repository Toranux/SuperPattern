#pragma once
#include "Device.h"

namespace sp::songexport
{
/** What an export plays: the song from bar 1 to its end. A loop that plays forever is
    exported once; the end is the end marker when it is on, otherwise the song end. */
struct Settings
{
    timeline::Song song;
    double bpm = 120.0;
    int tsNum = 4, tsDen = 4;
};

/** The song settings an export uses for `song` (finite loop, an end). */
timeline::Song exportSong (timeline::Song song);

/** Length of the export in beats (loop passes included). */
double lengthBeats (const timeline::Song&);

/** The device's MIDI over the whole song, in beats (timestamps are quarter notes).
    The device is copied first, so playback isn't disturbed. Message thread. */
juce::MidiMessageSequence renderDevice (const Device&, const Settings&);

/** One file with a track per device (format 1). Returns false if it can't be written. */
bool writeOneFile (const std::vector<const Device*>&, const Settings&, const juce::File&);

/** One file per device in `folder`, named after the device ("Drums.mid"). Existing files
    with those names are replaced. Returns the files written. */
juce::Array<juce::File> writeSeparateFiles (const std::vector<const Device*>&, const Settings&, const juce::File& folder);
} // namespace sp::songexport
