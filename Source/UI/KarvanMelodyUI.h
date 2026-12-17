#pragma once
#include "DeviceComponent.h"
#include "MelodySequencerUI.h"     // FileDragArea
#include "PatternSelector.h"
#include "KarvanLook.h"
#include "../KarvanMelody.h"

namespace sp::ui
{
/** The four parts of Karvan Melody, one lane each: time across, scale degrees up (the tonic rows
    are lit). Paints with the tool picked below: a note (drag right to hold it, up / down for
    another degree), a chord, a hold, a rest or an ornament. Shift = soft. Alt / right-drag = rest. */
class MelodyLanes : public juce::Component, public juce::SettableTooltipClient
{
public:
    MelodyLanes (SuperPatternProcessor& p, KarvanMelody& d) : proc (p), seq (d) {}
    char tool = 'N';           // N note, C chord, - hold, . rest, or an ornament letter (. = plain via 'p')
    bool soft = false;
    int  lane = 0;
    std::function<void()> onChange, onLaneChange;

    static constexpr int headerHeight = 13;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

    static juce::Colour partColour (int part);

private:
    karvan::mel::Pattern& pattern() const { return seq.patterns[(size_t) seq.selectedPattern.load()]; }
    int total() const;
    juce::Rectangle<float> laneBounds (int part) const;
    juce::Range<int> degreeRange (const karvan::mel::PatternData&, int part) const;
    int  stepAt (float x) const;
    int  degreeAt (int part, float y) const;
    float yOf (int part, int degree, juce::Range<int> range) const;
    void preview (int part, int degree, bool quiet);

    SuperPatternProcessor& proc;
    KarvanMelody& seq;
    bool erasing = false;
    int startStep = -1, lastStep = -1;
    juce::Range<int> dragRange;
};

/** A key of the tool palette. */
class MelodyToolButton : public juce::TextButton
{
public:
    MelodyToolButton (char t, const juce::String& name) : juce::TextButton (name), tool (t) {}
    const char tool;
};

//==============================================================================
class KarvanMelodyBody : public DeviceBody
{
public:
    KarvanMelodyBody (SuperPatternProcessor&, KarvanMelody&);
    ~KarvanMelodyBody() override;

    int  getBodyHeight() const override { return 640; }
    void refresh (int blink) override;
    void paintSummary (juce::Graphics&, juce::Rectangle<int>) override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    karvan::mel::Pattern& pattern() const { return seq.patterns[(size_t) seq.selectedPattern.load()]; }
    int  selected() const { return seq.selectedPattern.load(); }
    void showEditMenu();
    void showOutput();
    void pickTool (char);
    void fillInstruments();
    juce::String fileName (int p) const;

    KarvanLookAndFeel lookAndFeel { col::karvanMelody };   // first: the children are gone before it
    SuperPatternProcessor& proc;
    KarvanMelody& seq;

    PatternSelector patternSelector;
    KarvanStyleBrowser browser;

    // FEEL
    juce::Slider velKnob, ornKnob, swingKnob, humanKnob, gateKnob, speedKnob;
    juce::Label velLbl, ornLbl, swingLbl, humanLbl, gateLbl, speedLbl;

    // TOOLS
    juce::TextButton generateBtn { "Generate" }, varyBtn { "Vary" }, editBtn { "Edit..." },
                     outputBtn { "Output..." }, exportBtn { "Save .mid" };
    FileDragArea dragArea;

    // ARRANGEMENT and TONALITY
    juce::TextButton sectionBtns[karvan::kNumSections];
    juce::TextButton cycleBtns[3];
    juce::Slider complexitySlider;
    juce::ComboBox modeBox, keyBox;
    juce::Slider octaveSlider;

    // ENSEMBLE
    juce::TextButton partBtns[karvan::mel::kParts];
    juce::ComboBox instrumentBoxes[karvan::mel::kParts];
    juce::Slider levelKnobs[karvan::mel::kParts];
    MelodyLanes lanes;
    juce::TextButton softBtn { "Soft" };
    std::vector<std::unique_ptr<MelodyToolButton>> palette;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::Random rng;
    int blinkState = 0;
    std::vector<inset::Box> boxes;
    juce::Rectangle<int> scaleArea;
    juce::Image backdrop;
};
} // namespace sp::ui
