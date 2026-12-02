#pragma once
#include "DeviceComponent.h"
#include "../MelodySequencer.h"

namespace sp::ui
{
/** Circle of steps. Rhythm: drag up/down = number of hits, sideways = rotate.
    Ties: drag up/down = number of ties, sideways = move them along the hits. */
class RhythmRing : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class Kind { Rhythm, Ties };
    RhythmRing (MelodySequencer& d, Kind k) : seq (d), kind (k) {}

    std::function<void()> onChange;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    melody::Pattern& pattern() const { return seq.patterns[(size_t) seq.selectedPattern.load()]; }
    void setCount (int);
    void setRotation (int);

    MelodySequencer& seq;
    Kind kind;
    int startCount = 0, startRotation = 0;
    float wheelAccum = 0;
};

/** One chord per bar. Drag up/down = other chord, drag onto another bar = swap, click = menu. */
class HarmonyStrip : public juce::Component
{
public:
    HarmonyStrip (SuperPatternProcessor& p, MelodySequencer& d) : proc (p), seq (d) {}

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    melody::Pattern& pattern() const { return seq.patterns[(size_t) seq.selectedPattern.load()]; }
    int  barAt (float x) const;
    juce::Rectangle<float> blockBounds (int bar) const;
    void preview (int degree);

    SuperPatternProcessor& proc;
    MelodySequencer& seq;
    int dragBar = -1, dropBar = -1, startDegree = 0;
    bool moved = false, vertical = false;
};

/** The melody: x = time over the loop, y = pitch. Drag to draw, Alt/right drag to erase (rest). */
class PitchPad : public juce::Component, public juce::SettableTooltipClient
{
public:
    PitchPad (SuperPatternProcessor& p, MelodySequencer& d) : proc (p), seq (d) {}

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    melody::Pattern& pattern() const { return seq.patterns[(size_t) seq.selectedPattern.load()]; }
    juce::Rectangle<float> grid() const;
    void drawTo (juce::Point<float>, bool erase);

    SuperPatternProcessor& proc;
    MelodySequencer& seq;
    int lastStep = -1;
    float lastValue = 0;
    int lastPreview = -1;
};

class FileDragArea : public juce::Component
{
public:
    explicit FileDragArea (std::function<juce::File()> make) : makeFile (std::move (make)) {}
    juce::Colour colour = col::melody;   // border, in the device's colour
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
private:
    std::function<juce::File()> makeFile;
    bool dragging = false;
};

//==============================================================================
class MelodySequencerBody : public DeviceBody
{
public:
    MelodySequencerBody (SuperPatternProcessor&, MelodySequencer&);

    int  getBodyHeight() const override { return 392; }
    void refresh (int blink) override;
    void paintSummary (juce::Graphics&, juce::Rectangle<int>) override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    melody::Pattern& pattern() const { return seq.patterns[(size_t) seq.selectedPattern.load()]; }
    void showEditMenu();
    juce::String patternName (int p) const;
    juce::String fileName (int p) const;

    SuperPatternProcessor& proc;
    MelodySequencer& seq;

    juce::TextButton muteBtn { "Pattern" };
    juce::TextButton patternBtns[melody::kPerBank];
    juce::TextButton bankBtns[melody::kBanks];
    juce::Label patLbl;
    int bank = 0;

    RhythmRing rhythmRing, tiesRing;
    juce::Label rhythmLbl, tiesLbl;

    juce::TextButton barBtns[4], ringBtns[2];
    juce::ComboBox resolutionBox;
    juce::Label loopLbl, ringLbl, resLbl;

    juce::ComboBox keyBox;
    juce::Slider octaveSlider;
    juce::TextButton modeBtns[melody::kNumModes + 1];
    juce::Label tonalityLbl, keyLbl, octLbl;

    juce::TextButton arpBtns[melody::kMaxArp];
    juce::ComboBox arpModeBox, harmonyBox;
    juce::Label arpLbl, harmonyLbl;

    HarmonyStrip harmony;
    PitchPad pad;
    juce::Label harmonyRowLbl;
    juce::Slider glideSlider, bendSlider;
    juce::Label glideLbl, bendLbl;
    juce::TextButton newHarmonyBtn { "New harmony" }, newMelodyBtn { "New melody" };

    juce::Slider gateSlider, velSlider, accentSlider, swingSlider;
    juce::Label gateLbl, velLbl, accentLbl, swingLbl;

    juce::TextButton editBtn { "Edit..." }, exportBtn { "Save .mid" };
    FileDragArea dragArea;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Random rng;
    int blinkState = 0;
    std::vector<inset::Box> boxes;
};
} // namespace sp::ui
