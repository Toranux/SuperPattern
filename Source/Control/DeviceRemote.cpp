// Remote control of the settings every device has (see Control/Remote.h).
#include "../Device.h"

namespace sp
{
control::FieldList Device::settingsFields()
{
    control::FieldList f;
    f.addReadOnly ("type", [this] { return juce::var (typeId); }, "string", "Device type")
     .addText ("name", name, "Name shown in the rack")
     .addInt ("channel", channel, 1, 16, "MIDI channel this device sends on")
     .addBool ("bypass", bypass, "Completely off: no notes, nothing")
     .addBool ("running", running, "RUN: play on its own while the transport is stopped (starts at its first step)")
     .addBool ("collapsed", collapsed, "Collapsed to one line in the rack (view only)")
     .addReadOnly ("playing", [this] { return juce::var (isPlaying.load()); }, "boolean", "The device is making MIDI right now");
    return f;
}
} // namespace sp
