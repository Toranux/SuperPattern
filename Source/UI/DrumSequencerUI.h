#pragma once
#include "DeviceComponent.h"
#include "../DrumSequencer.h"

namespace sp::ui
{
class StepGrid : public juce::Component
{
public:
    explicit StepGrid (DrumSequencer& d) : seq (d) {}

    int lane = 0, page = 0;
    uint8_t dynamic = drum::Medium;
    bool flamMode = false;
    bool tieMode = false;     // click + drag draws one long note (also Cmd/Ctrl + drag)

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    drum::Step& stepAt (int cell) const;
    drum::Pattern& pattern() const { return seq.patterns[(size_t) seq.selectedPattern.load()]; }
    drum::Step& step (int s) const { return pattern().steps[(size_t) lane][(size_t) s]; }
    int  headOf (int s) const;     // first step of the note that covers s, or -1
    void eraseNote (int head);     // removes a note and its tied steps
    juce::Rectangle<float> cellBounds (int i) const;
    juce::Rectangle<float> ledBounds (int i) const;
    int  hit (juce::Point<float> p, bool& onLed) const;
    void apply (int cell);

    DrumSequencer& seq;
    enum class Paint { None, Set, Erase, FlamOn, FlamOff, Tie } paintMode = Paint::None;
    int tieAnchor = -1, tieEnd = -1;
    uint8_t paintLevel = drum::Medium;
    int lastCell = -1;
};

class MidiDragArea : public juce::Component
{
public:
    MidiDragArea (SuperPatternProcessor& p, DrumSequencer& d) : proc (p), seq (d) {}
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
private:
    SuperPatternProcessor& proc;
    DrumSequencer& seq;
    bool dragging = false;
};

//==============================================================================
class DrumSequencerBody : public DeviceBody
{
public:
    DrumSequencerBody (SuperPatternProcessor&, DrumSequencer&);

    int  getBodyHeight() const override { return 320; }
    void refresh (int blink) override;
    void paintSummary (juce::Graphics&, juce::Rectangle<int>) override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void selectLane (int l);
    void showEditMenu();
    juce::String patternName (int p) const;
    juce::String fileName (int p) const;

    SuperPatternProcessor& proc;
    DrumSequencer& seq;

    juce::TextButton muteBtn { "Pattern" };
    juce::TextButton patternBtns[drum::kPerBank];
    juce::TextButton bankBtns[drum::kBanks];
    int bank = 0;

    juce::Slider stepsSlider;
    juce::ComboBox resolutionBox;
    juce::TextButton shuffleBtn { "Shuffle" };
    juce::TextButton pageBtns[4];
    juce::TextButton dynBtns[3];
    juce::TextButton flamBtn { "Flam" };
    juce::TextButton tieBtn { "Tie" };
    juce::Slider flamKnob, shuffleKnob, gateKnob;
    juce::Slider velSoft, velMed, velHard;
    juce::Label flamLbl, shuffleLbl, gateLbl, stepsLbl, resLbl, editLbl, dynLbl, velLbl, patLbl;

    juce::TextButton laneBtns[drum::kLanes];
    juce::Slider noteSlider;
    juce::Label noteLbl, selectLbl;

    StepGrid grid;
    juce::TextButton editBtn { "Edit..." }, exportBtn { "Save .mid" };
    MidiDragArea dragArea;
    std::unique_ptr<juce::FileChooser> chooser;
    int blinkState = 0;
    std::vector<inset::Box> boxes;
};
} // namespace sp::ui
