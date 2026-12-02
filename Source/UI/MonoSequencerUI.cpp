#include "MonoSequencerUI.h"
#include "../MelodySequencer.h"   // scale names

namespace sp::ui
{
using namespace mono;

static PatternData monoClipboard;          // shared by all mono sequencers
static bool monoClipboardValid = false;

static bool isBlackKey (int pitch)
{
    const int pc = pitch % 12;
    return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
}

//==============================================================================
// MonoLane
juce::Rectangle<float> MonoLane::column (int step) const
{
    const auto g = grid();
    const float w = colWidth();
    return { g.getX() + (float) step * w, g.getY(), w, g.getHeight() };
}

void MonoLane::paintColumns (juce::Graphics& g, int) const
{
    // Every second group of four steps a little lighter, a line on each beat of 1/16.
    for (int i = 0; i < kMaxSteps; ++i)
    {
        const auto c = column (i);
        if ((i / 4) % 2 == 1)
        {
            g.setColour (juce::Colours::white.withAlpha (0.025f));
            g.fillRect (c);
        }
        g.setColour (col::bg.withAlpha (i % 4 == 0 ? 0.9f : 0.45f));
        g.fillRect (c.getX(), c.getY(), 1.0f, c.getHeight());
    }
}

void MonoLane::paintPlayhead (juce::Graphics& g) const
{
    const int length = juce::jlimit (1, kMaxSteps, pattern().length.load());
    const auto g0 = grid();
    const float w = colWidth();
    if (length < kMaxSteps)
    {
        // Steps past the length keep their data but don't play.
        g.setColour (col::bg.withAlpha (0.62f));
        g.fillRect (g0.withTrimmedLeft (w * (float) length));
        g.setColour (col::mono.withAlpha (0.8f));
        g.fillRect (g0.getX() + w * (float) length - 1.0f, g0.getY(), 2.0f, g0.getHeight());
    }
    const int cur = seq.currentStep.load();
    if (cur >= 0 && seq.isPlaying.load())
    {
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.fillRect (column (cur));
    }
}

void MonoLane::changed()
{
    repaint();
    if (onChange) onChange();
}

static void paintGutterTitle (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& text, juce::Colour c)
{
    g.setColour (c);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText (text, area.reduced (4, 0), juce::Justification::centredLeft);
}

//==============================================================================
// NoteLane
void NoteLane::paint (juce::Graphics& g)
{
    const auto d = seq.snapshot (seq.selectedPattern.load());
    const int base = baseNote();
    const auto gr = grid();
    const float rowH = gr.getHeight() / 12.0f;
    const float w = colWidth();
    const bool chromatic = seq.scale.load() == 0;
    const int key = seq.key.load();

    g.setColour (col::bg);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);

    for (int r = 0; r < 12; ++r)
    {
        const int pitch = base + 11 - r;
        const float y = gr.getY() + (float) r * rowH;

        // Gutter: a small vertical keyboard; click a key to hear it.
        const auto keyArea = juce::Rectangle<float> (2.0f, y, (float) gutter - 6.0f, rowH).reduced (0.0f, 0.5f);
        const bool black = isBlackKey (pitch);
        g.setColour (black ? col::bg.brighter (0.08f) : col::text.withAlpha (0.72f));
        g.fillRoundedRectangle (keyArea, 2.0f);
        if (pitch % 12 == 0 || r == 11)
        {
            g.setColour (black ? col::text : col::bg);
            g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
            g.drawText (juce::MidiMessage::getMidiNoteName (pitch, true, true, 3), keyArea.reduced (3.0f, 0.0f),
                        juce::Justification::centredRight);
        }

        // Row: notes outside the scale (or black keys when chromatic) are darker.
        const bool lit = chromatic ? ! black : seq.inScale (pitch);
        g.setColour (lit ? col::panel : col::panel.darker (0.45f));
        g.fillRect (gr.getX(), y, gr.getWidth(), rowH);
        if (! chromatic && (pitch - key) % 12 == 0)
        {
            g.setColour (col::mono.withAlpha (0.07f));
            g.fillRect (gr.getX(), y, gr.getWidth(), rowH);
        }
        g.setColour (col::bg.withAlpha (0.5f));
        g.fillRect (gr.getX(), y + rowH - 0.5f, gr.getWidth(), 0.5f);
    }
    paintColumns (g, d.length);

    g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
    for (int i = 0; i < kMaxSteps; ++i)
    {
        const auto cell = column (i);
        const int pitch = d.note[i];
        const bool on = d.gate[i] > 0;
        const auto colour = col::mono.withAlpha (on ? 0.35f + 0.65f * (float) d.gate[i] / 127.0f : 0.3f);

        if (pitch >= base && pitch < base + 12)
        {
            const float y = gr.getY() + (float) (base + 11 - pitch) * rowH;
            const bool tied = on && d.tie[i];
            auto r = juce::Rectangle<float> (cell.getX() + 2.0f, y + 1.0f,
                                             tied ? w - 1.0f : w - 4.0f, rowH - 2.0f);
            if (on)
            {
                g.setColour (colour);
                g.fillRoundedRectangle (r, 2.5f);
                if (tied)
                {
                    g.setColour (col::monoTie);
                    g.fillRect (r.getX() + 2.0f, r.getBottom() - 2.5f, r.getWidth() - 1.0f, 2.0f);
                }
            }
            else
            {
                g.setColour (colour);
                g.drawRoundedRectangle (r.reduced (0.5f), 2.5f, 1.0f);
            }
        }
        else if (on)
        {
            // Outside this octave: an arrow at the edge, with the note name.
            const bool above = pitch >= base + 12;
            const float cx = cell.getCentreX();
            const float ty = above ? gr.getY() + 3.0f : gr.getBottom() - 3.0f;
            juce::Path tri;
            const float s = 4.0f;
            if (above) tri.addTriangle (cx - s, ty + s, cx + s, ty + s, cx, ty);
            else       tri.addTriangle (cx - s, ty - s, cx + s, ty - s, cx, ty);
            g.setColour (col::mono);
            g.fillPath (tri);
            g.drawText (juce::MidiMessage::getMidiNoteName (pitch, true, true, 3),
                        juce::Rectangle<float> (cell.getX(), above ? ty + s + 1.0f : ty - s - 12.0f, w, 11.0f),
                        juce::Justification::centred);
        }
    }
    paintPlayhead (g);
}

void NoteLane::edit (const juce::MouseEvent& e)
{
    const auto gr = grid();
    const float rowH = gr.getHeight() / 12.0f;
    const int row = juce::jlimit (0, 11, (int) ((e.position.y - gr.getY()) / rowH));
    int pitch = baseNote() + 11 - row;

    if (e.position.x < gr.getX())
    {
        if (e.mouseWasClicked() || e.getDistanceFromDragStart() == 0)
            proc.previewNote (seq.channel.load(), pitch, 90);
        return;
    }

    if (seq.scale.load() != 0)
        pitch = seq.snapToScale (pitch);          // scale lock: only notes of the scale
    const int step = stepAt (e.position.x);
    auto& p = pattern();
    if (erasing)
    {
        p.gate[(size_t) step] = 0;
        p.tie[(size_t) step] = false;
    }
    else
    {
        p.note[(size_t) step] = pitch;
        if (p.gate[(size_t) step].load() == 0)
            p.gate[(size_t) step] = kDefaultGate;
        if (e.mods.isShiftDown())
            p.tie[(size_t) step] = true;
        if (pitch != lastPreview && proc.previewOnNoteChange.load() && ! seq.isPlaying.load())
            proc.previewNote (seq.channel.load(), juce::jlimit (0, 127, pitch + seq.transpose.load()), 90);
        lastPreview = pitch;
    }
    changed();
}

void NoteLane::mouseDown (const juce::MouseEvent& e)
{
    erasing = e.mods.isAltDown() || e.mods.isPopupMenu();
    lastPreview = -1;
    edit (e);
}

void NoteLane::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mouseDownPosition.x >= (float) gutter)
        edit (e);
}

//==============================================================================
// TieLane
void TieLane::paint (juce::Graphics& g)
{
    const auto d = seq.snapshot (seq.selectedPattern.load());
    const float w = colWidth();
    g.setColour (col::bg);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.0f);
    paintGutterTitle (g, getLocalBounds().withWidth (gutter), "TIE", col::monoTie.withAlpha (0.8f));
    paintColumns (g, d.length);

    for (int i = 0; i < kMaxSteps; ++i)
    {
        const auto cell = column (i);
        if (d.tie[i])
        {
            // A pill from this step into the next one. Faded: the step is silent, the tie does nothing.
            const auto pill = juce::Rectangle<float> (cell.getX() + 3.0f, cell.getY() + 3.0f, w, cell.getHeight() - 6.0f);
            g.setColour (col::monoTie.withAlpha (d.gate[i] > 0 ? 1.0f : 0.3f));
            g.fillRoundedRectangle (pill, pill.getHeight() * 0.5f);
        }
        g.setColour (d.tie[i] && d.gate[i] > 0 ? col::bg : (i % 4 == 0 ? col::text : col::dim));
        g.setFont (juce::FontOptions (9.5f, i % 4 == 0 ? juce::Font::bold : juce::Font::plain));
        g.drawText (juce::String (i + 1), cell, juce::Justification::centred);
    }
    paintPlayhead (g);
}

void TieLane::mouseDown (const juce::MouseEvent& e)
{
    if (e.position.x < (float) gutter) return;
    auto& t = pattern().tie[(size_t) stepAt (e.position.x)];
    paintValue = ! t.load();
    t = paintValue;
    changed();
}

void TieLane::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mouseDownPosition.x < (float) gutter) return;
    pattern().tie[(size_t) stepAt (e.position.x)] = paintValue;
    changed();
}

//==============================================================================
// ValueLane
void ValueLane::paint (juce::Graphics& g)
{
    const auto d = seq.snapshot (seq.selectedPattern.load());
    const auto gr = grid().reduced (0.0f, 3.0f);
    const float w = colWidth();
    const bool gateLane = kind == Kind::Gate;
    const bool bip = seq.bipolar.load();
    const bool off = ! gateLane && seq.curveDest.load() == (int) CurveDest::Off;
    const auto colour = gateLane ? col::mono : col::curve;

    g.setColour (col::bg);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
    g.setColour (col::panel);
    g.fillRect (grid());
    paintColumns (g, d.length);

    // Gutter: the name and the scale
    auto gut = getLocalBounds().withWidth (gutter);
    paintGutterTitle (g, gut.removeFromTop (16), gateLane ? "VEL" : "CURVE", colour.withAlpha (0.85f));
    g.setColour (col::dim);
    g.setFont (juce::FontOptions (9.0f));
    if (gateLane || ! bip)
    {
        g.drawText ("127", gut.removeFromTop (12).reduced (4, 0), juce::Justification::centredLeft);
        g.drawText (gateLane ? "off" : "0", gut.removeFromBottom (14).reduced (4, 0), juce::Justification::centredLeft);
    }
    else
    {
        g.drawText ("+", gut.removeFromTop (12).reduced (4, 0), juce::Justification::centredLeft);
        g.drawText ("-", gut.removeFromBottom (14).reduced (4, 0), juce::Justification::centredLeft);
    }

    const float baseY = gateLane || ! bip ? gr.getBottom() : gr.getCentreY();
    if (! gateLane && bip)
    {
        g.setColour (col::dim.withAlpha (0.5f));
        g.fillRect (gr.getX(), baseY - 0.5f, gr.getWidth(), 1.0f);
    }

    juce::Path line;
    for (int i = 0; i < kMaxSteps; ++i)
    {
        const auto cell = column (i);
        const int v = gateLane ? d.gate[i] : d.curve[i];
        const bool empty = gateLane ? v <= 0 : v < 0;
        if (empty)
        {
            g.setColour (col::stepOff);
            g.fillRect (cell.getX() + 4.0f, baseY - 1.0f, w - 8.0f, 2.0f);
        }
        else
        {
            float topY;
            if (gateLane || ! bip) topY = gr.getBottom() - gr.getHeight() * (float) v / 127.0f;
            else                   topY = gr.getCentreY() - gr.getHeight() * 0.5f * (float) (v - 64) / 63.0f;
            const auto bar = juce::Rectangle<float>::leftTopRightBottom (cell.getX() + 3.0f, juce::jmin (topY, baseY),
                                                                         cell.getRight() - 3.0f, juce::jmax (topY, baseY));
            g.setColour (colour.withAlpha (0.25f));
            g.fillRect (bar);
            g.setColour (colour);
            g.fillRect (bar.getX(), topY - 1.0f, bar.getWidth(), 2.5f);
        }

        if (! gateLane)
        {
            const int out = empty ? (bip ? 64 : 0) : v;
            const float y = bip ? gr.getCentreY() - gr.getHeight() * 0.5f * (float) (out - 64) / 63.0f
                                : gr.getBottom() - gr.getHeight() * (float) out / 127.0f;
            if (i == 0) line.startNewSubPath (cell.getX(), y);
            else if (! seq.curveSmooth.load()) line.lineTo (cell.getX(), y);
            line.lineTo (seq.curveSmooth.load() ? cell.getCentreX() : cell.getRight(), y);
        }
    }
    if (! gateLane)
    {
        g.setColour (col::curve.withAlpha (0.55f));
        g.strokePath (line, juce::PathStrokeType (1.2f));
    }

    paintPlayhead (g);
    if (off)
    {
        g.setColour (col::bg.withAlpha (0.6f));
        g.fillRect (grid());
        g.setColour (col::text);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText ("Curve off: pick a destination above", grid(), juce::Justification::centred);
    }
}

void ValueLane::edit (juce::Point<float> pt, bool erase, bool shift)
{
    auto& p = pattern();
    const auto gr = grid().reduced (0.0f, 3.0f);
    const int step = stepAt (pt.x);
    float value = juce::jlimit (0.0f, 127.0f, (gr.getBottom() - pt.y) / gr.getHeight() * 127.0f);

    // Fill the steps between the last and this position so fast drags leave no holes.
    const int from = lastStep < 0 ? step : lastStep;
    const int lo = juce::jmin (from, step), hi = juce::jmax (from, step);
    for (int k = lo; k <= hi; ++k)
    {
        float v = value;
        if (lastStep >= 0 && hi > lo)
            v = lastValue + (value - lastValue) * (float) (k - from) / (float) (step - from);
        const int iv = juce::roundToInt (v);
        if (kind == Kind::Gate)
        {
            const int gate = erase || iv < 4 ? 0 : iv;     // drawn to the floor: silent
            p.gate[(size_t) k] = gate;
            if (gate == 0) p.tie[(size_t) k] = false;
            else if (shift) p.tie[(size_t) k] = true;
        }
        else
        {
            p.curve[(size_t) k] = erase ? kEmpty : iv;
        }
    }
    lastStep = step;
    lastValue = value;
    changed();
}

void ValueLane::mouseDown (const juce::MouseEvent& e)
{
    lastStep = -1;
    if (e.position.x < (float) gutter) return;
    edit (e.position, e.mods.isAltDown() || e.mods.isPopupMenu(), e.mods.isShiftDown());
}

void ValueLane::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mouseDownPosition.x < (float) gutter) return;
    edit (e.position, e.mods.isAltDown() || e.mods.isPopupMenu(), e.mods.isShiftDown());
}

//==============================================================================
// Body
MonoSequencerBody::MonoSequencerBody (SuperPatternProcessor& p, MonoSequencer& d)
    : proc (p), seq (d),
      dragArea ([this]
      {
          const int pi = seq.selectedPattern.load();
          auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (fileName (pi));
          return seq.writeMidiFile (pi, proc.currentBpm.load(), f);
      }),
      notes (p, d), ties (p, d), gates (p, d, ValueLane::Kind::Gate), curve (p, d, ValueLane::Kind::Curve)
{
    auto onLooks = [this] { refresh (blinkState); };
    auto toggle = [] (juce::TextButton& b, juce::Colour c)
    {
        b.setColour (juce::TextButton::buttonOnColourId, c);
    };

    // PATTERN
    for (int i = 0; i < kBanks; ++i)
    {
        bankBtns[i].setButtonText ("Bank " + juce::String::charToString ((juce::juce_wchar) ('A' + i)));
        toggle (bankBtns[i], col::warm);
        bankBtns[i].onClick = [this, i] { bank = i; refresh (blinkState); };
        addAndMakeVisible (bankBtns[i]);
    }
    for (int i = 0; i < kPerBank; ++i)
    {
        patternBtns[i].setButtonText (juce::String (i + 1));
        toggle (patternBtns[i], col::mono);
        patternBtns[i].onClick = [this, i] { seq.requestPattern (bank * kPerBank + i); refresh (blinkState); };
        addAndMakeVisible (patternBtns[i]);
    }
    bank = seq.selectedPattern.load() / kPerBank;
    enableBtn.setClickingTogglesState (true);
    toggle (enableBtn, col::mono);
    enableBtn.setTooltip ("Pattern on/off. Off: silent from now on, the sequencer keeps counting");
    enableBtn.onClick = [this] { seq.muted = ! enableBtn.getToggleState(); refresh (blinkState); };
    addAndMakeVisible (enableBtn);

    // STEPS
    lengthSlider.setSliderStyle (juce::Slider::IncDecButtons);
    lengthSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 56, 26);
    lengthSlider.setRange (1, kMaxSteps, 1);
    lengthSlider.setTooltip ("Steps in the pattern (1-32). Shorter keeps the hidden steps for later.");
    lengthSlider.onValueChange = [this, onLooks] { pattern().length = (int) lengthSlider.getValue(); onLooks(); };
    addAndMakeVisible (lengthSlider);
    const int quick[4] = { 8, 12, 16, 32 };
    for (int i = 0; i < 4; ++i)
    {
        const int n = quick[i];
        quickLen[i].setButtonText (juce::String (n));
        toggle (quickLen[i], col::mono);
        quickLen[i].onClick = [this, n, onLooks] { pattern().length = n; onLooks(); };
        addAndMakeVisible (quickLen[i]);
    }

    // PLAYBACK
    styleLabel (resLbl, "RATE");   addAndMakeVisible (resLbl);
    styleLabel (dirLbl, "ORDER");  addAndMakeVisible (dirLbl);
    for (int i = 0; i < kNumResolutions; ++i)
        resolutionBox.addItem (kResolutionNames[i], i + 1);
    resolutionBox.setTooltip ("Length of one step");
    resolutionBox.onChange = [this, onLooks] { pattern().resolution = resolutionBox.getSelectedId() - 1; onLooks(); };
    addAndMakeVisible (resolutionBox);
    for (int i = 0; i < kNumDirections; ++i)
        directionBox.addItem (kDirectionNames[i], i + 1);
    directionBox.setTooltip ("Play order of the steps. Random is a fixed random order, so it repeats on the timeline and in exports.");
    directionBox.onChange = [this, onLooks] { pattern().direction = directionBox.getSelectedId() - 1; onLooks(); };
    addAndMakeVisible (directionBox);
    shuffleBtn.setClickingTogglesState (true);
    toggle (shuffleBtn, col::mono);
    shuffleBtn.setTooltip ("Shuffle this pattern: every second step comes later (amount: Swing)");
    shuffleBtn.onClick = [this] { pattern().shuffle = shuffleBtn.getToggleState(); };
    addAndMakeVisible (shuffleBtn);

    // FEEL
    auto setupSlider = [this] (juce::Slider& s, juce::Label& l, const char* name, double lo, double hi)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 18);
        s.setRange (lo, hi, 1);
        s.setTextValueSuffix ("%");
        s.setColour (juce::Slider::trackColourId, col::mono);
        s.setColour (juce::Slider::thumbColourId, col::mono);
        addAndMakeVisible (s);
        styleLabel (l, name);
        l.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (l);
    };
    setupSlider (gateSlider, gateLbl, "GATE LENGTH", 5, 95);
    setupSlider (swingSlider, swingLbl, "SWING", 0, 100);
    gateSlider.setTooltip ("Length of an untied note, in % of a step");
    swingSlider.setTooltip ("How late the shuffled steps come (only patterns with Shuffle on)");
    gateSlider.onValueChange  = [this] { seq.gate = (float) gateSlider.getValue() / 100.0f; };
    swingSlider.onValueChange = [this] { seq.shuffleAmount = (float) swingSlider.getValue() / 100.0f; };

    // SCALE
    styleLabel (keyLbl, "KEY");        addAndMakeVisible (keyLbl);
    for (int k = 0; k < 12; ++k)
        keyBox.addItem (juce::MidiMessage::getMidiNoteName (k, true, false, 3), k + 1);
    keyBox.onChange = [this, onLooks] { seq.key = keyBox.getSelectedId() - 1; onLooks(); };
    addAndMakeVisible (keyBox);
    scaleBox.addItem ("Chromatic", 1);
    for (int i = 0; i < melody::kNumModes; ++i)
        scaleBox.addItem (melody::kModeNames[i], i + 2);
    scaleBox.setTooltip ("Scale lock: drawn notes snap to the scale, Random and Alter stay in it. Chromatic = all notes.");
    scaleBox.onChange = [this, onLooks] { seq.scale = scaleBox.getSelectedId() - 1; onLooks(); };
    addAndMakeVisible (scaleBox);
    styleLabel (transposeLbl, "TRANSP");  addAndMakeVisible (transposeLbl);
    transposeSlider.setSliderStyle (juce::Slider::IncDecButtons);
    transposeSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 40, 22);
    transposeSlider.setRange (-24, 24, 1);
    transposeSlider.textFromValueFunction = [] (double v) { return v > 0 ? "+" + juce::String ((int) v) : juce::String ((int) v); };
    transposeSlider.setTooltip ("Transpose the output in semitones (the pattern stays as drawn)");
    transposeSlider.onValueChange = [this] { seq.transpose = (int) transposeSlider.getValue(); };
    addAndMakeVisible (transposeSlider);
    for (auto* l : { &keyLbl, &transposeLbl })
        l->setColour (juce::Label::textColourId, col::text.withAlpha (0.85f));

    // CURVE
    for (int i = 0; i < kNumCurveDests; ++i)
        destBox.addItem (kCurveDestNames[i], i + 1);
    destBox.setTooltip ("Where the curve lane goes: a controller (CC), pitch bend or channel aftertouch");
    destBox.onChange = [this, onLooks] { seq.curveDest = destBox.getSelectedId() - 1; onLooks(); };
    addAndMakeVisible (destBox);
    ccSlider.setSliderStyle (juce::Slider::IncDecButtons);
    ccSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 62, 22);
    ccSlider.setRange (0, 119, 1);
    ccSlider.textFromValueFunction = [] (double v) { return "CC " + juce::String ((int) v); };
    ccSlider.valueFromTextFunction = [] (const juce::String& t) { return (double) t.retainCharacters ("0123456789").getIntValue(); };
    ccSlider.setTooltip ("Controller number (74 = cutoff on many synths, 1 = mod wheel)");
    ccSlider.onValueChange = [this] { seq.curveCC = (int) ccSlider.getValue(); };
    addAndMakeVisible (ccSlider);
    for (auto* b : { &uniBtn, &biBtn, &smoothBtn })
    {
        toggle (*b, col::curve);
        addAndMakeVisible (*b);
    }
    uniBtn.setTooltip ("Unipolar: the curve goes up from 0");
    biBtn.setTooltip ("Bipolar: the curve goes up and down from the centre (pan, pitch bend)");
    smoothBtn.setTooltip ("Glide from step to step instead of jumping");
    uniBtn.onClick    = [this, onLooks] { seq.bipolar = false; onLooks(); };
    biBtn.onClick     = [this, onLooks] { seq.bipolar = true; onLooks(); };
    smoothBtn.onClick = [this, onLooks] { seq.curveSmooth = ! seq.curveSmooth.load(); onLooks(); };

    // TOOLS
    randomBtn.setTooltip ("A new random pattern: notes (in the scale, around the shown octave), velocities, ties and curve");
    randomBtn.onClick = [this, onLooks] { seq.randomizePattern (seq.selectedPattern.load(), rng); onLooks(); };
    alterBtn.setTooltip ("Change some steps of the pattern a little. An empty pattern stays empty.");
    alterBtn.onClick = [this, onLooks] { seq.alterPattern (seq.selectedPattern.load(), rng); onLooks(); };
    editBtn.onClick = [this] { showEditMenu(); };
    exportBtn.onClick = [this]
    {
        const int pi = seq.selectedPattern.load();
        chooser = std::make_unique<juce::FileChooser> ("Save pattern as MIDI",
            juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile (fileName (pi)), "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this, pi] (const juce::FileChooser& fc)
                              {
                                  auto f = fc.getResult();
                                  if (f != juce::File())
                                      seq.writeMidiFile (pi, proc.currentBpm.load(), f.withFileExtension ("mid"));
                              });
    };
    dragArea.colour = col::mono;
    for (juce::Component* c : { (juce::Component*) &randomBtn, (juce::Component*) &alterBtn, (juce::Component*) &editBtn,
                                (juce::Component*) &exportBtn, (juce::Component*) &dragArea })
        addAndMakeVisible (c);

    // Lanes
    notes.setTooltip ("Notes: drag to draw (a silent step gets a note). Alt or right-drag: silence. "
                      "Shift: tie as you draw. Click the keyboard to hear a note.");
    ties.setTooltip ("Ties: the note is held into the next step. Same pitch: one long note. "
                     "Another pitch: legato (slides on a mono synth with portamento).");
    gates.setTooltip ("Velocity of each step. Drag to the floor (or Alt / right-drag) for silence, Shift to tie.");
    curve.setTooltip ("Curve: one value per step, sent as the destination above. Alt or right-drag: empty.");
    auto lanesChanged = [this] { repaintLanes(); };
    for (MonoLane* l : { (MonoLane*) &notes, (MonoLane*) &ties, (MonoLane*) &gates, (MonoLane*) &curve })
    {
        l->onChange = lanesChanged;
        addAndMakeVisible (l);
    }
    for (int i = 0; i < kOctaves; ++i)
    {
        octaveBtns[i].setButtonText ("C" + juce::String (i + 1));
        toggle (octaveBtns[i], col::mono);
        octaveBtns[i].setTooltip ("Show the octave from C" + juce::String (i + 1) + " in the note lane");
        octaveBtns[i].onClick = [this, i, onLooks] { seq.viewOctave = i; onLooks(); };
        addAndMakeVisible (octaveBtns[i]);
    }

    for (auto* box : { &resolutionBox, &directionBox, &keyBox, &scaleBox, &destBox })
        box->setColour (juce::ComboBox::arrowColourId, col::mono);

    gateSlider.setValue (seq.gate.load() * 100.0, juce::dontSendNotification);
    swingSlider.setValue (seq.shuffleAmount.load() * 100.0, juce::dontSendNotification);
    transposeSlider.setValue (seq.transpose.load(), juce::dontSendNotification);
    ccSlider.setValue (seq.curveCC.load(), juce::dontSendNotification);
    refresh (0);
}

juce::String MonoSequencerBody::patternName (int p) const
{
    return juce::String::charToString ((juce::juce_wchar) ('A' + p / kPerBank)) + juce::String (p % kPerBank + 1);
}

juce::String MonoSequencerBody::fileName (int p) const
{
    return juce::File::createLegalFileName (seq.name).replaceCharacter (' ', '_') + "_" + patternName (p) + ".mid";
}

void MonoSequencerBody::repaintLanes()
{
    notes.repaint();
    ties.repaint();
    gates.repaint();
    curve.repaint();
}

void MonoSequencerBody::refresh (int blink)
{
    blinkState = blink;
    const int p = seq.selectedPattern.load();
    const int pending = seq.pendingPattern.load();
    auto& pat = pattern();

    for (int i = 0; i < kBanks; ++i)
        bankBtns[i].setToggleState (i == bank, juce::dontSendNotification);
    for (int i = 0; i < kPerBank; ++i)
    {
        const int idx = bank * kPerBank + i;
        const bool isPending = idx == pending && (blink / 8) % 2 == 0;
        patternBtns[i].setToggleState (idx == p || isPending, juce::dontSendNotification);
    }
    enableBtn.setToggleState (! seq.muted.load(), juce::dontSendNotification);
    enableBtn.setButtonText (seq.muted.load() ? "Pattern off" : "Pattern on");

    const int len = pat.length.load();
    lengthSlider.setValue (len, juce::dontSendNotification);
    const int quick[4] = { 8, 12, 16, 32 };
    for (int i = 0; i < 4; ++i)
        quickLen[i].setToggleState (len == quick[i], juce::dontSendNotification);
    resolutionBox.setSelectedId (pat.resolution.load() + 1, juce::dontSendNotification);
    directionBox.setSelectedId (pat.direction.load() + 1, juce::dontSendNotification);
    shuffleBtn.setToggleState (pat.shuffle.load(), juce::dontSendNotification);

    keyBox.setSelectedId (seq.key.load() + 1, juce::dontSendNotification);
    keyBox.setEnabled (seq.scale.load() != 0);
    scaleBox.setSelectedId (seq.scale.load() + 1, juce::dontSendNotification);

    const auto dest = (CurveDest) seq.curveDest.load();
    destBox.setSelectedId ((int) dest + 1, juce::dontSendNotification);
    ccSlider.setEnabled (dest == CurveDest::CC);
    uniBtn.setToggleState (! seq.bipolar.load(), juce::dontSendNotification);
    biBtn.setToggleState (seq.bipolar.load(), juce::dontSendNotification);
    smoothBtn.setToggleState (seq.curveSmooth.load(), juce::dontSendNotification);
    for (auto* b : { &uniBtn, &biBtn, &smoothBtn })
        b->setEnabled (dest != CurveDest::Off);

    for (int i = 0; i < kOctaves; ++i)
        octaveBtns[i].setToggleState (seq.viewOctave.load() == i, juce::dontSendNotification);

    repaintLanes();
}

void MonoSequencerBody::paintSummary (juce::Graphics& g, juce::Rectangle<int> area)
{
    const int p = seq.selectedPattern.load();
    const auto d = seq.snapshot (p);
    const int n = MonoSequencer::stepCount (d);

    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.setColour (col::mono);
    g.drawText (patternName (p), area.removeFromLeft (30), juce::Justification::centredLeft);

    juce::String info = juce::String (n) + " steps  " + kResolutionNames[juce::jlimit (0, kNumResolutions - 1, d.resolution)];
    if (d.direction != 0) info << "  " << kDirectionNames[juce::jlimit (0, kNumDirections - 1, d.direction)];
    if (seq.muted.load()) info << "  off";
    g.setFont (juce::FontOptions (11.0f));
    g.setColour (col::dim);
    g.drawText (info, area.removeFromLeft (170), juce::Justification::centredLeft);

    // A small picture of the line: one tick per step at its pitch, the playing one bright.
    int lo = 127, hi = 0;
    for (int i = 0; i < n; ++i)
        if (d.gate[i] > 0) { lo = juce::jmin (lo, d.note[i]); hi = juce::jmax (hi, d.note[i]); }
    auto strip = area.removeFromLeft (juce::jmin (area.getWidth(), n * 9)).reduced (0, 8).toFloat();
    const float w = strip.getWidth() / (float) n;
    const int cur = seq.currentStep.load();
    for (int i = 0; i < n; ++i)
    {
        const float x = strip.getX() + (float) i * w;
        if (d.gate[i] <= 0)
        {
            g.setColour (col::stepOff);
            g.fillRect (x + 1.0f, strip.getBottom() - 1.0f, w - 2.0f, 1.0f);
            continue;
        }
        const float f = hi > lo ? (float) (d.note[i] - lo) / (float) (hi - lo) : 0.5f;
        const float y = strip.getBottom() - 3.0f - f * (strip.getHeight() - 3.0f);
        g.setColour (i == cur && seq.isPlaying.load() ? col::text : col::mono);
        g.fillRect (x + 1.0f, y, d.tie[i] ? w : w - 2.0f, 3.0f);
    }
}

void MonoSequencerBody::showEditMenu()
{
    juce::PopupMenu m;
    const int p = seq.selectedPattern.load();
    const auto d = seq.snapshot (p);
    auto done = [this] { refresh (blinkState); };

    m.addSectionHeader ("Pattern " + patternName (p));
    m.addItem ("Copy Pattern", [this, p] { monoClipboard = seq.snapshot (p); monoClipboardValid = true; });
    m.addItem ("Cut Pattern",  [this, p, done] { monoClipboard = seq.snapshot (p); monoClipboardValid = true; seq.clearPattern (p); done(); });
    m.addItem ("Paste Pattern", monoClipboardValid, false, [this, p, done] { seq.restore (p, monoClipboard); done(); });
    m.addItem ("Clear Pattern", [this, p, done] { seq.clearPattern (p); done(); });
    m.addSeparator();
    m.addItem ("Shift Left",  [this, p, done] { seq.shiftSteps (p, -1); done(); });
    m.addItem ("Shift Right", [this, p, done] { seq.shiftSteps (p, +1); done(); });
    m.addItem ("Reverse",     [this, p, done] { seq.reversePattern (p); done(); });
    m.addItem ("Double Length (copy steps)", MonoSequencer::stepCount (d) * 2 <= kMaxSteps, false,
               [this, p, done] { seq.doublePattern (p); done(); });
    m.addSeparator();
    m.addItem ("Transpose Up (semitone)",   [this, p, done] { seq.transposePattern (p, 1); done(); });
    m.addItem ("Transpose Down (semitone)", [this, p, done] { seq.transposePattern (p, -1); done(); });
    m.addItem ("Octave Up",                 [this, p, done] { seq.transposePattern (p, 12); done(); });
    m.addItem ("Octave Down",               [this, p, done] { seq.transposePattern (p, -12); done(); });
    m.addSeparator();
    m.addItem ("Randomize Pattern", [this, p, done] { seq.randomizePattern (p, rng); done(); });
    m.addItem ("Alter Pattern", ! d.isEmpty(), false, [this, p, done] { seq.alterPattern (p, rng); done(); });
    m.addItem ("Clear Curve", [this, p, done]
    {
        for (auto& c : seq.patterns[(size_t) p].curve) c = kEmpty;
        done();
    });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (editBtn));
}

void MonoSequencerBody::paint (juce::Graphics& g)
{
    inset::paint (g, boxes, col::mono);
}

void MonoSequencerBody::resized()
{
    // Top: six boxes of controls. Below: the lanes (notes, ties, velocity, curve), the octave
    // picker on the right of the notes.
    boxes.clear();
    const int boxY = 10, boxH = 122, gap = 10;
    int x = 14;
    auto addBox = [&] (int inner, const char* title, inset::Surface surface = inset::Surface::dark)
    {
        boxes.push_back ({ { x, boxY, inner + 2 * inset::pad, boxH }, title, surface });
        x += inner + 2 * inset::pad + gap;
        return inset::content (boxes.back().bounds);
    };

    auto pat = addBox (213, "PATTERN");
    for (int i = 0; i < kBanks; ++i)
        bankBtns[i].setBounds (pat.getX() + i * 54, pat.getY(), 51, 22);
    for (int i = 0; i < kPerBank; ++i)
        patternBtns[i].setBounds (pat.getX() + i * 27, pat.getY() + 28, 24, 32);
    enableBtn.setBounds (pat.getX(), pat.getY() + 68, 213, 26);

    auto steps = addBox (112, "STEPS");
    lengthSlider.setBounds (steps.getX(), steps.getY(), 112, 30);
    for (int i = 0; i < 4; ++i)
        quickLen[i].setBounds (steps.getX() + (i % 2) * 58, steps.getY() + 38 + (i / 2) * 30, 54, 26);

    auto play = addBox (136, "PLAYBACK", inset::Surface::graphite);
    resLbl.setBounds (play.getX(), play.getY(), 42, 24);
    resolutionBox.setBounds (play.getX() + 44, play.getY(), 92, 24);
    dirLbl.setBounds (play.getX(), play.getY() + 30, 42, 24);
    directionBox.setBounds (play.getX() + 44, play.getY() + 30, 92, 24);
    shuffleBtn.setBounds (play.getX(), play.getY() + 66, 136, 26);
    for (auto* l : { &resLbl, &dirLbl })
        l->setColour (juce::Label::textColourId, col::text.withAlpha (0.85f));

    auto feel = addBox (136, "FEEL");
    gateLbl.setBounds (feel.getX(), feel.getY(), 136, 14);
    gateSlider.setBounds (feel.getX(), feel.getY() + 15, 136, 24);
    swingLbl.setBounds (feel.getX(), feel.getY() + 48, 136, 14);
    swingSlider.setBounds (feel.getX(), feel.getY() + 63, 136, 24);

    auto sc = addBox (150, "SCALE", inset::Surface::steel);
    keyLbl.setBounds (sc.getX(), sc.getY(), 40, 24);
    keyBox.setBounds (sc.getX() + 44, sc.getY(), 106, 24);
    scaleBox.setBounds (sc.getX(), sc.getY() + 30, 150, 24);
    transposeLbl.setBounds (sc.getX(), sc.getY() + 66, 52, 24);
    transposeSlider.setBounds (sc.getX() + 54, sc.getY() + 66, 96, 24);

    auto cv = addBox (160, "CURVE OUT");
    destBox.setBounds (cv.getX(), cv.getY(), 160, 24);
    ccSlider.setBounds (cv.getX(), cv.getY() + 30, 160, 24);
    uniBtn.setBounds (cv.getX(), cv.getY() + 66, 42, 26);
    biBtn.setBounds (cv.getX() + 44, cv.getY() + 66, 42, 26);
    smoothBtn.setBounds (cv.getX() + 92, cv.getY() + 66, 68, 26);

    const int toolsInner = juce::jmax (120, getWidth() - 14 - x - 2 * inset::pad);
    auto tools = addBox (toolsInner, "TOOLS", inset::Surface::graphite);
    const int half = (toolsInner - 4) / 2;
    randomBtn.setBounds (tools.getX(), tools.getY(), half, 26);
    alterBtn.setBounds (tools.getX() + half + 4, tools.getY(), half, 26);
    editBtn.setBounds (tools.getX(), tools.getY() + 33, half, 26);
    exportBtn.setBounds (tools.getX() + half + 4, tools.getY() + 33, half, 26);
    dragArea.setBounds (tools.getX(), tools.getY() + 66, toolsInner, 26);

    // Lanes share their x axis so the steps line up.
    const int laneX = 14, octW = 38;
    const int laneW = getWidth() - 14 - laneX - octW - 6;
    int y = boxY + boxH + 10;
    notes.setBounds (laneX, y, laneW, 168);
    const int octH = 168 / kOctaves;
    for (int i = 0; i < kOctaves; ++i)   // highest octave on top
        octaveBtns[kOctaves - 1 - i].setBounds (laneX + laneW + 6, y + i * octH, octW, octH - 3);
    y += 168 + 4;
    ties.setBounds (laneX, y, laneW, 20);
    y += 24;
    gates.setBounds (laneX, y, laneW, 58);
    y += 62;
    curve.setBounds (laneX, y, laneW, 58);
}
} // namespace sp::ui
