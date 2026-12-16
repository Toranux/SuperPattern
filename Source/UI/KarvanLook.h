#pragma once
#include "Theme.h"
#include "../KarvanCommon.h"

namespace sp::ui
{
/** The look of the Karvan family (Karvan Drum, Karvan Melody): calm Persian night tones,
    keys glazed in the device's accent, rosette knobs, and a faint naghsh-o-negar ornament
    (eslimi scrolls and khatai flowers) behind the boxes. Only the accent differs per device. */
class KarvanLookAndFeel : public LookAndFeel
{
public:
    explicit KarvanLookAndFeel (juce::Colour accent);
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;

    const juce::Colour accent;
};

/** The region, group and style buttons of the Karvan devices. Region buttons go in one box,
    the groups and styles of the shown region (and a few lines about the chosen style) in another.
    Clicking a region only shows it; clicking a style picks it. */
class KarvanStyleBrowser
{
public:
    KarvanStyleBrowser (juce::Component& owner, juce::Colour accent, std::function<void (int style)> onPick);

    /** The text shown next to the styles for the chosen style. */
    std::function<juce::String (int style)> describe;

    /** Lights the chosen style; when another pattern was picked it shows that style's region. */
    void show (int style, int pattern);
    void layoutRegions (juce::Rectangle<int>);
    void layoutStyles (juce::Rectangle<int>);

private:
    void rebuild();

    juce::Component& owner;
    const juce::Colour accent;
    std::function<void (int)> pick;
    std::vector<std::unique_ptr<juce::TextButton>> regionBtns, groupBtns, styleBtns;
    juce::Label info;
    int region = 0, group = 0, builtFor = -1, lastPattern = -1, style = 0;
    juce::Rectangle<int> stylesArea;
};

namespace karvanlook
{
    /** A boteh (paisley): the teardrop with a curled tip of Persian textiles. */
    juce::Path boteh (juce::Rectangle<float>);

    /** A box of the panel: a calm, slightly see-through plate with an old-gold edge and a boteh before the title. */
    void paintBox (juce::Graphics&, const inset::Box&, juce::Colour accent);

    /** The whole panel behind the boxes: ink, a faint naghsh-o-negar ornament and a thin gilded frame. */
    juce::Image makeBackdrop (int width, int height, juce::Colour accent);
}
} // namespace sp::ui
