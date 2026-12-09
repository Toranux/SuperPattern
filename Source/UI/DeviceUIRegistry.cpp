#include "DeviceComponent.h"
#include "DrumSequencerUI.h"
#include "MelodySequencerUI.h"
#include "MonoSequencerUI.h"

namespace sp::ui
{
// Register the panel of each device type here (engine side: DeviceRegistry.cpp).
std::unique_ptr<DeviceBody> createBodyFor (SuperPatternProcessor& proc, Device& device)
{
    if (auto* drum = dynamic_cast<DrumSequencer*> (&device))
        return std::make_unique<DrumSequencerBody> (proc, *drum);
    if (auto* mel = dynamic_cast<MelodySequencer*> (&device))
        return std::make_unique<MelodySequencerBody> (proc, *mel);
    if (auto* mono = dynamic_cast<MonoSequencer*> (&device))
        return std::make_unique<MonoSequencerBody> (proc, *mono);

    return nullptr;
}
} // namespace sp::ui
