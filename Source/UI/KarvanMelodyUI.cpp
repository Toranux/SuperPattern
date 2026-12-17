#include "KarvanMelodyUI.h"

namespace sp::ui
{
using namespace karvan;
using namespace karvan::mel;

static PatternData melodyClipboard;          // shared by all Karvan Melody devices
static bool melodyClipboardValid = false;

namespace
{
    bool isOrnamentTool (char t) { return t == 'p' || (t != '.' && isOrnament (t)); }

    int floorDiv (int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
}

juce::Colour MelodyLanes::partColour (int part)
{
    // The same calm family as Karvan Drum.
    static const juce::Colour colours[kParts] = {
        juce::Colour (0xffc2a36d),          // lead: saffron
        juce::Colour (0xff9fb3d1),          // second voice: pale lapis
        col::karvanDrum.brighter (0.15f),   // accompaniment: turquoise
        juce::Colour (0xffb67d6c) };        // bass / drone: terracotta
    return colours[juce::jlimit (0, kParts - 1, part)];
}

//==============================================================================
// MelodyLanes
int MelodyLanes::total() const
{
    auto& p = pattern();
    return juce::jlimit (1, kMaxSteps, p.length.load() * juce::jmax (1, p.cycles.load()));
}

juce::Rectangle<float> MelodyLanes::laneBounds (int part) const
{
    const float h = (float) (getHeight() - headerHeight) / (float) kParts;
    return { 0.0f, (float) headerHeight + (float) part * h, (float) getWidth(), h };
}

juce::Range<int> MelodyLanes::degreeRange (const PatternData& d, int part) const
{
    // The lane shows the notes it has, and at least an octave around the tonic.
    const int n = kModes[d.mode].count;
    int lo = 0, hi = n;
    for (int i = 0; i < d.totalSteps(); ++i)
        if (isOnset (d.events[part][i]))
        {
            lo = juce::jmin (lo, d.degrees[part][i]);
            hi = juce::jmax (hi, d.degrees[part][i] + ((d.events[part][i] == 'C' || d.events[part][i] == 'c') ? 4 : 0));
        }
    return { lo - 1, hi + 2 };
}

int MelodyLanes::stepAt (float x) const
{
    return juce::jlimit (0, total() - 1, (int) (x / ((float) getWidth() / (float) total())));
}

float MelodyLanes::yOf (int part, int degree, juce::Range<int> range) const
{
    const auto b = laneBounds (part).reduced (0.0f, 3.0f);
    const float row = b.getHeight() / (float) juce::jmax (1, range.getLength());
    return b.getBottom() - (float) (degree - range.getStart() + 1) * row;
}

int MelodyLanes::degreeAt (int part, float y) const
{
    const auto b = laneBounds (part).reduced (0.0f, 3.0f);
    const float row = b.getHeight() / (float) juce::jmax (1, dragRange.getLength());
    return dragRange.getStart() + (int) std::floor ((b.getBottom() - y) / row);
}

void MelodyLanes::preview (int part, int degree, bool quiet)
{
    if (seq.isPlaying.load()) return;
    const auto d = seq.snapshot (seq.selectedPattern.load());
    if (d.instruments[part] < 0) return;
    const int ch = seq.splitChannels.load() ? (seq.channel.load() - 1 + part) % 16 + 1 : seq.channel.load();
    const double pitch = KarvanMelody::pitchOf (d, seq.setup(), part, degree);
    proc.previewNote (ch, juce::jlimit (0, 127, (int) std::floor (pitch + 0.5)), quiet ? 55 : 95);
}

void MelodyLanes::paint (juce::Graphics& g)
{
    const auto d = seq.snapshot (seq.selectedPattern.load());
    const auto& mode = kModes[d.mode];
    const int n = d.totalSteps();
    const int len = juce::jmax (1, d.length);
    const float cw = (float) getWidth() / (float) n;
    const auto area = getLocalBounds().toFloat();

    g.setColour (col::karvanInk);
    g.fillRoundedRectangle (area.withTrimmedTop ((float) headerHeight), 4.0f);

    for (int r = 0; r < kParts; ++r)
    {
        const auto lb = laneBounds (r);
        const auto range = degreeRange (d, r);
        const bool live = d.on[r] && d.instruments[r] >= 0;
        const auto colour = live ? partColour (r) : partColour (r).withAlpha (0.25f);
        if (r == lane)
        {
            g.setColour (partColour (r).withAlpha (0.06f));
            g.fillRect (lb);
        }
        // The tonic rows are lit; the shahed row has a faint line.
        const float row = (lb.getHeight() - 6.0f) / (float) juce::jmax (1, range.getLength());
        for (int deg = range.getStart(); deg < range.getEnd(); ++deg)
        {
            const int idx = deg - floorDiv (deg, mode.count) * mode.count;
            if (idx == 0)
            {
                g.setColour (col::karvanIvory.withAlpha (0.06f));
                g.fillRect (lb.getX(), yOf (r, deg, range), lb.getWidth(), row);
            }
            else if (idx == mode.shahed % mode.count)
            {
                g.setColour (col::karvanMelody.withAlpha (0.12f));
                g.fillRect (lb.getX(), yOf (r, deg, range) + row * 0.5f, lb.getWidth(), 1.0f);
            }
        }
        g.setColour (col::karvanGold.withAlpha (0.12f));
        g.fillRect (lb.getX(), lb.getBottom() - 0.5f, lb.getWidth(), 1.0f);

        // Notes: a bar from the onset to the end of its holds, an ornament letter on it.
        for (int i = 0; i < n; ++i)
        {
            const char ev = d.events[r][i];
            if (! isOnset (ev)) continue;
            int held = 1;
            while (i + held < n && d.events[r][i + held] == '-') ++held;
            const bool soft = ev == 'n' || ev == 'c';
            const bool chord = ev == 'C' || ev == 'c';
            const auto c = colour.withMultipliedAlpha (soft ? 0.55f : 1.0f);
            for (int k = 0; k < (chord ? 3 : 1); ++k)
            {
                const float y = yOf (r, d.degrees[r][i] + 2 * k, range);
                g.setColour (k == 0 ? c : c.withMultipliedAlpha (0.6f));
                g.fillRoundedRectangle ((float) i * cw + 1.0f, y + 0.5f, juce::jmax (3.0f, (float) held * cw - 2.0f),
                                        juce::jmax (2.0f, row - 1.0f), juce::jmin (2.0f, row * 0.4f));
            }
            if (d.ornaments[r][i] != '.')
            {
                const float y = yOf (r, d.degrees[r][i], range);
                g.setColour (col::karvanIvory.withAlpha (0.8f));
                g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
                g.drawText (juce::String::charToString ((juce::juce_wchar) d.ornaments[r][i]),
                            juce::Rectangle<float> ((float) i * cw + 1.0f, y - 11.0f, 12.0f, 10.0f), juce::Justification::centredLeft, false);
            }
        }
    }

    // Beat groups and cycles.
    for (int i = 0; i < n; ++i)
    {
        const int inCycle = i % len;
        if (! d.isGroupStart (inCycle)) continue;
        const float x = (float) i * cw;
        g.setColour (inCycle == 0 ? col::karvanGold.withAlpha (0.6f) : col::karvanGold.withAlpha (0.2f));
        g.fillRect (x, (float) headerHeight, inCycle == 0 ? 1.5f : 1.0f, area.getHeight() - (float) headerHeight);
        if (inCycle == 0)
        {
            g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
            g.setColour (col::karvanGold);
            g.drawText ("CYCLE " + juce::String (i / len + 1), juce::Rectangle<float> (x + 2.0f, 0.0f, 60.0f, (float) headerHeight),
                        juce::Justification::centredLeft, false);
        }
    }

    const int cur = seq.currentStep.load();
    if (cur >= 0 && seq.isPlaying.load())
    {
        g.setColour (col::karvanIvory.withAlpha (0.1f));
        g.fillRect ((float) (cur % n) * cw, (float) headerHeight, cw, area.getHeight() - (float) headerHeight);
    }
    g.setColour (col::karvanGold.withAlpha (0.35f));
    g.drawRoundedRectangle (area.withTrimmedTop ((float) headerHeight).reduced (0.5f), 4.0f, 1.0f);
}

void MelodyLanes::mouseDown (const juce::MouseEvent& e)
{
    const float h = (float) (getHeight() - headerHeight) / (float) kParts;
    const int newLane = juce::jlimit (0, kParts - 1, (int) ((e.position.y - (float) headerHeight) / h));
    if (newLane != lane)
    {
        lane = newLane;
        if (onLaneChange) onLaneChange();
    }
    erasing = e.mods.isAltDown() || e.mods.isPopupMenu();
    dragRange = degreeRange (seq.snapshot (seq.selectedPattern.load()), lane);
    startStep = lastStep = stepAt (e.position.x);

    auto& p = pattern();
    const auto s = (size_t) startStep;
    const char t = erasing ? '.' : tool;
    if (t == 'N' || t == 'C')
    {
        const int degree = degreeAt (lane, e.position.y);
        const bool quiet = soft || e.mods.isShiftDown();
        p.events[(size_t) lane][s] = t == 'C' ? (quiet ? 'c' : 'C') : (quiet ? 'n' : 'N');
        p.degrees[(size_t) lane][s] = degree;
        p.ornaments[(size_t) lane][s] = '.';
        preview (lane, degree, quiet);
    }
    else if (t == '-' || t == '.')
    {
        p.events[(size_t) lane][s] = t;
        p.ornaments[(size_t) lane][s] = '.';
    }
    else if (isOrnamentTool (t) && isOnset ((char) p.events[(size_t) lane][s].load()))
    {
        p.ornaments[(size_t) lane][s] = t == 'p' ? '.' : t;
    }
    repaint();
    if (onChange) onChange();
}

void MelodyLanes::mouseDrag (const juce::MouseEvent& e)
{
    auto& p = pattern();
    const int step = stepAt (e.position.x);
    const char t = erasing ? '.' : tool;
    if (t == 'N' || t == 'C')
    {
        // Right: hold the note longer. Up / down on its own step: another degree.
        if (step > startStep)
        {
            for (int i = startStep + 1; i <= step; ++i) p.events[(size_t) lane][(size_t) i] = '-';
            for (int i = step + 1; i <= lastStep; ++i)
                if (p.events[(size_t) lane][(size_t) i].load() == '-') p.events[(size_t) lane][(size_t) i] = '.';
        }
        else
        {
            const int degree = degreeAt (lane, e.position.y);
            if (degree != p.degrees[(size_t) lane][(size_t) startStep].load())
            {
                p.degrees[(size_t) lane][(size_t) startStep] = degree;
                preview (lane, degree, true);
            }
        }
    }
    else if (step != lastStep)
    {
        if (t == '-' || t == '.') { p.events[(size_t) lane][(size_t) step] = t; p.ornaments[(size_t) lane][(size_t) step] = '.'; }
        else if (isOrnamentTool (t) && isOnset ((char) p.events[(size_t) lane][(size_t) step].load()))
            p.ornaments[(size_t) lane][(size_t) step] = t == 'p' ? '.' : t;
    }
    lastStep = juce::jmax (lastStep, step);
    repaint();
    if (onChange) onChange();
}

//==============================================================================
/** Where the notes go: quarter tones, pitch bend range, channels and the octave of each part. */
class OutputPanel : public juce::Component
{
public:
    explicit OutputPanel (KarvanMelody& d) : seq (d)
    {
        setLookAndFeel (&lookAndFeel);
        micro.setButtonText ("Quarter tones (pitch bend)");
        micro.setTooltip ("Koron, half-flats and commas as a pitch bend before each note. Off: the nearest semitone.");
        micro.setToggleState (seq.microtones.load(), juce::dontSendNotification);
        micro.onClick = [this] { seq.microtones = ! seq.microtones.load(); micro.setToggleState (seq.microtones.load(), juce::dontSendNotification); };
        split.setButtonText ("Split channels");
        split.setTooltip ("Each part on its own channel (needed for quarter tones): lead = the device channel, second +1, accompaniment +2, bass +3");
        split.setToggleState (seq.splitChannels.load(), juce::dontSendNotification);
        split.onClick = [this] { seq.splitChannels = ! seq.splitChannels.load(); split.setToggleState (seq.splitChannels.load(), juce::dontSendNotification); refreshChannels(); };
        styleLabel (bendLbl, "BEND RANGE");
        bend.setSliderStyle (juce::Slider::IncDecButtons);
        bend.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 40, 22);
        bend.setRange (1, 24, 1);
        bend.setValue (seq.bendRange.load(), juce::dontSendNotification);
        bend.setTooltip ("Your synth's pitch bend range in semitones (most use 2). It must match for quarter tones in tune.");
        bend.onValueChange = [this] { seq.bendRange = (int) bend.getValue(); };
        for (juce::Component* c : { (juce::Component*) &micro, (juce::Component*) &split, (juce::Component*) &bendLbl, (juce::Component*) &bend })
            addAndMakeVisible (c);
        for (int r = 0; r < kParts; ++r)
        {
            auto& row = rows[(size_t) r];
            styleLabel (row.name, juce::String (kRoleNames[r]).toUpperCase());
            row.name.setColour (juce::Label::textColourId, MelodyLanes::partColour (r));
            row.octave.setSliderStyle (juce::Slider::IncDecButtons);
            row.octave.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 40, 22);
            row.octave.setRange (-2, 2, 1);
            row.octave.textFromValueFunction = [] (double v) { return (v > 0 ? "+" : "") + juce::String ((int) v) + " oct"; };
            row.octave.setValue (seq.octaves[(size_t) r].load(), juce::dontSendNotification);
            row.octave.onValueChange = [this, r] { seq.octaves[(size_t) r] = (int) rows[(size_t) r].octave.getValue(); };
            addAndMakeVisible (row.name);
            addAndMakeVisible (row.octave);
            addAndMakeVisible (row.channel);
        }
        refreshChannels();
        setSize (420, 92 + kParts * 30);
    }

    ~OutputPanel() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::karvanBg);
        g.setColour (col::karvanGold.withAlpha (0.4f));
        g.drawRect (getLocalBounds(), 1);
    }

    void resized() override
    {
        micro.setBounds (10, 10, 220, 24);
        split.setBounds (240, 10, 170, 24);
        bendLbl.setBounds (10, 44, 100, 24);
        bend.setBounds (110, 44, 120, 24);
        for (int r = 0; r < kParts; ++r)
        {
            auto& row = rows[(size_t) r];
            const int y = 84 + r * 30;
            row.name.setBounds (10, y, 140, 24);
            row.octave.setBounds (150, y, 130, 24);
            row.channel.setBounds (290, y, 120, 24);
        }
    }

private:
    void refreshChannels()
    {
        for (int r = 0; r < kParts; ++r)
        {
            const int ch = seq.splitChannels.load() ? (seq.channel.load() - 1 + r) % 16 + 1 : seq.channel.load();
            rows[(size_t) r].channel.setText ("channel " + juce::String (ch), juce::dontSendNotification);
        }
    }

    struct Row { juce::Label name, channel; juce::Slider octave; };
    KarvanLookAndFeel lookAndFeel { col::karvanMelody };   // first: the children are gone before it
    KarvanMelody& seq;
    juce::ToggleButton micro, split;
    juce::Label bendLbl;
    juce::Slider bend;
    std::array<Row, kParts> rows;
};

//==============================================================================
// Body
KarvanMelodyBody::KarvanMelodyBody (SuperPatternProcessor& p, KarvanMelody& d)
    : proc (p), seq (d),
      patternSelector (d.selectedPattern, d.pendingPattern, d.muted,
                       [&d] (int i) { d.requestPattern (i); }, col::karvanGold, col::karvanMelody),
      browser (*this, col::karvanMelody, [this] (int style) { seq.applyStyle (selected(), style); refresh (blinkState); }),
      dragArea ([this]
      {
          const int pi = selected();
          auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (fileName (pi));
          return seq.writeMidiFile (pi, proc.currentBpm.load(), f);
      }),
      lanes (p, d)
{
    setLookAndFeel (&lookAndFeel);
    auto onLooks = [this] { refresh (blinkState); };

    patternSelector.onChange = onLooks;
    addAndMakeVisible (patternSelector);

    browser.describe = [this] (int style)
    {
        const auto& st = kStyles[style];
        const auto& m = kModes[juce::jlimit (0, kNumModes - 1, pattern().mode.load())];
        juce::StringArray players;
        for (int r = 0; r < kParts; ++r)
            if (pattern().instruments[(size_t) r].load() >= 0)
                players.add (kInstruments[pattern().instruments[(size_t) r].load()].name);
        return juce::String (st.name) + "   " + st.meter + "   " + juce::String (st.tempoLo) + "-" + juce::String (st.tempoHi) + " BPM\n"
             + juce::String (m.name) + " (" + m.family + "): " + m.help + "\n" + players.joinIntoString (", ");
    };

    // FEEL
    auto knob = [this] (juce::Slider& s, juce::Label& l, const char* name, double lo, double hi, const char* suffix, const char* tip)
    {
        styleKnob (s, lo, hi, 1, suffix);
        s.setTooltip (tip);
        addAndMakeVisible (s);
        styleLabel (l, name);
        addAndMakeVisible (l);
    };
    knob (velKnob, velLbl, "VELOCITY", 1, 127, "", "Velocity of a normal note (soft notes play at 62%)");
    knob (ornKnob, ornLbl, "ORNAMENTS", 0, 100, "%", "How many of the written ornaments play: 0 = plain notes");
    knob (swingKnob, swingLbl, "SWING", 0, 100, "%", "Swing of this pattern");
    knob (humanKnob, humanLbl, "HUMAN", 0, 100, "%", "Small changes of timing and velocity, the same on every pass");
    knob (gateKnob, gateLbl, "GATE", 10, 100, "%", "Note length: 100% = legato");
    knob (speedKnob, speedLbl, "SPEED", 4, 24, "", "Notes per beat of trills and tremolos");
    velKnob.onValueChange   = [this] { seq.velocity = (int) velKnob.getValue(); };
    ornKnob.onValueChange   = [this] { seq.ornaments = (float) ornKnob.getValue() / 100.0f; };
    swingKnob.onValueChange = [this] { pattern().swing = (float) swingKnob.getValue() / 100.0f; };
    humanKnob.onValueChange = [this] { seq.humanize = (float) humanKnob.getValue() / 100.0f; };
    gateKnob.onValueChange  = [this] { seq.gate = (float) gateKnob.getValue() / 100.0f; };
    speedKnob.onValueChange = [this] { seq.speed = (int) speedKnob.getValue(); };

    // TOOLS
    generateBtn.setTooltip ("Automatic: write the whole melody again (a new variation of the style, mode, section and complexity)");
    generateBtn.setColour (juce::TextButton::buttonOnColourId, col::karvanGold);
    generateBtn.setToggleState (true, juce::dontSendNotification);
    generateBtn.onClick = [this, onLooks] { generateBtn.setToggleState (true, juce::dontSendNotification); seq.generateNew (selected(), rng); onLooks(); };
    varyBtn.setTooltip ("Change a few notes and ornaments; the phrase ends stay");
    varyBtn.onClick = [this, onLooks] { seq.vary (selected(), rng); onLooks(); };
    editBtn.onClick = [this] { showEditMenu(); };
    outputBtn.setTooltip ("Quarter tones, pitch bend range, one channel per part, octave of each part");
    outputBtn.onClick = [this] { showOutput(); };
    exportBtn.onClick = [this]
    {
        const int pi = selected();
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
    dragArea.colour = col::karvanMelody;
    for (juce::Component* c : { (juce::Component*) &generateBtn, (juce::Component*) &varyBtn, (juce::Component*) &editBtn,
                                (juce::Component*) &outputBtn, (juce::Component*) &exportBtn, (juce::Component*) &dragArea })
        addAndMakeVisible (c);

    // ARRANGEMENT
    static const char* sectionTips[kNumSections] = {
        "Phrases that ask and answer; the last one comes home",
        "Busier and higher, more ornaments",
        "The last cycle ends in a run that lands home",
        "One long note, then a run back in",
        "Accompaniment and drone first; the lead comes in with long sliding notes (like a taqsim or an alap)",
        "A cadence to the stop note, everyone together, then silence" };
    for (int i = 0; i < kNumSections; ++i)
    {
        sectionBtns[i].setButtonText (kSectionNames[i]);
        sectionBtns[i].setTooltip (sectionTips[i]);
        sectionBtns[i].onClick = [this, i, onLooks] { pattern().section = i; seq.regenerate (selected()); onLooks(); };
        addAndMakeVisible (sectionBtns[i]);
    }
    for (int i = 0; i < 3; ++i)
    {
        const int n = kCycleChoices[i];
        cycleBtns[i].setButtonText (juce::String (n));
        cycleBtns[i].setTooltip ("Write the cycle out " + juce::String (n) + (n == 1 ? " time" : " times"));
        cycleBtns[i].onClick = [this, n, onLooks] { pattern().cycles = n; seq.regenerate (selected()); onLooks(); };
        addAndMakeVisible (cycleBtns[i]);
    }
    complexitySlider.setSliderStyle (juce::Slider::LinearHorizontal);
    complexitySlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 20);
    complexitySlider.setRange (0, 100, 1);
    complexitySlider.setTextValueSuffix ("%");
    complexitySlider.setTooltip ("How busy the generator plays: more notes, ornaments and sequences");
    complexitySlider.onValueChange = [this] { pattern().complexity = (float) complexitySlider.getValue() / 100.0f; seq.regenerate (selected()); lanes.repaint(); };
    addAndMakeVisible (complexitySlider);

    // TONALITY: the modes grouped by tradition.
    for (int r = 0; r < kNumRegions; ++r)
    {
        bool any = false;
        for (int m = 0; m < kNumModes; ++m)
            if (kModes[m].region == r)
            {
                if (! any) modeBox.addSectionHeading (kRegions[r].name);
                any = true;
                modeBox.addItem (juce::String (kModes[m].name) + "  (" + kModes[m].family + ")", m + 1);
            }
    }
    modeBox.setTooltip ("The mode: dastgah, avaz, maqam, makam, dromos, mugham, maqom or raga. Changing it writes the melody again.");
    modeBox.onChange = [this, onLooks] { pattern().mode = modeBox.getSelectedId() - 1; seq.regenerate (selected()); onLooks(); };
    for (int k = 0; k < 12; ++k)
        keyBox.addItem (juce::MidiMessage::getMidiNoteName (k, true, false, 3), k + 1);
    keyBox.setTooltip ("The tonic");
    keyBox.onChange = [this, onLooks] { seq.key = keyBox.getSelectedId() - 1; onLooks(); };
    octaveSlider.setSliderStyle (juce::Slider::IncDecButtons);
    octaveSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 36, 22);
    octaveSlider.setRange (-2, 2, 1);
    octaveSlider.textFromValueFunction = [] (double v) { return v > 0 ? "+" + juce::String ((int) v) : juce::String ((int) v); };
    octaveSlider.setTooltip ("Register of every part, in octaves");
    octaveSlider.onValueChange = [this] { seq.octave = (int) octaveSlider.getValue(); };
    addAndMakeVisible (modeBox);
    addAndMakeVisible (keyBox);
    addAndMakeVisible (octaveSlider);

    // ENSEMBLE
    for (int r = 0; r < kParts; ++r)
    {
        partBtns[r].setButtonText (juce::String (kRoleNames[r]).toUpperCase());
        partBtns[r].setColour (juce::TextButton::buttonOnColourId, MelodyLanes::partColour (r));
        partBtns[r].setTooltip ("This part on / off");
        partBtns[r].onClick = [this, r, onLooks] { auto& on = pattern().on[(size_t) r]; on = ! on.load(); lanes.lane = r; onLooks(); };
        addAndMakeVisible (partBtns[r]);

        instrumentBoxes[r].setTooltip ("The instrument of this part: its register, and whether it plays the tremolo");
        instrumentBoxes[r].onChange = [this, r, onLooks]
        {
            pattern().instruments[(size_t) r] = instrumentBoxes[r].getSelectedId() - 2;
            lanes.lane = r;
            onLooks();
        };
        addAndMakeVisible (instrumentBoxes[r]);

        auto& lv = levelKnobs[r];
        lv.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        lv.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        lv.setRange (0, 100, 1);
        lv.setTooltip ("Level of this part");
        lv.onValueChange = [this, r] { seq.levels[(size_t) r] = (float) levelKnobs[r].getValue() / 100.0f; };
        addAndMakeVisible (lv);
    }
    fillInstruments();
    lanes.onChange = [this] { lanes.repaint(); };
    lanes.onLaneChange = [this] { lanes.repaint(); };
    lanes.setTooltip ("Paint with the tool below. A note: click, drag right to hold it, up or down for another degree. Shift: soft. Alt or right-drag: rest.");
    addAndMakeVisible (lanes);

    softBtn.setTooltip ("Paint soft notes. Shift does the same while painting.");
    softBtn.onClick = [this] { softBtn.setToggleState (! softBtn.getToggleState(), juce::dontSendNotification); lanes.soft = softBtn.getToggleState(); };
    addAndMakeVisible (softBtn);
    const std::pair<char, const char*> tools[] = {
        { 'N', "Note" }, { 'C', "Chord" }, { '-', "Hold" }, { '.', "Rest" }, { 'p', "Plain" },
        { 'g', "Grace" }, { 't', "Trill" }, { 'm', "Mordent" }, { 's', "Slide" }, { 'r', "Tremolo" }, { 'l', "Chrom" } };
    static const char* tips[] = {
        "A note: click a degree, drag right to hold it", "A chord: the degree with the mode's 3rd and 5th (accompaniment)",
        "The note before goes on", "Silence", "Take the ornament off a note",
        "Grace note from above (kan, tahrir)", "Trill with the degree above", "Mordent: the note, the one below, the note",
        "Slide into the note from below (meend, a pitch bend)", "Tremolo: the note repeated (the riz of santur, tar, oud)",
        "Chromatic: a semitone under the degree above (the lower neighbour of dance songs, G# under A)" };
    for (int i = 0; i < (int) (sizeof (tools) / sizeof (tools[0])); ++i)
    {
        auto b = std::make_unique<MelodyToolButton> (tools[i].first, tools[i].second);
        b->setTooltip (tips[i]);
        b->onClick = [this, t = tools[i].first] { pickTool (t); };
        addAndMakeVisible (*b);
        palette.push_back (std::move (b));
    }

    velKnob.setValue (seq.velocity.load(), juce::dontSendNotification);
    ornKnob.setValue (seq.ornaments.load() * 100.0, juce::dontSendNotification);
    swingKnob.setValue (pattern().swing.load() * 100.0, juce::dontSendNotification);
    humanKnob.setValue (seq.humanize.load() * 100.0, juce::dontSendNotification);
    gateKnob.setValue (seq.gate.load() * 100.0, juce::dontSendNotification);
    speedKnob.setValue (seq.speed.load(), juce::dontSendNotification);
    pickTool ('N');
    refresh (0);
}

KarvanMelodyBody::~KarvanMelodyBody()
{
    setLookAndFeel (nullptr);
}

void KarvanMelodyBody::fillInstruments()
{
    for (int r = 0; r < kParts; ++r)
    {
        auto& box = instrumentBoxes[r];
        box.clear (juce::dontSendNotification);
        box.addItem ("None", 1);
        for (int i = 0; i < kNumInstruments; ++i)
            if ((kInstruments[i].roles >> r & 1u) != 0)
                box.addItem (kInstruments[i].name, i + 2);
    }
}

juce::String KarvanMelodyBody::fileName (int p) const
{
    return juce::File::createLegalFileName (seq.name).replaceCharacter (' ', '_') + "_" + timeline::patternName (p) + ".mid";
}

void KarvanMelodyBody::pickTool (char t)
{
    lanes.tool = t;
    for (auto& b : palette)
        b->setToggleState (b->tool == t, juce::dontSendNotification);
}

void KarvanMelodyBody::refresh (int blink)
{
    blinkState = blink;
    auto& pat = pattern();
    patternSelector.refresh (blink);
    browser.show (pat.style.load(), selected());

    auto follow = [] (juce::Slider& s, double v) { if (! s.isMouseButtonDown()) s.setValue (v, juce::dontSendNotification); };
    follow (velKnob, seq.velocity.load());
    follow (ornKnob, juce::roundToInt (seq.ornaments.load() * 100.0f));
    follow (swingKnob, juce::roundToInt (pat.swing.load() * 100.0f));
    follow (humanKnob, juce::roundToInt (seq.humanize.load() * 100.0f));
    follow (gateKnob, juce::roundToInt (seq.gate.load() * 100.0f));
    follow (speedKnob, seq.speed.load());
    follow (complexitySlider, juce::roundToInt (pat.complexity.load() * 100.0f));
    follow (octaveSlider, seq.octave.load());

    for (int i = 0; i < kNumSections; ++i)
        sectionBtns[i].setToggleState (pat.section.load() == i, juce::dontSendNotification);
    for (int i = 0; i < 3; ++i)
    {
        const int n = kCycleChoices[i];
        cycleBtns[i].setToggleState (pat.cycles.load() == n, juce::dontSendNotification);
        cycleBtns[i].setEnabled (n * pat.length.load() <= kMaxSteps);
    }
    modeBox.setSelectedId (pat.mode.load() + 1, juce::dontSendNotification);
    keyBox.setSelectedId (seq.key.load() + 1, juce::dontSendNotification);
    for (int r = 0; r < kParts; ++r)
    {
        partBtns[r].setToggleState (pat.on[(size_t) r].load(), juce::dontSendNotification);
        instrumentBoxes[r].setSelectedId (pat.instruments[(size_t) r].load() + 2, juce::dontSendNotification);
        follow (levelKnobs[r], juce::roundToInt (seq.levels[(size_t) r].load() * 100.0f));
    }
    lanes.repaint();
    repaint (scaleArea);
}

void KarvanMelodyBody::paintSummary (juce::Graphics& g, juce::Rectangle<int> area)
{
    const int p = selected();
    const auto d = seq.snapshot (p);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.setColour (col::karvanMelody);
    g.drawText (timeline::patternName (p), area.removeFromLeft (30), juce::Justification::centredLeft);
    juce::String info = juce::String (kStyles[d.style].name) + "  " + kStyles[d.style].meter + "  "
                      + juce::MidiMessage::getMidiNoteName (seq.key.load(), true, false, 3) + " " + kModes[d.mode].name
                      + "  " + kSectionNames[d.section];
    if (seq.muted.load()) info << "  off";
    g.setFont (juce::FontOptions (11.0f));
    g.setColour (col::text);
    g.drawText (info, area, juce::Justification::centredLeft, true);
}

void KarvanMelodyBody::showEditMenu()
{
    juce::PopupMenu m;
    const int p = selected();
    const auto d = seq.snapshot (p);
    auto done = [this] { refresh (blinkState); };

    m.addSectionHeader ("Pattern " + timeline::patternName (p));
    m.addItem ("Copy Pattern", [this, p] { melodyClipboard = seq.snapshot (p); melodyClipboardValid = true; });
    m.addItem ("Cut Pattern",  [this, p, done] { melodyClipboard = seq.snapshot (p); melodyClipboardValid = true; seq.clearPattern (p); done(); });
    m.addItem ("Paste Pattern", melodyClipboardValid, false, [this, p, done] { seq.restore (p, melodyClipboard); browser.show (pattern().style.load(), -2); done(); });
    m.addItem ("Clear", [this, p, done] { seq.clearPattern (p); done(); });
    m.addSeparator();
    m.addItem ("Shift Left",  [this, p, done] { seq.shiftPattern (p, -1); done(); });
    m.addItem ("Shift Right", [this, p, done] { seq.shiftPattern (p, +1); done(); });
    m.addItem ("Up a Degree",   [this, p, done] { seq.transpose (p, 1); done(); });
    m.addItem ("Down a Degree", [this, p, done] { seq.transpose (p, -1); done(); });
    m.addItem ("Vary", ! d.isEmpty(), false, [this, p, done] { seq.vary (p, rng); done(); });
    m.addItem ("Write Again (undo my edits)", [this, p, done] { seq.regenerate (p); done(); });
    m.addItem ("Mode and Instruments of the Style", [this, p, done]
    {
        auto x = seq.snapshot (p);
        const auto notes = x;
        KarvanMelody::applyStyle (x, x.style, true);
        std::memcpy (x.events, notes.events, sizeof (x.events));
        std::memcpy (x.degrees, notes.degrees, sizeof (x.degrees));
        std::memcpy (x.ornaments, notes.ornaments, sizeof (x.ornaments));
        seq.restore (p, x);
        done();
    });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (editBtn));
}

void KarvanMelodyBody::showOutput()
{
    juce::CallOutBox::launchAsynchronously (std::make_unique<OutputPanel> (seq), outputBtn.getScreenBounds(), nullptr);
}

void KarvanMelodyBody::paint (juce::Graphics& g)
{
    if (backdrop.isValid())
        g.drawImageAt (backdrop, 0, 0);
    for (auto& b : boxes)
        karvanlook::paintBox (g, b, col::karvanMelody);

    // The notes of the mode in the chosen key (on the ensemble's title line), quarter tones in cents.
    const auto d = seq.snapshot (selected());
    const auto s = seq.setup();
    juce::StringArray names;
    for (int i = 0; i < kModes[d.mode].count; ++i)
        names.add (KarvanMelody::pitchName (KarvanMelody::pitchOf (d, s, 0, i)));
    g.setFont (juce::FontOptions (10.0f));
    g.setColour (col::karvanIvory.withAlpha (0.6f));
    g.drawText (names.joinIntoString ("  "), scaleArea, juce::Justification::centredLeft, true);
}

void KarvanMelodyBody::resized()
{
    boxes.clear();
    const int left = 20, right = getWidth() - 20, gap = 10;
    int x = left;
    auto addBox = [&] (int y, int h, int inner, const char* title)
    {
        boxes.push_back ({ { x, y, inner + 2 * inset::pad, h }, title, inset::Surface::dark });
        x += inner + 2 * inset::pad + gap;
        return inset::content (boxes.back().bounds);
    };

    // Row 1: pattern, region, feel, tools.
    const int y1 = 16, h1 = 120;
    patternSelector.setBounds (addBox (y1, h1, PatternSelector::innerWidth, "PATTERN"));
    browser.layoutRegions (addBox (y1, h1, 340, "REGION"));
    constexpr int knobW = 52;
    auto feel = addBox (y1, h1, 6 * knobW, "FEEL");
    juce::Slider* knobs[] = { &velKnob, &ornKnob, &swingKnob, &humanKnob, &gateKnob, &speedKnob };
    juce::Label* labels[] = { &velLbl, &ornLbl, &swingLbl, &humanLbl, &gateLbl, &speedLbl };
    for (int i = 0; i < 6; ++i)
    {
        labels[i]->setBounds (feel.getX() + i * knobW - 2, feel.getY(), knobW + 4, 14);
        knobs[i]->setBounds (feel.getX() + i * knobW, feel.getY() + 16, knobW, feel.getHeight() - 16);
    }
    const int toolsInner = juce::jmax (180, right - x - 2 * inset::pad);
    auto tools = addBox (y1, h1, toolsInner, "TOOLS");
    const int half = (toolsInner - 4) / 2, third = (toolsInner - 8) / 3;
    generateBtn.setBounds (tools.getX(), tools.getY(), half, 26);
    varyBtn.setBounds (tools.getX() + half + 4, tools.getY(), toolsInner - half - 4, 26);
    editBtn.setBounds (tools.getX(), tools.getY() + 32, third, 26);
    outputBtn.setBounds (tools.getX() + third + 4, tools.getY() + 32, third, 26);
    exportBtn.setBounds (tools.getX() + 2 * (third + 4), tools.getY() + 32, toolsInner - 2 * (third + 4), 26);
    dragArea.setBounds (tools.getX(), tools.getY() + 64, toolsInner, 26);

    // Row 2: the rhythm.
    const int y2 = y1 + h1 + 8, h2 = 100, fullInner = right - left - 2 * inset::pad;
    x = left;
    browser.layoutStyles (addBox (y2, h2, fullInner, "STYLE"));

    // Row 3: how the generator writes it, and the mode.
    const int y3 = y2 + h2 + 8, h3 = 52;
    x = left;
    auto sec = addBox (y3, h3, 6 * 78 + 5 * 4, "SECTION");
    for (int i = 0; i < kNumSections; ++i)
        sectionBtns[i].setBounds (sec.getX() + i * 82, sec.getY(), 78, 28);
    auto cyc = addBox (y3, h3, 3 * 34 + 2 * 4, "CYCLES");
    for (int i = 0; i < 3; ++i)
        cycleBtns[i].setBounds (cyc.getX() + i * 38, cyc.getY(), 34, 28);
    auto cx = addBox (y3, h3, 170, "COMPLEXITY");
    complexitySlider.setBounds (cx.withHeight (28));
    const int tonInner = juce::jmax (300, right - x - 2 * inset::pad);
    auto ton = addBox (y3, h3, tonInner, "MODE");
    const int modeW = tonInner - 60 - 100 - 8;
    modeBox.setBounds (ton.getX(), ton.getY() + 2, modeW, 24);
    keyBox.setBounds (ton.getX() + modeW + 4, ton.getY() + 2, 60, 24);
    octaveSlider.setBounds (ton.getX() + modeW + 68, ton.getY() + 2, tonInner - modeW - 68, 24);

    // Row 4: the ensemble.
    const int y4 = y3 + h3 + 8;
    x = left;
    auto en = addBox (y4, getHeight() - 16 - y4, fullInner, "ENSEMBLE");
    constexpr int gutter = 226, paletteH = 30;
    const int lanesX = en.getX() + gutter + 6, lanesW = en.getRight() - lanesX;
    const int lanesH = en.getHeight() - paletteH - 6;
    lanes.setBounds (lanesX, en.getY(), lanesW, lanesH);
    const float rowH = (float) (lanesH - MelodyLanes::headerHeight) / (float) kParts;
    for (int r = 0; r < kParts; ++r)
    {
        const int ry = en.getY() + MelodyLanes::headerHeight + juce::roundToInt ((float) r * rowH);
        const int rh = juce::jmin (34, juce::roundToInt (rowH) - 6);
        const int cy = ry + (juce::roundToInt (rowH) - rh) / 2;
        partBtns[r].setBounds (en.getX(), cy, 88, rh);
        instrumentBoxes[r].setBounds (en.getX() + 92, cy, 100, rh);
        levelKnobs[r].setBounds (en.getX() + 196, cy - 2, 30, rh + 4);
    }
    const int py = en.getBottom() - paletteH;
    scaleArea = boxes.back().bounds.withHeight (inset::titleHeight + 2).withTrimmedLeft (100).withWidth (520);
    softBtn.setBounds (en.getX() + gutter - 76, py, 76, paletteH);
    const int count = (int) palette.size();
    const float bw = (float) (lanesW - 3 * (count - 1)) / (float) count;
    for (int i = 0; i < count; ++i)
        palette[(size_t) i]->setBounds (lanesX + juce::roundToInt ((float) i * (bw + 3.0f)), py, juce::roundToInt (bw), paletteH);

    backdrop = karvanlook::makeBackdrop (getWidth(), getHeight(), col::karvanMelody);
}
} // namespace sp::ui
