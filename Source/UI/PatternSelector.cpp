#include "PatternSelector.h"

namespace sp::ui
{
PatternSelector::PatternSelector (std::atomic<int>& sel, std::atomic<int>& pend, std::atomic<bool>& mute,
                                  std::function<void (int)> requestPattern, juce::Colour patternColour, juce::Colour bankColour)
    : selected (sel), pending (pend), muted (mute), request (std::move (requestPattern))
{
    auto changed = [this] { refresh (blinkState); if (onChange) onChange(); };

    for (int i = 0; i < kBanks; ++i)
    {
        bankBtns[i].setButtonText ("Bank " + juce::String::charToString ((juce::juce_wchar) ('A' + i)));
        bankBtns[i].setColour (juce::TextButton::buttonOnColourId, bankColour);
        bankBtns[i].onClick = [this, i, changed] { bank = i; changed(); };
        addAndMakeVisible (bankBtns[i]);
    }
    for (int i = 0; i < kPerBank; ++i)
    {
        patternBtns[i].setButtonText (juce::String (i + 1));
        patternBtns[i].setColour (juce::TextButton::buttonOnColourId, patternColour);
        patternBtns[i].onClick = [this, i, changed] { request (bank * kPerBank + i); changed(); };
        addAndMakeVisible (patternBtns[i]);
    }
    enableBtn.setColour (juce::TextButton::buttonOnColourId, patternColour);
    enableBtn.setTooltip ("Pattern on/off. Off: silent from now on, the sequencer keeps counting");
    enableBtn.onClick = [this, changed] { muted = ! muted.load(); changed(); };
    addAndMakeVisible (enableBtn);

    bank = juce::jlimit (0, kBanks - 1, selected.load() / kPerBank);
    refresh (0);
}

void PatternSelector::refresh (int blink)
{
    blinkState = blink;
    const int p = selected.load();
    const int waiting = pending.load();
    for (int i = 0; i < kBanks; ++i)
        bankBtns[i].setToggleState (i == bank, juce::dontSendNotification);
    for (int i = 0; i < kPerBank; ++i)
    {
        const int idx = bank * kPerBank + i;
        const bool isPending = idx == waiting && (blink / 8) % 2 == 0;
        patternBtns[i].setToggleState (idx == p || isPending, juce::dontSendNotification);
    }
    const bool on = ! muted.load();
    enableBtn.setToggleState (on, juce::dontSendNotification);
    enableBtn.setButtonText (on ? "Pattern on" : "Pattern off");
}

void PatternSelector::resized()
{
    // Banks, patterns and the on / off button: three rows, each on one line.
    for (int i = 0; i < kBanks; ++i)
        bankBtns[i].setBounds (i * 54, 0, 51, 22);
    for (int i = 0; i < kPerBank; ++i)
        patternBtns[i].setBounds (i * 27, 28, 24, 32);
    enableBtn.setBounds (0, 68, innerWidth, 26);
}
} // namespace sp::ui
