#pragma once
#include "Theme.h"
#include <atomic>

namespace sp::ui
{
/** The PATTERN box content shared by every device: Bank A-D on top, patterns 1-8 in one row,
    and the Pattern on / off button. Only the colours differ between devices. */
class PatternSelector : public juce::Component
{
public:
    static constexpr int kBanks = 4, kPerBank = 8;
    static constexpr int innerWidth = 213;    // width of the controls inside the inset box

    PatternSelector (std::atomic<int>& selected, std::atomic<int>& pending, std::atomic<bool>& muted,
                     std::function<void (int)> requestPattern, juce::Colour patternColour, juce::Colour bankColour);

    /** Called after a click (so the device can refresh the rest of its panel). */
    std::function<void()> onChange;

    /** Updates the buttons; the waiting pattern blinks with `blink`. */
    void refresh (int blink);
    void resized() override;

private:
    std::atomic<int>& selected;
    std::atomic<int>& pending;
    std::atomic<bool>& muted;
    std::function<void (int)> request;

    juce::TextButton bankBtns[kBanks], patternBtns[kPerBank], enableBtn;
    int bank = 0;
    int blinkState = 0;
};
} // namespace sp::ui
