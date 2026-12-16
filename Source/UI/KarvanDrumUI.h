#pragma once
#include "DeviceComponent.h"
#include "MelodySequencerUI.h"     // FileDragArea
#include "PatternSelector.h"
#include "KarvanLook.h"
#include "../KarvanDrum.h"

namespace sp::ui
{
/** Draws one stroke: where on the drum it is played and how strong. */
void paintKarvanStroke (juce::Graphics&, juce::Rectangle<float>, char stroke, juce::Colour);

/** The colour of each part of the ensemble. */
juce::Colour partColour (int part);

//==============================================================================
/** The ensemble: one lane per part, one cell per step over all cycles. Paints the stroke picked
    below; Shift = ghost, Alt / right-drag = rest. Clicking a lane selects it. */
class EnsembleGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    EnsembleGrid (SuperPatternProcessor& p, KarvanDrum& d) : proc (p), seq (d) {}
    char brush = 'D';
    int  lane = 0;
    std::function<void()> onChange, onLaneChange;

    static constexpr int headerHeight = 13;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    karvan::Pattern& pattern() const { return seq.patterns[(size_t) seq.selectedPattern.load()]; }
    int total() const;
    juce::Rectangle<float> cell (int part, int step) const;
    void edit (const juce::MouseEvent&, bool first);

    SuperPatternProcessor& proc;
    KarvanDrum& seq;
    bool erasing = false;
    int lastStep = -1;
};

/** A key of the stroke palette: the stroke, its letter and what the selected instrument calls it. */
class KarvanBrushButton : public juce::Button
{
public:
    explicit KarvanBrushButton (char s) : juce::Button (juce::String::charToString ((juce::juce_wchar) s)), stroke (s) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
    const char stroke;
    juce::String soundName;
    juce::Colour colour = col::karvanDrum;
};

//==============================================================================
class KarvanDrumBody : public DeviceBody
{
public:
    KarvanDrumBody (SuperPatternProcessor&, KarvanDrum&);
    ~KarvanDrumBody() override;

    int  getBodyHeight() const override { return 600; }
    void refresh (int blink) override;
    void paintSummary (juce::Graphics&, juce::Rectangle<int>) override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    karvan::Pattern& pattern() const { return seq.patterns[(size_t) seq.selectedPattern.load()]; }
    int  selected() const { return seq.selectedPattern.load(); }
    void showEditMenu();
    void showSounds (const juce::String& status = {});
    void importKit();
    void loadKit();
    void saveKit();
    void pickBrush (char);
    void updatePalette();
    juce::String fileName (int p) const;
    void paintBackdrop();

    KarvanLookAndFeel lookAndFeel { col::karvanDrum };   // first: the children are gone before it
    SuperPatternProcessor& proc;
    KarvanDrum& seq;

    PatternSelector patternSelector;

    // REGION and STYLE
    KarvanStyleBrowser browser;

    // FEEL
    juce::Slider velKnob, accentKnob, ornKnob, swingKnob, humanKnob, rollKnob;
    juce::Label velLbl, accentLbl, ornLbl, swingLbl, humanLbl, rollLbl;

    // TOOLS
    juce::TextButton generateBtn { "Generate" }, varyBtn { "Vary" }, editBtn { "Edit..." },
                     soundsBtn { "Sounds..." }, exportBtn { "Save .mid" };
    FileDragArea dragArea;


    // ARRANGEMENT
    juce::TextButton sectionBtns[karvan::kNumSections];
    juce::TextButton cycleBtns[3];
    juce::Slider complexitySlider;
    juce::TextButton fullBtn { "Full" }, drumsBtn { "Drums" }, percBtn { "Percussion" };

    // ENSEMBLE
    juce::TextButton partBtns[karvan::kParts];
    juce::ComboBox instrumentBoxes[karvan::kParts];
    juce::Slider levelKnobs[karvan::kParts];
    EnsembleGrid grid;
    juce::TextButton softBtn { "Ghost" };
    std::vector<std::unique_ptr<KarvanBrushButton>> palette;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::Component::SafePointer<juce::CallOutBox> soundsBox;
    juce::Random rng;
    int blinkState = 0;
    std::vector<inset::Box> boxes;
    juce::Rectangle<int> paletteGutter;
    juce::Image backdrop;
};
} // namespace sp::ui
