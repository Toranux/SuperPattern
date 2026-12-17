#pragma once
#include "DeviceComponent.h"
#include "MelodySequencerUI.h"     // FileDragArea
#include "PatternSelector.h"
#include "../ChordSequencer.h"

namespace sp::ui
{
/** A 1960s console: bakelite knobs with a chrome skirt, ebony keys that light up like a lamp. */
class VintageLookAndFeel : public LookAndFeel
{
public:
    VintageLookAndFeel();
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
};

/** Draws one stroke of a rhythm: where in the chord it plays, its direction and its letter. */
void paintStroke (juce::Graphics&, juce::Rectangle<float>, char stroke, juce::Colour, bool withLetter = true);

/** One chord per bar. Drag up / down = another chord, click = menu (chord and chord type). */
class ChordStrip : public juce::Component, public juce::SettableTooltipClient
{
public:
    ChordStrip (SuperPatternProcessor& p, ChordSequencer& d) : proc (p), seq (d) {}
    std::function<void()> onChange;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    chord::Pattern& pattern() const { return seq.patterns[(size_t) seq.selectedPattern.load()]; }
    int  bars() const { return juce::jlimit (1, chord::kMaxBars, pattern().bars.load()); }
    int  barAt (float x) const;
    juce::Rectangle<float> blockBounds (int bar) const;
    void preview (int bar);
    void showMenu (int bar);
    void changed();

    SuperPatternProcessor& proc;
    ChordSequencer& seq;
    int dragBar = -1, startDegree = 0;
    bool moved = false;
};

/** The rhythm, one cell per step. Paints with the stroke picked below it;
    Shift = soft, Alt / right-drag = rest. */
class StrokeLane : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StrokeLane (ChordSequencer& d) : seq (d) {}
    char brush = 'D';
    std::function<void()> onChange;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    chord::Pattern& pattern() const { return seq.patterns[(size_t) seq.selectedPattern.load()]; }
    juce::Rectangle<float> cell (int step) const;
    void edit (const juce::MouseEvent&);

    ChordSequencer& seq;
    bool erasing = false;
};

/** A button of the stroke palette. */
class StrokeButton : public juce::Button
{
public:
    explicit StrokeButton (char s) : juce::Button (juce::String::charToString ((juce::juce_wchar) s)), stroke (s) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
    const char stroke;
};

/** What the pattern plays, read only: time across (the bars line up with the chords above), pitch up. */
class NoteView : public juce::Component
{
public:
    NoteView (SuperPatternProcessor& p, ChordSequencer& d) : proc (p), seq (d) {}
    void paint (juce::Graphics&) override;

private:
    /** Works the notes out again when the pattern or a setting changed (it is drawn 30 times a second). */
    void update();

    struct Shown { double start, length; int pitch, velocity; };
    SuperPatternProcessor& proc;
    ChordSequencer& seq;
    std::vector<Shown> notes;
    int lowest = 48, highest = 72;
    double total = 16.0;
    juce::String signature;
};

//==============================================================================
class ChordSequencerBody : public DeviceBody
{
public:
    ChordSequencerBody (SuperPatternProcessor&, ChordSequencer&);
    ~ChordSequencerBody() override;

    int  getBodyHeight() const override { return 500; }
    void refresh (int blink) override;
    void paintSummary (juce::Graphics&, juce::Rectangle<int>) override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    chord::Pattern& pattern() const { return seq.patterns[(size_t) seq.selectedPattern.load()]; }
    void showEditMenu();
    void repaintViews();
    void pickBrush (char);
    juce::String patternName (int p) const;
    juce::String fileName (int p) const;

    VintageLookAndFeel lookAndFeel;   // first: the children are gone before it
    SuperPatternProcessor& proc;
    ChordSequencer& seq;

    // PATTERN
    PatternSelector patternSelector;

    // INSTRUMENT
    juce::TextButton instrumentBtns[chord::kNumInstruments];

    // TONALITY
    juce::ComboBox keyBox, modeBox;
    juce::Slider octaveSlider;
    juce::Label keyLbl, octLbl;

    // FEEL
    juce::Slider velKnob, gateKnob, strumKnob, swingKnob, humanKnob;
    juce::Label velLbl, gateLbl, strumLbl, swingLbl, humanLbl;

    // TOOLS
    juce::TextButton autoBtn { "Auto" }, harmonyBtn { "New chords" }, varyBtn { "Vary" },
                     editBtn { "Edit..." }, exportBtn { "Save .mid" };
    FileDragArea dragArea;

    // STYLE
    juce::TextButton categoryBtns[chord::kMaxCategories];
    std::vector<std::unique_ptr<juce::TextButton>> styleBtns;   // the styles of the shown category
    juce::Label styleInfo;
    int category = 0;
    int shownStyles = -1;    // instrument * kMaxCategories + category the style buttons were made for

    // HARMONY & RHYTHM
    juce::TextButton barBtns[4];
    ChordStrip strip;
    NoteView noteView;
    StrokeLane lane;
    juce::ComboBox resolutionBox;
    juce::Slider lengthSlider;
    juce::TextButton ringBtn { "Let ring" }, softBtn { "Soft" };
    std::vector<std::unique_ptr<StrokeButton>> palette;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::Random rng;
    int blinkState = 0;
    std::vector<inset::Box> boxes;
    juce::Rectangle<int> stripGutter, notesGutter;
};
} // namespace sp::ui
