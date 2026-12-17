#include "ChordSequencerUI.h"
#include "../MelodySequencer.h"   // mode names

namespace sp::ui
{
using namespace chord;

static PatternData chordClipboard;          // shared by all chord sequencers
static bool chordClipboardValid = false;

namespace
{
    const juce::Colour kInk { 0xff2a1a10 };          // dark brown, text on ivory and lit keys
    const juce::Colour kGlass { 0xff120c08 };        // the note window

    bool isLetter (char c) { return juce::CharacterFunctions::isLetter ((juce::juce_wchar) c); }
    char upper (char c)    { return (char) juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) c); }
    char lower (char c)    { return (char) juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) c); }

    void paintGutterLabel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text)
    {
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawText (text, r.translated (0, 1), juce::Justification::topLeft, false);
        g.setColour (col::ivory.withAlpha (0.85f));
        g.drawText (text, r, juce::Justification::topLeft, false);
    }
}

//==============================================================================
// Look and feel
VintageLookAndFeel::VintageLookAndFeel()
{
    setColour (juce::TextButton::textColourOffId, col::ivory);
    setColour (juce::TextButton::textColourOnId, kInk);
    setColour (juce::TextButton::buttonOnColourId, col::chord);
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1e1611));
    setColour (juce::ComboBox::textColourId, col::ivory);
    setColour (juce::ComboBox::arrowColourId, col::chord);
    setColour (juce::ComboBox::outlineColourId, col::brass.withAlpha (0.35f));
    setColour (juce::Label::textColourId, col::ivory.withAlpha (0.85f));
    setColour (juce::Slider::textBoxTextColourId, col::ivory);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff1e1611));
    setColour (juce::Slider::textBoxOutlineColourId, col::brass.withAlpha (0.25f));
    setColour (juce::Slider::rotarySliderFillColourId, col::chord);
}

void VintageLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool lit = b.getToggleState();
    auto top = lit ? base.brighter (0.25f) : juce::Colour (0xff2e241d);
    auto bottom = lit ? base.darker (0.3f) : juce::Colour (0xff130e0b);
    if (! b.isEnabled())  { top = top.withMultipliedAlpha (0.4f); bottom = bottom.withMultipliedAlpha (0.4f); }
    else if (down)        { std::swap (top, bottom); }
    else if (over)        { top = top.brighter (0.12f); bottom = bottom.brighter (0.08f); }

    // A key of black wood that lights up like a lamp: lit keys glow a little around them.
    if (lit && b.isEnabled())
    {
        g.setColour (base.withAlpha (0.25f));
        g.fillRoundedRectangle (r.expanded (1.0f), 4.0f);
    }
    g.setGradientFill (juce::ColourGradient (top, 0.0f, r.getY(), bottom, 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, 3.5f);
    g.setColour (juce::Colours::white.withAlpha (lit ? 0.35f : 0.09f));
    g.fillRect (r.getX() + 3.0f, r.getY() + 1.0f, r.getWidth() - 6.0f, 1.0f);
    g.setColour (lit ? base.darker (0.6f) : col::brass.withAlpha (0.3f));
    g.drawRoundedRectangle (r.reduced (0.5f), 3.5f, 1.0f);
}

void VintageLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float angle = start + pos * (end - start);
    auto onCircle = [c] (float a, float rad) { return juce::Point<float> (c.x + rad * std::sin (a), c.y - rad * std::cos (a)); };

    // Scale: engraved ticks, the ones up to the value lit in copper.
    for (int i = 0; i <= 10; ++i)
    {
        const float a = start + (float) i / 10.0f * (end - start);
        g.setColour (a <= angle + 1.0e-3f ? col::chord : kInk.withAlpha (0.55f));
        g.drawLine ({ onCircle (a, radius * 0.84f), onCircle (a, radius) }, i % 5 == 0 ? 1.6f : 1.0f);
    }

    // Chrome skirt, then the bakelite cap.
    const auto skirt = juce::Rectangle<float> (radius * 1.5f, radius * 1.5f).withCentre (c);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeef0f2), skirt.getX(), skirt.getY(),
                                             juce::Colour (0xff6d7178), skirt.getRight(), skirt.getBottom(), false));
    g.fillEllipse (skirt);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawEllipse (skirt, 1.0f);
    const auto cap = skirt.reduced (radius * 0.17f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a3b30), cap.getX(), cap.getY(),
                                             juce::Colour (0xff0b0806), cap.getRight(), cap.getBottom(), false));
    g.fillEllipse (cap);

    // Pointer: an ivory line across the cap.
    g.setColour (col::ivory);
    g.drawLine ({ onCircle (angle, radius * 0.08f), onCircle (angle, radius * 0.62f) }, 2.2f);
}

//==============================================================================
void paintStroke (juce::Graphics& g, juce::Rectangle<float> r, char stroke, juce::Colour colour, bool withLetter)
{
    const char u = upper (stroke);
    const bool soft = isLetter (stroke) && stroke != u;
    const auto c = colour.withMultipliedAlpha (soft ? 0.55f : 1.0f);

    auto letter = withLetter ? r.removeFromBottom (11.0f) : juce::Rectangle<float>();
    auto a = r.reduced (juce::jmax (2.0f, r.getWidth() * 0.22f), 3.0f);   // the picture: bottom = low notes, top = high
    const float cx = a.getCentreX(), w = juce::jmin (a.getWidth(), 9.0f);
    auto yAt = [&a] (float f) { return a.getBottom() - f * a.getHeight(); };
    auto bar = [&] (float lo, float hi) { g.fillRoundedRectangle (cx - w * 0.3f, yAt (hi), w * 0.6f, yAt (lo) - yAt (hi), 1.5f); };
    auto dot = [&] (float f, float size) { g.fillEllipse (cx - size * 0.5f, yAt (f) - size * 0.5f, size, size); };
    auto arrow = [&] (float tipF, bool downward)
    {
        juce::Path p;
        const float ty = yAt (tipF), s = w * 0.55f;
        if (downward) p.addTriangle (cx - s, ty - s, cx + s, ty - s, cx, ty);
        else          p.addTriangle (cx - s, ty + s, cx + s, ty + s, cx, ty);
        g.fillPath (p);
    };

    g.setColour (c);
    switch (u)
    {
        case '.': g.setColour (colour.withAlpha (0.25f)); dot (0.5f, 3.0f); break;
        case '-': g.setColour (c.withMultipliedAlpha (0.7f));
                  g.fillRect (r.getX(), yAt (0.5f) - 1.0f, r.getWidth(), 2.0f); break;
        case 'D': bar (0.12f, 1.0f); arrow (0.0f, true); break;
        case 'U': bar (0.45f, 0.88f); arrow (1.0f, false); break;
        case 'T': bar (0.5f, 1.0f); break;
        case 'X':
            g.drawLine (cx - w * 0.5f, yAt (1.0f), cx + w * 0.5f, yAt (0.0f), 1.8f);
            g.drawLine (cx + w * 0.5f, yAt (1.0f), cx - w * 0.5f, yAt (0.0f), 1.8f);
            break;
        case 'M':
            bar (0.0f, 0.35f);
            g.setColour (kGlass.withAlpha (0.8f));
            for (int i = 1; i < 3; ++i) g.fillRect (cx - w * 0.3f, yAt (0.35f * (float) i / 3.0f), w * 0.6f, 1.0f);
            break;
        case 'R':
            for (int i = 0; i < 4; ++i)
                g.fillRect (cx - w * 0.5f + (float) i * w / 3.0f - 0.75f, yAt (1.0f), 1.5f, a.getHeight());
            break;
        case '>': case '<':
            for (int i = 0; i < 5; ++i)
            {
                const float f = (float) i / 4.0f;
                g.fillEllipse (cx - w * 0.5f + f * w - 1.6f, yAt (u == '>' ? f : 1.0f - f) - 1.6f, 3.2f, 3.2f);
            }
            break;
        case 'B': dot (0.06f, w * 0.75f); break;
        case 'F': dot (0.24f, w * 0.75f); break;
        case 'O': dot (0.45f, w * 0.75f); break;
        case 'P': dot (0.06f, w * 0.7f); dot (0.94f, w * 0.7f); break;
        default:
            if (u >= '1' && u <= '9')
                dot ((float) (u - '1') / 8.0f, w * 0.7f);
            break;
    }

    if (withLetter && u != '.' && u != '-')
    {
        g.setColour (c);
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawText (juce::String::charToString ((juce::juce_wchar) stroke), letter, juce::Justification::centred, false);
    }
}

void StrokeButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    getLookAndFeel().drawButtonBackground (g, *this, findColour (juce::TextButton::buttonOnColourId), over, down);
    paintStroke (g, getLocalBounds().toFloat().reduced (2.0f, 2.0f), stroke,
                 getToggleState() ? kInk : col::ivory, true);
}

//==============================================================================
// ChordStrip
juce::Rectangle<float> ChordStrip::blockBounds (int bar) const
{
    const float w = (float) getWidth() / (float) bars();
    return { (float) bar * w + 2.0f, 2.0f, w - 4.0f, (float) getHeight() - 4.0f };
}

int ChordStrip::barAt (float x) const
{
    return juce::jlimit (0, bars() - 1, (int) (x / ((float) getWidth() / (float) bars())));
}

void ChordStrip::changed()
{
    repaint();
    if (onChange) onChange();
}

void ChordStrip::preview (int bar)
{
    if (seq.isPlaying.load()) return;
    const auto& p = pattern();
    const auto v = ChordSequencer::voicing (seq.setup(), p.chords[(size_t) bar].load(), p.types[(size_t) bar].load());
    for (int i = 0; i < v.count; ++i)
        proc.previewNote (seq.channel.load(), v.note[i], 80);
}

void ChordStrip::paint (juce::Graphics& g)
{
    const auto s = seq.setup();
    const auto d = seq.snapshot (seq.selectedPattern.load());
    const int step = seq.currentStep.load();
    const int playingBar = seq.isPlaying.load() && step >= 0 ? (step / ChordSequencer::stepsPerBar (d)) % bars() : -1;

    for (int b = 0; b < bars(); ++b)
    {
        const auto r = blockBounds (b);
        // An ivory label on the console; the playing chord lights up in copper.
        const auto face = b == dragBar ? col::ivory.brighter (0.1f) : col::ivory;
        g.setGradientFill (juce::ColourGradient (face, 0.0f, r.getY(), face.darker (0.18f), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (b == playingBar ? col::chord : col::brass.darker (0.3f));
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, b == playingBar ? 2.5f : 1.0f);

        auto text = r.reduced (6.0f, 2.0f);
        g.setColour (col::chord.darker (0.35f));
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (ChordSequencer::romanName (s, d.chords[b]), text.removeFromTop (13.0f), juce::Justification::centredLeft, false);
        g.setColour (kInk);
        g.setFont (juce::FontOptions (juce::jmin (16.0f, r.getWidth() / 5.0f), juce::Font::bold));
        g.drawText (ChordSequencer::chordName (s, d.chords[b], d.types[b]), text, juce::Justification::centred, true);
    }
}

void ChordStrip::mouseDown (const juce::MouseEvent& e)
{
    const int bar = barAt (e.position.x);
    if (e.mods.isPopupMenu())
    {
        showMenu (bar);
        return;
    }
    dragBar = bar;
    startDegree = pattern().chords[(size_t) bar].load();
    moved = false;
    repaint();
}

void ChordStrip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragBar < 0) return;
    const int dy = e.getDistanceFromDragStartY();
    if (std::abs (dy) > 3) moved = true;
    if (! moved) return;
    const int degree = juce::jlimit (0, 6, startDegree - dy / 12);
    auto& slot = pattern().chords[(size_t) dragBar];
    if (slot.load() != degree)
    {
        slot = degree;
        preview (dragBar);
        changed();
    }
}

void ChordStrip::mouseUp (const juce::MouseEvent&)
{
    if (dragBar >= 0 && ! moved)
        showMenu (dragBar);
    dragBar = -1;
    repaint();
}

void ChordStrip::showMenu (int bar)
{
    const auto s = seq.setup();
    auto& p = pattern();
    const int degree = p.chords[(size_t) bar].load(), type = p.types[(size_t) bar].load();

    juce::PopupMenu m;
    m.addSectionHeader ("Bar " + juce::String (bar + 1));
    for (int deg = 0; deg < 7; ++deg)
        m.addItem (ChordSequencer::romanName (s, deg) + "   " + ChordSequencer::chordName (s, deg, type), true, deg == degree,
                   [this, bar, deg] { pattern().chords[(size_t) bar] = deg; preview (bar); changed(); });
    m.addSectionHeader ("Chord type");
    for (int t = 0; t < kNumChordTypes; ++t)
        m.addItem (juce::String (kChordTypeNames[t]) + "   " + ChordSequencer::chordName (s, degree, t), true, t == type,
                   [this, bar, t] { pattern().types[(size_t) bar] = t; preview (bar); changed(); });
    m.addSeparator();
    m.addItem ("Use " + juce::String (kChordTypeNames[type]) + " on every bar", [this, type]
    {
        for (auto& t : pattern().types) t = type;
        changed();
    });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
}

//==============================================================================
// StrokeLane
juce::Rectangle<float> StrokeLane::cell (int step) const
{
    const float w = (float) getWidth() / (float) kMaxSteps;
    return { (float) step * w, 0.0f, w, (float) getHeight() };
}

void StrokeLane::paint (juce::Graphics& g)
{
    const auto d = seq.snapshot (seq.selectedPattern.load());
    const int len = juce::jlimit (1, kMaxSteps, d.length);
    const int perBeat = juce::jmax (1, ChordSequencer::stepsPerBar (d) / 4);

    g.setColour (kGlass);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
    for (int i = 0; i < kMaxSteps; ++i)
    {
        const auto c = cell (i);
        if ((i / perBeat) % 2 == 1)
        {
            g.setColour (col::ivory.withAlpha (0.035f));
            g.fillRect (c);
        }
        g.setColour (i % perBeat == 0 ? col::brass.withAlpha (0.45f) : col::brass.withAlpha (0.12f));
        g.fillRect (c.getX(), c.getY() + 3.0f, 1.0f, c.getHeight() - 6.0f);
        paintStroke (g, c.reduced (1.0f, 2.0f), d.rhythm[i], col::chord);
    }

    // Steps past the length keep their strokes but don't play.
    if (len < kMaxSteps)
    {
        const auto rest = getLocalBounds().toFloat().withTrimmedLeft (cell (len).getX());
        g.setColour (kGlass.withAlpha (0.7f));
        g.fillRect (rest);
        g.setColour (col::chord.withAlpha (0.8f));
        g.fillRect (rest.getX() - 1.0f, 0.0f, 2.0f, (float) getHeight());
    }
    const int cur = seq.currentStep.load();
    if (cur >= 0 && seq.isPlaying.load())
    {
        g.setColour (col::ivory.withAlpha (0.12f));
        g.fillRect (cell (cur % len));
    }
}

void StrokeLane::edit (const juce::MouseEvent& e)
{
    const int step = juce::jlimit (0, kMaxSteps - 1, (int) (e.position.x / ((float) getWidth() / (float) kMaxSteps)));
    char c = erasing ? '.' : brush;
    if (e.mods.isShiftDown() && isLetter (c))
        c = lower (c);
    pattern().rhythm[(size_t) step] = c;
    repaint();
    if (onChange) onChange();
}

void StrokeLane::mouseDown (const juce::MouseEvent& e)
{
    erasing = e.mods.isAltDown() || e.mods.isPopupMenu();
    edit (e);
}

void StrokeLane::mouseDrag (const juce::MouseEvent& e)
{
    edit (e);
}

//==============================================================================
// NoteView
void NoteView::update()
{
    const int p = seq.selectedPattern.load();
    const auto d = seq.snapshot (p);
    const auto s = seq.setup();
    const double bpm = juce::jmax (20.0, (double) proc.currentBpm.load());

    juce::String sig;
    sig << p << juce::String (d.rhythm, (size_t) kMaxSteps) << d.bars << d.resolution << d.length << (int) d.sustain
        << s.instrument << s.key << s.mode << s.octave << s.velocity << (double) s.gate << (double) s.strumMs
        << (double) s.swing << (double) s.humanize << juce::roundToInt (bpm);
    for (int i = 0; i < kMaxBars; ++i)
        sig << d.chords[i] << d.types[i];
    if (sig == signature)
        return;
    signature = sig;

    notes.clear();
    total = 4.0 * juce::jlimit (1, kMaxBars, d.bars);
    lowest = 127;
    highest = 0;
    for (int k = 0; k < ChordSequencer::loopSteps (d); ++k)
    {
        const double t = ChordSequencer::stepTime (d, k, s.swing);
        const auto st = ChordSequencer::strokeNotes (d, s, k, bpm / 60000.0);
        for (int i = 0; i < st.count; ++i)
        {
            const auto& h = st.hits[(size_t) i];
            notes.push_back ({ t + h.start, h.length, h.pitch, h.velocity });
            lowest = juce::jmin (lowest, h.pitch);
            highest = juce::jmax (highest, h.pitch);
        }
    }
    if (notes.empty()) { lowest = 48; highest = 72; }
    lowest -= 2;
    highest += 2;
}

void NoteView::paint (juce::Graphics& g)
{
    update();
    const auto area = getLocalBounds().toFloat();
    g.setColour (kGlass);
    g.fillRoundedRectangle (area, 4.0f);

    const auto gr = area.reduced (2.0f, 4.0f);
    const float rows = (float) (highest - lowest + 1);
    const float rowH = gr.getHeight() / rows;
    auto xAt = [&] (double beats) { return gr.getX() + (float) (beats / total) * gr.getWidth(); };

    // The C of each octave, then beats and bars.
    for (int n = lowest; n <= highest; ++n)
        if (n % 12 == 0)
        {
            g.setColour (col::ivory.withAlpha (0.06f));
            g.fillRect (gr.getX(), gr.getBottom() - (float) (n - lowest + 1) * rowH, gr.getWidth(), rowH);
        }
    for (int beat = 1; beat < (int) total; ++beat)
    {
        g.setColour (beat % 4 == 0 ? col::brass.withAlpha (0.5f) : col::brass.withAlpha (0.12f));
        g.fillRect (xAt (beat), area.getY() + 2.0f, 1.0f, area.getHeight() - 4.0f);
    }

    for (const auto& n : notes)
    {
        const float x = xAt (n.start);
        const float w = juce::jmax (2.0f, xAt (juce::jmin (total, n.start + n.length)) - x - 0.5f);
        const float y = gr.getBottom() - (float) (n.pitch - lowest + 1) * rowH;
        g.setColour (col::chord.withAlpha (0.3f + 0.7f * (float) n.velocity / 127.0f));
        g.fillRoundedRectangle (x, y + 0.5f, w, juce::jmax (1.5f, rowH - 1.0f), juce::jmin (2.0f, rowH * 0.4f));
    }

    const int cur = seq.currentStep.load();
    if (cur >= 0 && seq.isPlaying.load())
    {
        const auto d = seq.snapshot (seq.selectedPattern.load());
        g.setColour (col::ivory.withAlpha (0.6f));
        g.fillRect (xAt (ChordSequencer::stepTime (d, cur, 0.0f)), area.getY() + 2.0f, 1.5f, area.getHeight() - 4.0f);
    }

    // Glass: a soft reflection on the top half.
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.06f), 0.0f, area.getY(),
                                             juce::Colours::transparentWhite, 0.0f, area.getCentreY(), false));
    g.fillRoundedRectangle (area, 4.0f);
    g.setColour (col::brass.withAlpha (0.35f));
    g.drawRoundedRectangle (area.reduced (0.5f), 4.0f, 1.0f);
}

//==============================================================================
// Body
ChordSequencerBody::ChordSequencerBody (SuperPatternProcessor& p, ChordSequencer& d)
    : proc (p), seq (d),
      patternSelector (d.selectedPattern, d.pendingPattern, d.muted,
                       [&d] (int i) { d.requestPattern (i); }, col::chord, col::brass),
      dragArea ([this]
      {
          const int pi = seq.selectedPattern.load();
          auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (fileName (pi));
          return seq.writeMidiFile (pi, proc.currentBpm.load(), f);
      }),
      strip (p, d), noteView (p, d), lane (d)
{
    setLookAndFeel (&lookAndFeel);
    auto onLooks = [this] { refresh (blinkState); };

    // PATTERN
    patternSelector.onChange = onLooks;
    addAndMakeVisible (patternSelector);

    // INSTRUMENT
    for (int i = 0; i < kNumInstruments; ++i)
    {
        instrumentBtns[i].setButtonText (juce::String (kInstrumentNames[i]).toUpperCase());
        instrumentBtns[i].onClick = [this, i, onLooks] { seq.instrument = i; category = 0; onLooks(); };
        addAndMakeVisible (instrumentBtns[i]);
    }
    instrumentBtns[0].setTooltip ("Guitar: six strings, the root on the low string. Strums run across the strings.");
    instrumentBtns[1].setTooltip ("Piano: the root in the left hand, the chord in the right hand near middle C.");

    // TONALITY
    styleLabel (keyLbl, "KEY");      addAndMakeVisible (keyLbl);
    styleLabel (octLbl, "OCTAVE");   addAndMakeVisible (octLbl);
    for (int k = 0; k < 12; ++k)
        keyBox.addItem (juce::MidiMessage::getMidiNoteName (k, true, false, 3), k + 1);
    keyBox.onChange = [this, onLooks] { seq.key = keyBox.getSelectedId() - 1; onLooks(); };
    addAndMakeVisible (keyBox);
    for (int i = 0; i < melody::kNumModes; ++i)
        modeBox.addItem (melody::kModeNames[i], i + 1);
    modeBox.setTooltip ("The scale the chords are built from");
    modeBox.onChange = [this, onLooks] { seq.mode = modeBox.getSelectedId() - 1; onLooks(); };
    addAndMakeVisible (modeBox);
    octaveSlider.setSliderStyle (juce::Slider::IncDecButtons);
    octaveSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 40, 22);
    octaveSlider.setRange (-2, 2, 1);
    octaveSlider.textFromValueFunction = [] (double v) { return v > 0 ? "+" + juce::String ((int) v) : juce::String ((int) v); };
    octaveSlider.setTooltip ("Register: moves every chord by octaves");
    octaveSlider.onValueChange = [this] { seq.octave = (int) octaveSlider.getValue(); };
    addAndMakeVisible (octaveSlider);

    // FEEL
    auto knob = [this] (juce::Slider& s, juce::Label& l, const char* name, double lo, double hi, const char* suffix, const char* tip)
    {
        styleKnob (s, lo, hi, 1, suffix);
        s.setTooltip (tip);
        addAndMakeVisible (s);
        styleLabel (l, name);
        l.setColour (juce::Label::textColourId, kInk);
        addAndMakeVisible (l);
    };
    knob (velKnob, velLbl, "VELOCITY", 1, 127, "", "Velocity of a normal stroke (soft strokes play at 60%)");
    knob (gateKnob, gateLbl, "GATE", 5, 100, "%", "Note length, when Let ring is off");
    knob (strumKnob, strumLbl, "STRUM", 0, 60, " ms", "Time between two strings of a strum (a piano plays almost together)");
    knob (swingKnob, swingLbl, "SWING", 0, 100, "%", "Delay every second step");
    knob (humanKnob, humanLbl, "HUMAN", 0, 100, "%", "Small changes of timing and velocity, the same on every pass");
    velKnob.onValueChange   = [this] { seq.velocity = (int) velKnob.getValue(); };
    gateKnob.onValueChange  = [this] { seq.gate = (float) gateKnob.getValue() / 100.0f; };
    strumKnob.onValueChange = [this] { seq.strum = (float) strumKnob.getValue(); };
    swingKnob.onValueChange = [this] { seq.swing = (float) swingKnob.getValue() / 100.0f; };
    humanKnob.onValueChange = [this] { seq.humanize = (float) humanKnob.getValue() / 100.0f; };

    // TOOLS
    autoBtn.setTooltip ("Automatic: a random style of this instrument and a new chord progression");
    autoBtn.onClick = [this, onLooks] { seq.newPattern (seq.selectedPattern.load(), rng); onLooks(); };
    harmonyBtn.setTooltip ("A new chord progression from the key and mode (the rhythm stays)");
    harmonyBtn.onClick = [this, onLooks] { seq.newHarmony (seq.selectedPattern.load(), rng); onLooks(); };
    varyBtn.setTooltip ("Change a few strokes of the rhythm. An empty rhythm stays empty.");
    varyBtn.onClick = [this, onLooks] { seq.varyRhythm (seq.selectedPattern.load(), rng); onLooks(); };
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
    dragArea.colour = col::chord;
    for (juce::Component* c : { (juce::Component*) &autoBtn, (juce::Component*) &harmonyBtn, (juce::Component*) &varyBtn,
                                (juce::Component*) &editBtn, (juce::Component*) &exportBtn, (juce::Component*) &dragArea })
        addAndMakeVisible (c);

    // STYLE
    for (int i = 0; i < kMaxCategories; ++i)
    {
        categoryBtns[i].onClick = [this, i, onLooks] { category = i; onLooks(); };
        addAndMakeVisible (categoryBtns[i]);
    }
    styleInfo.setJustificationType (juce::Justification::topLeft);
    styleInfo.setFont (juce::FontOptions (11.5f));
    styleInfo.setColour (juce::Label::textColourId, col::ivory.withAlpha (0.8f));
    styleInfo.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (styleInfo);

    // HARMONY & RHYTHM
    const int barChoices[4] = { 1, 2, 4, 8 };
    for (int i = 0; i < 4; ++i)
    {
        const int n = barChoices[i];
        barBtns[i].setButtonText (juce::String (n));
        barBtns[i].setTooltip ("Loop length: " + juce::String (n) + (n == 1 ? " bar" : " bars") + ", one chord per bar");
        barBtns[i].onClick = [this, n, onLooks] { pattern().bars = n; onLooks(); };
        addAndMakeVisible (barBtns[i]);
    }
    strip.onChange = [this] { repaintViews(); };
    strip.setTooltip ("The chord of each bar. Drag up or down for another chord, click for the chord type.");
    addAndMakeVisible (strip);
    addAndMakeVisible (noteView);
    lane.onChange = [this] { repaintViews(); };
    lane.setTooltip ("The rhythm: click or drag to paint the stroke picked below. Shift: soft. Alt or right-drag: rest.");
    addAndMakeVisible (lane);

    for (int i = 0; i < kNumResolutions; ++i)
        resolutionBox.addItem (kResolutionNames[i], i + 1);
    resolutionBox.setTooltip ("Step size of the rhythm (T = triplets)");
    resolutionBox.onChange = [this, onLooks] { pattern().resolution = resolutionBox.getSelectedId() - 1; onLooks(); };
    addAndMakeVisible (resolutionBox);
    lengthSlider.setSliderStyle (juce::Slider::IncDecButtons);
    lengthSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 44, 22);
    lengthSlider.setRange (1, kMaxSteps, 1);
    lengthSlider.textFromValueFunction = [] (double v) { return juce::String ((int) v) + " st"; };
    lengthSlider.valueFromTextFunction = [] (const juce::String& t) { return (double) t.retainCharacters ("0123456789").getIntValue(); };
    lengthSlider.setTooltip ("Steps in the rhythm; it repeats over the bars");
    lengthSlider.onValueChange = [this, onLooks] { pattern().length = (int) lengthSlider.getValue(); onLooks(); };
    addAndMakeVisible (lengthSlider);
    ringBtn.setTooltip ("Let ring: notes sound on until a rest, a muted stroke, a new chord or the same string again");
    ringBtn.onClick = [this, onLooks] { pattern().sustain = ! pattern().sustain.load(); onLooks(); };
    softBtn.setTooltip ("Paint soft strokes (ghost notes). Shift does the same while painting.");
    softBtn.onClick = [this] { softBtn.setToggleState (! softBtn.getToggleState(), juce::dontSendNotification); pickBrush (upper (lane.brush)); };
    addAndMakeVisible (ringBtn);
    addAndMakeVisible (softBtn);

    static const char* tips[] = {
        ". Rest", "- Hold the stroke before", "D Down strum: all strings / the whole chord", "U Up strum: top strings / right hand",
        "X Muted chuck (guitar), short stab (piano)", "M Palm mute: low strings / bass, short", "R Rasgueado: four fast strums",
        "< Rolled down (harp)", "> Rolled up (harp)", "B Bass: the root", "F Alternate bass: the fifth", "O Bass an octave up",
        "T Upper part only (treble strings / right hand)", "P Pinch: bass and top note together" };
    for (const char* s = kStrokeLetters; *s != 0; ++s)
    {
        auto b = std::make_unique<StrokeButton> (*s);
        const int i = (int) (s - kStrokeLetters);
        b->setTooltip (i < (int) (sizeof (tips) / sizeof (tips[0])) ? juce::String (tips[i])
                                                                      : juce::String (*s) + " One note of the chord, 1 = the lowest");
        b->onClick = [this, c = *s] { pickBrush (c); };
        addAndMakeVisible (*b);
        palette.push_back (std::move (b));
    }

    velKnob.setValue (seq.velocity.load(), juce::dontSendNotification);
    gateKnob.setValue (seq.gate.load() * 100.0, juce::dontSendNotification);
    strumKnob.setValue (seq.strum.load(), juce::dontSendNotification);
    swingKnob.setValue (seq.swing.load() * 100.0, juce::dontSendNotification);
    humanKnob.setValue (seq.humanize.load() * 100.0, juce::dontSendNotification);
    octaveSlider.setValue (seq.octave.load(), juce::dontSendNotification);
    const auto& st = kStyles[juce::jlimit (0, kNumStyles - 1, pattern().style.load())];
    category = st.instrument == seq.instrument.load() ? st.category : 0;
    refresh (0);
}

ChordSequencerBody::~ChordSequencerBody()
{
    setLookAndFeel (nullptr);
}

juce::String ChordSequencerBody::patternName (int p) const
{
    return timeline::patternName (p);
}

juce::String ChordSequencerBody::fileName (int p) const
{
    return juce::File::createLegalFileName (seq.name).replaceCharacter (' ', '_') + "_" + patternName (p) + ".mid";
}

void ChordSequencerBody::repaintViews()
{
    strip.repaint();
    noteView.repaint();
    lane.repaint();
}

void ChordSequencerBody::pickBrush (char c)
{
    lane.brush = softBtn.getToggleState() && isLetter (c) ? lower (c) : c;
    for (auto& b : palette)
        b->setToggleState (b->stroke == upper (lane.brush), juce::dontSendNotification);
}

void ChordSequencerBody::refresh (int blink)
{
    blinkState = blink;
    auto& pat = pattern();
    patternSelector.refresh (blink);

    const int inst = juce::jlimit (0, kNumInstruments - 1, seq.instrument.load());
    for (int i = 0; i < kNumInstruments; ++i)
        instrumentBtns[i].setToggleState (inst == i, juce::dontSendNotification);
    keyBox.setSelectedId (seq.key.load() + 1, juce::dontSendNotification);
    modeBox.setSelectedId (seq.mode.load() + 1, juce::dontSendNotification);

    // Knobs follow changes from elsewhere (the AI, a loaded project), but not while being turned.
    auto follow = [] (juce::Slider& s, double v) { if (! s.isMouseButtonDown()) s.setValue (v, juce::dontSendNotification); };
    follow (velKnob, seq.velocity.load());
    follow (gateKnob, juce::roundToInt (seq.gate.load() * 100.0f));
    follow (strumKnob, juce::roundToInt (seq.strum.load()));
    follow (swingKnob, juce::roundToInt (seq.swing.load() * 100.0f));
    follow (humanKnob, juce::roundToInt (seq.humanize.load() * 100.0f));
    follow (octaveSlider, seq.octave.load());

    // Style buttons: the styles of the shown category.
    category = juce::jlimit (0, kNumCategories[inst] - 1, category);
    for (int i = 0; i < kMaxCategories; ++i)
    {
        categoryBtns[i].setVisible (i < kNumCategories[inst]);
        categoryBtns[i].setButtonText (kCategoryNames[inst][i]);
        categoryBtns[i].setToggleState (i == category, juce::dontSendNotification);
    }
    const int key = inst * kMaxCategories + category;
    if (key != shownStyles)
    {
        shownStyles = key;
        styleBtns.clear();
        for (int s = 0; s < kNumStyles; ++s)
        {
            if (kStyles[s].instrument != inst || kStyles[s].category != category) continue;
            auto b = std::make_unique<juce::TextButton> (kStyles[s].name);
            b->setTooltip (kStyles[s].help);
            b->getProperties().set ("style", s);
            b->onClick = [this, s] { seq.applyStyle (seq.selectedPattern.load(), s); refresh (blinkState); };
            addAndMakeVisible (*b);
            styleBtns.push_back (std::move (b));
        }
        resized();
    }
    const int style = juce::jlimit (0, kNumStyles - 1, pat.style.load());
    const auto name = seq.styleName (seq.selectedPattern.load());
    for (auto& b : styleBtns)
        b->setToggleState ((int) b->getProperties()["style"] == style && name.isNotEmpty(), juce::dontSendNotification);
    const auto& st = kStyles[style];
    styleInfo.setText (name.isNotEmpty() ? juce::String (st.name) + ":  " + st.help + "\nRhythm  " + st.rhythm
                                         : juce::String ("Own rhythm") + (st.instrument == inst ? " (from " + juce::String (st.name) + ")" : juce::String())
                                           + ".\nPick a style to start again from one.",
                       juce::dontSendNotification);

    const int barChoices[4] = { 1, 2, 4, 8 };
    for (int i = 0; i < 4; ++i)
        barBtns[i].setToggleState (pat.bars.load() == barChoices[i], juce::dontSendNotification);
    resolutionBox.setSelectedId (pat.resolution.load() + 1, juce::dontSendNotification);
    if (! lengthSlider.isMouseButtonDown())
        lengthSlider.setValue (pat.length.load(), juce::dontSendNotification);
    ringBtn.setToggleState (pat.sustain.load(), juce::dontSendNotification);
    pickBrush (lane.brush);
    repaintViews();
}

void ChordSequencerBody::paintSummary (juce::Graphics& g, juce::Rectangle<int> area)
{
    const int p = seq.selectedPattern.load();
    const auto d = seq.snapshot (p);
    const auto s = seq.setup();

    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.setColour (col::chord);
    g.drawText (patternName (p), area.removeFromLeft (30), juce::Justification::centredLeft);

    auto style = seq.styleName (p);
    juce::String info = juce::String (kInstrumentNames[s.instrument]) + "  " + (style.isNotEmpty() ? style : juce::String ("own rhythm"));
    if (seq.muted.load()) info << "  off";
    g.setFont (juce::FontOptions (11.0f));
    g.setColour (col::dim);
    g.drawText (info, area.removeFromLeft (200), juce::Justification::centredLeft);

    juce::StringArray chords;
    for (int b = 0; b < juce::jlimit (1, kMaxBars, d.bars); ++b)
        chords.add (ChordSequencer::chordName (s, d.chords[b], d.types[b]));
    g.setColour (col::text);
    g.drawText (chords.joinIntoString (utf8 ("  \xc2\xb7  ")), area, juce::Justification::centredLeft, true);
}

void ChordSequencerBody::showEditMenu()
{
    juce::PopupMenu m;
    const int p = seq.selectedPattern.load();
    const auto d = seq.snapshot (p);
    auto done = [this] { refresh (blinkState); };

    m.addSectionHeader ("Pattern " + patternName (p));
    m.addItem ("Copy Pattern", [this, p] { chordClipboard = seq.snapshot (p); chordClipboardValid = true; });
    m.addItem ("Cut Pattern",  [this, p, done] { chordClipboard = seq.snapshot (p); chordClipboardValid = true; seq.clearPattern (p); done(); });
    m.addItem ("Paste Pattern", chordClipboardValid, false, [this, p, done] { seq.restore (p, chordClipboard); done(); });
    m.addItem ("Clear Rhythm", [this, p, done] { seq.clearPattern (p); done(); });
    m.addSeparator();
    m.addItem ("Shift Left",  [this, p, done] { seq.shiftRhythm (p, -1); done(); });
    m.addItem ("Shift Right", [this, p, done] { seq.shiftRhythm (p, +1); done(); });
    m.addItem ("Vary Rhythm", ! d.isEmpty(), false, [this, p, done] { seq.varyRhythm (p, rng); done(); });
    m.addItem ("Back to " + juce::String (kStyles[d.style].name), [this, p, s = d.style, done] { seq.applyStyle (p, s); done(); });
    m.addSeparator();
    m.addItem ("New Chords", [this, p, done] { seq.newHarmony (p, rng); done(); });
    m.addItem ("Automatic Pattern", [this, p, done] { seq.newPattern (p, rng); done(); });
    juce::PopupMenu types;
    for (int t = 0; t < kNumChordTypes; ++t)
        types.addItem (kChordTypeNames[t], [this, p, t, done] { for (auto& x : seq.patterns[(size_t) p].types) x = t; done(); });
    m.addSubMenu ("Every Bar Becomes", types);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (editBtn));
}

void ChordSequencerBody::paint (juce::Graphics& g)
{
    // The cabinet: walnut, varnished, with a brass trim.
    const auto cabinet = getLocalBounds().toFloat().reduced (6.0f, 3.0f);
    inset::fillSurface (g, cabinet, inset::Surface::wood, 7.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.08f), 0.0f, cabinet.getY(),
                                             juce::Colours::black.withAlpha (0.25f), 0.0f, cabinet.getBottom(), false));
    g.fillRoundedRectangle (cabinet, 7.0f);
    g.setColour (col::brass.withAlpha (0.6f));
    g.drawRoundedRectangle (cabinet.reduced (0.5f), 7.0f, 1.2f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (cabinet.reduced (2.0f), 6.0f, 1.0f);

    inset::paint (g, boxes, col::chord);

    paintGutterLabel (g, stripGutter, "BARS");
    paintGutterLabel (g, notesGutter, "WHAT PLAYS");
    g.setFont (juce::FontOptions (10.0f));
    g.setColour (col::ivory.withAlpha (0.6f));
    g.drawText (kInstrumentNames[seq.instrument.load()], notesGutter.withTrimmedTop (16), juce::Justification::topLeft, false);
    g.drawText ("C3 = middle C", notesGutter, juce::Justification::bottomLeft, false);
}

void ChordSequencerBody::resized()
{
    boxes.clear();
    const int boxY = 10, boxH = 122, gap = 10;
    int x = 14;
    auto addBox = [&] (int inner, const char* title, inset::Surface surface)
    {
        boxes.push_back ({ { x, boxY, inner + 2 * inset::pad, boxH }, title, surface });
        x += inner + 2 * inset::pad + gap;
        return inset::content (boxes.back().bounds);
    };

    patternSelector.setBounds (addBox (PatternSelector::innerWidth, "PATTERN", inset::Surface::ebony));

    auto inst = addBox (110, "INSTRUMENT", inset::Surface::ebony);
    instrumentBtns[0].setBounds (inst.getX(), inst.getY(), 110, 44);
    instrumentBtns[1].setBounds (inst.getX(), inst.getY() + 50, 110, 44);

    auto ton = addBox (160, "TONALITY", inset::Surface::ebony);
    keyLbl.setBounds (ton.getX(), ton.getY(), 40, 24);
    keyBox.setBounds (ton.getX() + 44, ton.getY(), 116, 24);
    modeBox.setBounds (ton.getX(), ton.getY() + 30, 160, 24);
    octLbl.setBounds (ton.getX(), ton.getY() + 66, 52, 24);
    octaveSlider.setBounds (ton.getX() + 56, ton.getY() + 66, 104, 24);

    constexpr int knobW = 54;
    auto feel = addBox (5 * knobW, "FEEL", inset::Surface::aluminium);
    juce::Slider* knobs[] = { &velKnob, &gateKnob, &strumKnob, &swingKnob, &humanKnob };
    juce::Label* labels[] = { &velLbl, &gateLbl, &strumLbl, &swingLbl, &humanLbl };
    for (int i = 0; i < 5; ++i)
    {
        labels[i]->setBounds (feel.getX() + i * knobW, feel.getY(), knobW, 14);
        knobs[i]->setBounds (feel.getX() + i * knobW, feel.getY() + 16, knobW, feel.getHeight() - 16);
    }

    const int toolsInner = juce::jmax (150, getWidth() - 14 - x - 2 * inset::pad);
    auto tools = addBox (toolsInner, "TOOLS", inset::Surface::ebony);
    const int third = (toolsInner - 8) / 3, half = (toolsInner - 4) / 2;
    autoBtn.setBounds (tools.getX(), tools.getY(), third, 26);
    harmonyBtn.setBounds (tools.getX() + third + 4, tools.getY(), third, 26);
    varyBtn.setBounds (tools.getX() + 2 * (third + 4), tools.getY(), toolsInner - 2 * (third + 4), 26);
    editBtn.setBounds (tools.getX(), tools.getY() + 33, half, 26);
    exportBtn.setBounds (tools.getX() + half + 4, tools.getY() + 33, half, 26);
    dragArea.setBounds (tools.getX(), tools.getY() + 66, toolsInner, 26);

    // STYLE: the techniques of the instrument on top, the styles of one below, what it does on the right.
    const int fullInner = getWidth() - 28 - 2 * inset::pad;
    boxes.push_back ({ { 14, boxY + boxH + 8, fullInner + 2 * inset::pad, 74 }, "STYLE", inset::Surface::ebony });
    auto st = inset::content (boxes.back().bounds);
    const int infoW = juce::jmin (320, st.getWidth() / 3);
    styleInfo.setBounds (st.removeFromRight (infoW));
    st.removeFromRight (10);
    for (int i = 0; i < kMaxCategories; ++i)
        categoryBtns[i].setBounds (st.getX() + i * 124, st.getY(), 120, 22);
    const int n = juce::jmax (1, (int) styleBtns.size());
    const int styleW = juce::jmin (150, (st.getWidth() - 4 * (n - 1)) / n);
    for (int i = 0; i < (int) styleBtns.size(); ++i)
        styleBtns[(size_t) i]->setBounds (st.getX() + i * (styleW + 4), st.getY() + 27, styleW, 26);

    // HARMONY & RHYTHM: chords, the notes they make and the rhythm share their x axis.
    const int bigY = boxY + boxH + 8 + 74 + 8;
    boxes.push_back ({ { 14, bigY, fullInner + 2 * inset::pad, getHeight() - 10 - bigY }, "HARMONY & RHYTHM", inset::Surface::ebony });
    auto c = inset::content (boxes.back().bounds);
    constexpr int gutter = 120, gutterGap = 6;
    const int viewX = c.getX() + gutter + gutterGap, viewW = c.getRight() - viewX;
    int y = c.getY();

    stripGutter = { c.getX(), y, gutter, 40 };
    for (int i = 0; i < 4; ++i)
        barBtns[i].setBounds (c.getX() + i * 30, y + 14, 28, 24);
    strip.setBounds (viewX, y, viewW, 40);
    y += 44;

    notesGutter = { c.getX(), y, gutter, 106 };
    noteView.setBounds (viewX, y, viewW, 106);
    y += 110;

    resolutionBox.setBounds (c.getX(), y, gutter, 24);
    lengthSlider.setBounds (c.getX(), y + 28, gutter, 24);
    lane.setBounds (viewX, y, viewW, 52);
    y += 56;

    ringBtn.setBounds (c.getX(), y, 58, 28);
    softBtn.setBounds (c.getX() + 62, y, 58, 28);
    const int count = (int) palette.size();
    const float pw = (float) (viewW - 3 * (count - 1)) / (float) count;
    for (int i = 0; i < count; ++i)
        palette[(size_t) i]->setBounds (viewX + juce::roundToInt ((float) i * (pw + 3.0f)), y, juce::roundToInt (pw), 28);
}
} // namespace sp::ui
