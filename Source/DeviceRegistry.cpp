#include "Device.h"
#include "DrumSequencer.h"
#include "MelodySequencer.h"
#include "MonoSequencer.h"
#include "ChordSequencer.h"
#include "KarvanDrum.h"
#include "KarvanMelody.h"

namespace sp
{
// Register new device types here (and their panel in UI/DeviceUIRegistry.cpp).
const std::vector<DeviceType>& getDeviceTypes()
{
    static const std::vector<DeviceType> types {
        { DrumSequencer::typeID, "Drum Pattern Sequencer", "Pattern",
          [] { return std::make_unique<DrumSequencer>(); } },
        { MelodySequencer::typeID, "Melody Pattern Sequencer", "Melody",
          [] { return std::make_unique<MelodySequencer>(); } },
        { MonoSequencer::typeID, "Mono Pattern Sequencer", "Mono",
          [] { return std::make_unique<MonoSequencer>(); } },
        { ChordSequencer::typeID, "Chord Pattern Sequencer", "Chords",
          [] { return std::make_unique<ChordSequencer>(); } },
        { KarvanDrum::typeID, "Karvan Drum", "Karvan Drum",
          [] { return std::make_unique<KarvanDrum>(); } },
        { KarvanMelody::typeID, "Karvan Melody", "Karvan Melody",
          [] { return std::make_unique<KarvanMelody>(); } },
    };
    return types;
}

const DeviceType* findDeviceType (const juce::String& id)
{
    for (auto& t : getDeviceTypes())
        if (t.id == id)
            return &t;
    return nullptr;
}
} // namespace sp
