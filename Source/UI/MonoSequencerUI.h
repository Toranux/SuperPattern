#pragma once
#include "DeviceComponent.h"
#include "MelodySequencerUI.h"     // FileDragArea
#include "../MonoSequencer.h"

namespace sp::ui
{
/** Base of the lanes of the Mono sequencer: a label gutter on the left, then one column per step.
    All lanes use the same gutter so their columns line up. */
class MonoLane : public juce::Component, public juce::SettableTooltipClient
{
public:
    MonoLane (SuperPatternProcessor& p, MonoSequencer& d) : proc (p), seq (d) {}
    static constexpr int gutter = 44;

    std::function<void()> onChange;

protected:
    mono::Pattern& pattern() const { return seq.patterns[(size_t) seq.selectedPattern.load()]; }
    juce::Rectangle<float> grid() const { return getLocalBounds().toFloat().withTrimmedLeft ((float) gutter); }
    float colWidth() const { return grid().getWidth() / (float) mono::kMaxSteps; }
    int   stepAt (float x) const { return juce::jlimit (0, mono::kMaxSteps - 1, (int) ((x - grid().getX()) / colWidth())); }
    juce::Rectangle<float> column (int step) const;
    /** Column shading, the steps past the pattern length dimmed and the playing step lit. */
    void paintColumns (juce::Graphics&, int length) const;
    void paintPlayhead (juce::Graphics&) const;
    void changed();

    SuperPatternProcessor& proc;
    MonoSequencer& seq;
};

/** One octave of notes, the octave picked with the buttons next to it.
    Drag to set notes (a silent step gets a note), Alt / right-drag silences, Shift adds ties. */
class NoteLane : public MonoLane
{
public:
    using MonoLane::MonoLane;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    int baseNote() const { return mono::kLowestC + 12 * juce::jlimit (0, mono::kOctaves - 1, seq.viewOctave.load()); }
    void edit (const juce::MouseEvent&);
    bool erasing = false;
    int lastPreview = -1;
};

/** Ties between steps. Click toggles, dragging paints the same state. */
class TieLane : public MonoLane
{
public:
    using MonoLane::MonoLane;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    bool paintValue = true;
};

/** Bars per step: the velocity (gate) or the curve. Drag to draw, Alt / right-drag clears. */
class ValueLane : public MonoLane
{
public:
    enum class Kind { Gate, Curve };
    ValueLane (SuperPatternProcessor& p, MonoSequencer& d, Kind k) : MonoLane (p, d), kind (k) {}

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    void edit (juce::Point<float>, bool erase, bool shift);
    Kind kind;
    int lastStep = -1;
    float lastValue = 0;
};

//==============================================================================
class MonoSequencerBody : public DeviceBody
{
public:
    MonoSequencerBody (SuperPatternProcessor&, MonoSequencer&);

    int  getBodyHeight() const override { return 470; }
    void refresh (int blink) override;
    void paintSummary (juce::Graphics&, juce::Rectangle<int>) override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    mono::Pattern& pattern() const { return seq.patterns[(size_t) seq.selectedPattern.load()]; }
    void showEditMenu();
    void repaintLanes();
    juce::String patternName (int p) const;
    juce::String fileName (int p) const;

    SuperPatternProcessor& proc;
    MonoSequencer& seq;

    // PATTERN
    juce::TextButton bankBtns[mono::kBanks], patternBtns[mono::kPerBank];
    juce::TextButton enableBtn { "Playing" };
    int bank = 0;

    // STEPS
    juce::Slider lengthSlider;
    juce::TextButton quickLen[4];

    // PLAYBACK
    juce::ComboBox resolutionBox, directionBox;
    juce::TextButton shuffleBtn { "Shuffle" };
    juce::Label resLbl, dirLbl;

    // FEEL
    juce::Slider gateSlider, swingSlider;
    juce::Label gateLbl, swingLbl;

    // SCALE
    juce::ComboBox keyBox, scaleBox;
    juce::Slider transposeSlider;
    juce::Label keyLbl, transposeLbl;

    // CURVE
    juce::ComboBox destBox;
    juce::Slider ccSlider;
    juce::TextButton uniBtn { "Uni" }, biBtn { "Bi" }, smoothBtn { "Smooth" };

    // TOOLS
    juce::TextButton randomBtn { "Random" }, alterBtn { "Alter" }, editBtn { "Edit..." }, exportBtn { "Save .mid" };
    FileDragArea dragArea;

    // Lanes
    NoteLane notes;
    TieLane ties;
    ValueLane gates, curve;
    juce::TextButton octaveBtns[mono::kOctaves];

    std::unique_ptr<juce::FileChooser> chooser;
    juce::Random rng;
    int blinkState = 0;
    std::vector<inset::Box> boxes;
};
} // namespace sp::ui
