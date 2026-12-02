#include "DrumSequencerUI.h"

namespace sp::ui
{
using namespace drum;

// Parses "A4", "C#3", "Db2", "C-1", "60" or "C1 (36)". Octaves match the display (middle C = C3).
static int parseNote (const juce::String& text, int fallback)
{
    auto t = text.trim();
    if (t.containsChar ('('))                       // "C1 (36)" -> use the number
        return juce::jlimit (0, 127, t.fromFirstOccurrenceOf ("(", false, false).getIntValue());
    if (t.isEmpty()) return fallback;
    if (t.containsOnly ("0123456789"))
        return juce::jlimit (0, 127, t.getIntValue());

    static const int base[] = { 9, 11, 0, 2, 4, 5, 7 };   // A B C D E F G
    const auto letter = juce::CharacterFunctions::toUpperCase (t[0]);
    if (letter < 'A' || letter > 'G') return fallback;
    int pc = base[letter - 'A'];
    int i = 1;
    for (; i < t.length(); ++i)
    {
        if (t[i] == '#' || t[i] == 's' || t[i] == 'S') ++pc;
        else if (t[i] == 'b') --pc;
        else break;
    }
    const auto octaveText = t.substring (i).trim();
    if (octaveText.isEmpty() || ! octaveText.containsOnly ("-0123456789")) return fallback;
    const int octave = octaveText.getIntValue();
    return juce::jlimit (0, 127, (octave + 2) * 12 + pc);
}

static PatternData clipboard;      // shared by all drum sequencers
static bool clipboardValid = false;

//==============================================================================
// StepGrid
drum::Step& StepGrid::stepAt (int cell) const
{
    return seq.patterns[(size_t) seq.selectedPattern.load()].steps[(size_t) lane][(size_t) (page * kPageSize + cell)];
}

juce::Rectangle<float> StepGrid::cellBounds (int i) const
{
    const float w = getWidth() / (float) kPageSize;
    const float ledH = 14.0f, numH = 14.0f;
    return { i * w + 3.0f, ledH + 2.0f, w - 6.0f, getHeight() - ledH - numH - 4.0f };
}

juce::Rectangle<float> StepGrid::ledBounds (int i) const
{
    const float w = getWidth() / (float) kPageSize;
    return juce::Rectangle<float> (10.0f, 6.0f).withCentre ({ i * w + w * 0.5f, 7.0f });
}

int StepGrid::hit (juce::Point<float> p, bool& onLed) const
{
    onLed = p.y < 15.0f;
    return juce::jlimit (0, kPageSize - 1, (int) (p.x / (getWidth() / (float) kPageSize)));
}

int StepGrid::headOf (int s) const
{
    for (int j = s; j >= 0; --j)
    {
        auto& st = step (j);
        if (st.level.load() != Off) return j;
        if (! st.tie.load()) return -1;
    }
    return -1;
}

void StepGrid::eraseNote (int head)
{
    step (head).level = (uint8_t) Off;
    step (head).flam = false;
    step (head).tie = false;
    for (int j = head + 1; j < kMaxSteps && step (j).tie.load() && step (j).level.load() == Off; ++j)
        step (j).tie = false;
}

void StepGrid::paint (juce::Graphics& g)
{
    auto& pat = pattern();
    const int length = pat.length.load();
    const int playing = seq.currentStep.load();
    const float w = getWidth() / (float) kPageSize;

    auto colourFor = [] (uint8_t lvl)
    {
        return lvl == Hard ? col::hard : lvl == Medium ? col::medium : lvl == Soft ? col::soft : col::stepOff;
    };

    for (int i = 0; i < kPageSize; ++i)
    {
        const int s = page * kPageSize + i;
        auto& st = pat.steps[(size_t) lane][(size_t) s];
        const auto lvl = st.level.load();
        const bool inRange = s < length;
        auto r = cellBounds (i);

        const int head = lvl == Off && st.tie.load() ? headOf (s) : -1;
        if (head >= 0)
        {
            // Tied step: continues the note, drawn joined to the step on its left.
            auto c = colourFor (pat.steps[(size_t) lane][(size_t) head].level.load()).darker (0.25f);
            if (! inRange) c = c.withMultipliedAlpha (0.3f);
            g.setColour (c);
            auto joined = r.withLeft (i == 0 ? r.getX() : r.getX() - 8.0f).reduced (0.0f, r.getHeight() * 0.18f);
            g.fillRoundedRectangle (joined, 4.0f);
        }
        else
        {
            juce::Colour c = colourFor (lvl);
            if (lvl == Off && (i / 4) % 2 == 0) c = c.brighter (0.06f);
            if (! inRange) c = c.withMultipliedAlpha (0.3f);
            g.setColour (c);
            g.fillRoundedRectangle (r, 5.0f);

            // A note that continues: draw a bridge into the next cell.
            if (lvl != Off && s + 1 < kMaxSteps && i + 1 < kPageSize
                && pat.steps[(size_t) lane][(size_t) (s + 1)].tie.load()
                && pat.steps[(size_t) lane][(size_t) (s + 1)].level.load() == Off)
            {
                g.setColour (c.darker (0.25f));
                g.fillRect (r.withLeft (r.getRight() - 2.0f).withWidth (8.0f).reduced (0.0f, r.getHeight() * 0.18f));
            }
        }

        if (s == playing)
        {
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.drawRoundedRectangle (r.reduced (1.0f), 5.0f, 2.5f);
        }

        g.setColour (st.flam.load() ? col::flamLed : col::stepOff);
        g.fillEllipse (ledBounds (i));

        g.setColour (inRange ? col::dim : col::dim.withAlpha (0.35f));
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (juce::String (s + 1), juce::Rectangle<float> (i * w, (float) getHeight() - 14.0f, w, 14.0f),
                    juce::Justification::centred);
    }
}

void StepGrid::apply (int cell)
{
    const int s = page * kPageSize + cell;
    auto& st = step (s);
    switch (paintMode)
    {
        case Paint::Set:
            if (st.tie.load()) { const int h = headOf (s); if (h >= 0) eraseNote (h); }
            st.tie = false;
            st.level = paintLevel;
            if (flamMode) st.flam = true;
            break;
        case Paint::Erase:
        {
            const int h = headOf (s);
            if (h >= 0) eraseNote (h);
            break;
        }
        case Paint::FlamOn:  st.flam = true;  break;
        case Paint::FlamOff: st.flam = false; break;
        case Paint::Tie:
        {
            // Stretch the note from the anchor to this step (stops at the next note).
            int end = tieAnchor;
            for (int k = tieAnchor + 1; k <= s; ++k)
            {
                if (step (k).level.load() != Off) break;
                end = k;
            }
            for (int k = tieAnchor + 1; k <= juce::jmax (end, tieEnd); ++k)
                step (k).tie = k <= end;
            tieEnd = end;
            break;
        }
        case Paint::None: break;
    }
    repaint();
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    bool onLed = false;
    const int cell = hit (e.position, onLed);
    const int s = page * kPageSize + cell;
    auto& st = step (s);
    lastCell = cell;

    if (onLed)
    {
        paintMode = st.flam.load() ? Paint::FlamOff : Paint::FlamOn;
        apply (cell);
        return;
    }

    // Shift = hard, Alt/Option = soft, otherwise the selected dynamic.
    paintLevel = e.mods.isShiftDown() ? (uint8_t) Hard : e.mods.isAltDown() ? (uint8_t) Soft : dynamic;
    const int head = headOf (s);

    if (tieMode || e.mods.isCommandDown())
    {
        if (head >= 0)
        {
            // Clicking an existing note in tie mode removes it.
            eraseNote (head);
            paintMode = Paint::None;
            repaint();
            return;
        }
        st.tie = false;
        st.level = paintLevel;
        st.flam = flamMode;
        tieAnchor = tieEnd = s;
        paintMode = Paint::Tie;
        repaint();
        return;
    }

    if (head >= 0 && (head != s || st.level.load() == paintLevel))
        paintMode = Paint::Erase;           // clicking a long note or the same dynamic removes it
    else
        paintMode = Paint::Set;
    apply (cell);
}

void StepGrid::mouseDrag (const juce::MouseEvent& e)
{
    bool onLed = false;
    const int cell = hit (e.position, onLed);
    if (cell != lastCell)
    {
        lastCell = cell;
        apply (cell);
    }
}

//==============================================================================
// MidiDragArea
void MidiDragArea::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (col::panelHi);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (col::accent.withAlpha (0.6f));
    g.drawRoundedRectangle (r.reduced (1.0f), 4.0f, 1.0f);
    g.setColour (col::text);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("Drag MIDI", getLocalBounds(), juce::Justification::centred);
}

void MidiDragArea::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6)
        return;
    dragging = true;

    const int p = seq.selectedPattern.load();
    const auto safeName = juce::File::createLegalFileName (seq.name).replaceCharacter (' ', '_');
    const auto name = safeName + juce::String::formatted ("_%c%d.mid", 'A' + p / kPerBank, p % kPerBank + 1);
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name);
    seq.writeMidiFile (p, proc.currentBpm.load(), f);
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

//==============================================================================
// Body
DrumSequencerBody::DrumSequencerBody (SuperPatternProcessor& p, DrumSequencer& d)
    : proc (p), seq (d), grid (d), dragArea (p, d)
{
    muteBtn.setClickingTogglesState (true);
    muteBtn.setTooltip ("Pattern playback on/off (mutes the pattern, the sequencer keeps running)");
    muteBtn.onClick = [this] { seq.muted = ! muteBtn.getToggleState(); };
    addAndMakeVisible (muteBtn);

    styleLabel (patLbl, "PATTERN");   // the box title shows it
    for (int i = 0; i < kPerBank; ++i)
    {
        patternBtns[i].setButtonText (juce::String (i + 1));
        patternBtns[i].onClick = [this, i] { seq.requestPattern (bank * kPerBank + i); refresh (blinkState); };
        addAndMakeVisible (patternBtns[i]);
    }
    for (int i = 0; i < kBanks; ++i)
    {
        bankBtns[i].setButtonText (juce::String::charToString ((juce::juce_wchar) ('A' + i)));
        bankBtns[i].setColour (juce::TextButton::buttonOnColourId, col::warm);
        bankBtns[i].onClick = [this, i] { bank = i; refresh (blinkState); };
        addAndMakeVisible (bankBtns[i]);
    }
    bank = seq.selectedPattern.load() / kPerBank;

    stepsSlider.setSliderStyle (juce::Slider::IncDecButtons);
    stepsSlider.setTextBoxStyle (juce::Slider::TextBoxAbove, false, 60, 22);
    stepsSlider.setRange (1, kMaxSteps, 1);
    stepsSlider.onValueChange = [this]
    {
        seq.patterns[(size_t) seq.selectedPattern.load()].length = (int) stepsSlider.getValue();
        refresh (blinkState);
    };
    addAndMakeVisible (stepsSlider);
    styleLabel (stepsLbl, "STEPS");     addAndMakeVisible (stepsLbl);

    for (int i = 0; i < kNumResolutions; ++i)
        resolutionBox.addItem (kResolutionNames[i], i + 1);
    resolutionBox.onChange = [this]
    {
        seq.patterns[(size_t) seq.selectedPattern.load()].resolution = resolutionBox.getSelectedId() - 1;
    };
    addAndMakeVisible (resolutionBox);
    styleLabel (resLbl, "RESOLUTION");  addAndMakeVisible (resLbl);

    shuffleBtn.setClickingTogglesState (true);
    shuffleBtn.onClick = [this] { seq.patterns[(size_t) seq.selectedPattern.load()].shuffle = shuffleBtn.getToggleState(); };
    addAndMakeVisible (shuffleBtn);
    styleKnob (shuffleKnob, 0, 100, 1, "%");
    shuffleKnob.onValueChange = [this] { seq.shuffleAmount = (float) shuffleKnob.getValue() / 100.0f; };
    addAndMakeVisible (shuffleKnob);
    styleLabel (shuffleLbl, "SHUFFLE AMT");

    const char* pageNames[4] = { "1-16", "17-32", "33-48", "49-64" };
    for (int i = 0; i < 4; ++i)
    {
        pageBtns[i].setButtonText (pageNames[i]);
        pageBtns[i].onClick = [this, i] { grid.page = i; refresh (blinkState); };
        addAndMakeVisible (pageBtns[i]);
    }
    styleLabel (editLbl, "EDIT STEPS");  addAndMakeVisible (editLbl);

    const char* dynNames[3] = { "Hard", "Medium", "Soft" };
    const juce::Colour dynCols[3] = { col::hard, col::medium, col::soft };
    for (int i = 0; i < 3; ++i)
    {
        dynBtns[i].setButtonText (dynNames[i]);
        dynBtns[i].setColour (juce::TextButton::buttonOnColourId, dynCols[i]);
        dynBtns[i].onClick = [this, i] { grid.dynamic = (uint8_t) (3 - i); refresh (blinkState); };
        addAndMakeVisible (dynBtns[i]);
    }
    styleLabel (dynLbl, "DYNAMIC");

    flamBtn.setClickingTogglesState (true);
    flamBtn.setColour (juce::TextButton::buttonOnColourId, col::flamLed);
    flamBtn.setTooltip ("When on, new steps are entered with flam. Click the dot above a step to toggle flam.");
    flamBtn.onClick = [this] { grid.flamMode = flamBtn.getToggleState(); };

    tieBtn.setClickingTogglesState (true);
    tieBtn.setColour (juce::TextButton::buttonOnColourId, col::warm);
    tieBtn.setTooltip (juce::String ("Tie: click a step and drag to the right to make one long note. ")
                       + "Click a long note to remove it. Shortcut: hold Cmd while dragging.");
    tieBtn.onClick = [this] { grid.tieMode = tieBtn.getToggleState(); };
    addAndMakeVisible (tieBtn);
    addAndMakeVisible (flamBtn);
    styleKnob (flamKnob, 1, 80, 1, " ms");
    flamKnob.onValueChange = [this] { seq.flamMs = (float) flamKnob.getValue(); };
    addAndMakeVisible (flamKnob);
    styleLabel (flamLbl, "FLAM TIME");   addAndMakeVisible (flamLbl);

    styleKnob (gateKnob, 5, 100, 1, "%");
    gateKnob.onValueChange = [this] { seq.gate = (float) gateKnob.getValue() / 100.0f; };
    addAndMakeVisible (gateKnob);
    styleLabel (gateLbl, "GATE");        addAndMakeVisible (gateLbl);

    for (auto* s : { &velHard, &velMed, &velSoft })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal);
        s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 34, 18);
        s->setRange (1, 127, 1);
        addAndMakeVisible (*s);
    }
    velHard.setColour (juce::Slider::trackColourId, col::hard);
    velMed .setColour (juce::Slider::trackColourId, col::medium);
    velSoft.setColour (juce::Slider::trackColourId, col::soft);
    velHard.onValueChange = [this] { seq.velHard = (int) velHard.getValue(); };
    velMed .onValueChange = [this] { seq.velMed  = (int) velMed.getValue(); };
    velSoft.onValueChange = [this] { seq.velSoft = (int) velSoft.getValue(); };
    styleLabel (velLbl, "VELOCITY  H / M / S");

    styleLabel (selectLbl, "SELECT");
    selectLbl.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (selectLbl);
    for (int i = 0; i < kLanes; ++i)
    {
        laneBtns[i].onClick = [this, i]
        {
            selectLane (i);
            if (proc.previewOnSelect.load())
                proc.previewNote (seq.channel.load(), seq.notes[(size_t) i].load());
        };
        addAndMakeVisible (laneBtns[i]);
    }
    noteSlider.setSliderStyle (juce::Slider::IncDecButtons);
    noteSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 70, 22);
    noteSlider.setRange (0, 127, 1);
    noteSlider.textFromValueFunction = [] (double v)
    {
        return juce::MidiMessage::getMidiNoteName ((int) v, true, true, 3) + " (" + juce::String ((int) v) + ")";
    };
    noteSlider.valueFromTextFunction = [this] (const juce::String& t)
    {
        return (double) parseNote (t, (int) noteSlider.getValue());
    };
    noteSlider.onValueChange = [this]
    {
        const int n = (int) noteSlider.getValue();
        seq.notes[(size_t) grid.lane] = n;
        refresh (blinkState);
        if (proc.previewOnNoteChange.load())
            proc.previewNote (seq.channel.load(), n);
    };
    addAndMakeVisible (noteSlider);
    styleLabel (noteLbl, "NOTE");        addAndMakeVisible (noteLbl);

    addAndMakeVisible (grid);

    editBtn.onClick = [this] { showEditMenu(); };
    addAndMakeVisible (editBtn);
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
    addAndMakeVisible (exportBtn);
    addAndMakeVisible (dragArea);

    shuffleKnob.setValue (seq.shuffleAmount.load() * 100.0, juce::dontSendNotification);
    flamKnob.setValue (seq.flamMs.load(), juce::dontSendNotification);
    gateKnob.setValue (seq.gate.load() * 100.0, juce::dontSendNotification);
    velHard.setValue (seq.velHard.load(), juce::dontSendNotification);
    velMed .setValue (seq.velMed.load(),  juce::dontSendNotification);
    velSoft.setValue (seq.velSoft.load(), juce::dontSendNotification);
    selectLane (0);
}

juce::String DrumSequencerBody::patternName (int p) const
{
    return juce::String::charToString ((juce::juce_wchar) ('A' + p / kPerBank)) + juce::String (p % kPerBank + 1);
}

juce::String DrumSequencerBody::fileName (int p) const
{
    return juce::File::createLegalFileName (seq.name).replaceCharacter (' ', '_') + "_" + patternName (p) + ".mid";
}

void DrumSequencerBody::selectLane (int l)
{
    grid.lane = l;
    noteSlider.setValue (seq.notes[(size_t) l].load(), juce::dontSendNotification);
    noteSlider.updateText();
    refresh (blinkState);
}

void DrumSequencerBody::refresh (int blink)
{
    blinkState = blink;
    const int p = seq.selectedPattern.load();
    const int pending = seq.pendingPattern.load();
    auto& pat = seq.patterns[(size_t) p];
    const int length = pat.length.load();

    muteBtn.setToggleState (! seq.muted.load(), juce::dontSendNotification);
    for (int i = 0; i < kPerBank; ++i)
    {
        const int idx = bank * kPerBank + i;
        const bool isPending = idx == pending && (blink / 8) % 2 == 0;
        patternBtns[i].setToggleState (idx == p || isPending, juce::dontSendNotification);
    }
    for (int i = 0; i < kBanks; ++i)
        bankBtns[i].setToggleState (i == bank, juce::dontSendNotification);

    stepsSlider.setValue (length, juce::dontSendNotification);
    resolutionBox.setSelectedId (pat.resolution.load() + 1, juce::dontSendNotification);
    shuffleBtn.setToggleState (pat.shuffle.load(), juce::dontSendNotification);

    const int pages = (length - 1) / kPageSize + 1;
    for (int i = 0; i < 4; ++i)
    {
        pageBtns[i].setToggleState (i == grid.page, juce::dontSendNotification);
        pageBtns[i].setAlpha (i < pages ? 1.0f : 0.45f);
    }
    for (int i = 0; i < 3; ++i)
        dynBtns[i].setToggleState (grid.dynamic == 3 - i, juce::dontSendNotification);

    for (int i = 0; i < kLanes; ++i)
    {
        laneBtns[i].setButtonText (juce::String (i + 1) + "  " + juce::MidiMessage::getMidiNoteName (seq.notes[(size_t) i].load(), true, true, 3));
        laneBtns[i].setToggleState (i == grid.lane, juce::dontSendNotification);
    }
    grid.repaint();
}

void DrumSequencerBody::paintSummary (juce::Graphics& g, juce::Rectangle<int> area)
{
    const int p = seq.selectedPattern.load();
    auto& pat = seq.patterns[(size_t) p];
    const int length = pat.length.load();
    const int cur = seq.currentStep.load();

    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.setColour (col::warm);
    g.drawText (patternName (p), area.removeFromLeft (30), juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (11.0f));
    g.setColour (col::dim);
    g.drawText (juce::String (length) + " steps  " + kResolutionNames[pat.resolution.load()]
                  + (pat.shuffle.load() ? "  shuffle" : "") + (seq.muted.load() ? "  muted" : ""),
                area.removeFromLeft (150), juce::Justification::centredLeft);

    // Mini view of the current page: a step is lit if any lane plays on it.
    const int page = cur >= 0 ? cur / kPageSize : 0;
    auto strip = area.reduced (0, 7).toFloat();
    const float w = juce::jmin (18.0f, strip.getWidth() / kPageSize);
    for (int i = 0; i < kPageSize; ++i)
    {
        const int s = page * kPageSize + i;
        uint8_t lvl = Off;
        bool tied = false;
        for (int l = 0; l < kLanes; ++l)
        {
            lvl = juce::jmax (lvl, pat.steps[(size_t) l][(size_t) s].level.load());
            tied = tied || pat.steps[(size_t) l][(size_t) s].tie.load();
        }

        auto r = juce::Rectangle<float> (strip.getX() + i * w, strip.getY(), w - 3.0f, strip.getHeight());
        juce::Colour c = lvl == Hard ? col::hard : lvl == Medium ? col::medium : lvl == Soft ? col::soft
                       : tied ? col::accent.withAlpha (0.45f) : col::stepOff;
        if (s >= length) c = c.withMultipliedAlpha (0.3f);
        g.setColour (c);
        g.fillRoundedRectangle (r, 2.5f);
        if (s == cur)
        {
            g.setColour (juce::Colours::white);
            g.drawRoundedRectangle (r, 2.5f, 1.5f);
        }
    }
}

void DrumSequencerBody::showEditMenu()
{
    juce::PopupMenu m;
    const int p = seq.selectedPattern.load();
    const int lane = grid.lane;
    m.addSectionHeader ("Pattern " + patternName (p));
    m.addItem ("Copy Pattern",  [this, p] { clipboard = seq.snapshot (p); clipboardValid = true; });
    m.addItem ("Paste Pattern", clipboardValid, false, [this, p] { seq.restore (p, clipboard); refresh (blinkState); });
    m.addItem ("Clear Pattern", [this, p] { seq.clearPattern (p); });
    m.addSeparator();
    m.addItem ("Shift Pattern Left",  [this, p] { seq.shiftPattern (p, -1); });
    m.addItem ("Shift Pattern Right", [this, p] { seq.shiftPattern (p, +1); });
    m.addItem ("Randomize Pattern",   [this, p] { seq.randomize (p); });
    m.addItem ("Alter Pattern",       [this, p] { seq.alter (p); });
    m.addSectionHeader ("Selected lane (" + juce::String (lane + 1) + ")");
    m.addItem ("Shift Lane Left",  [this, p, lane] { seq.shiftPattern (p, -1, lane); });
    m.addItem ("Shift Lane Right", [this, p, lane] { seq.shiftPattern (p, +1, lane); });
    m.addItem ("Randomize Lane",   [this, p, lane] { seq.randomize (p, lane); });
    m.addItem ("Alter Lane",       [this, p, lane] { seq.alter (p, lane); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (editBtn));
}

void DrumSequencerBody::paint (juce::Graphics& g)
{
    g.setColour (col::panelHi.withAlpha (0.35f));
    g.fillRoundedRectangle (juce::Rectangle<float> (8, 8, (float) getWidth() - 16, 116), 6.0f);
    inset::paint (g, boxes, col::warm);
}

void DrumSequencerBody::resized()
{
    // A few related controls sit in inset boxes: PATTERN, SHUFFLE and DYNAMICS. Each
    // dynamic button lines up with its velocity slider.
    boxes.clear();
    const int top = 14, boxY = 12, boxH = 108;
    auto addBox = [&] (int x, int w, const char* title, inset::Surface surface = inset::Surface::dark)
    {
        boxes.push_back ({ { x, boxY, w, boxH }, title, surface });
        return inset::content (boxes.back().bounds);
    };

    auto pat = addBox (14, 2 * inset::pad + 80 + 8 + 126, "PATTERN");
    muteBtn.setBounds (pat.getX(), pat.getY(), 80, 26);
    const int px = pat.getX() + 88, py = pat.getY();
    for (int i = 0; i < kPerBank; ++i)
        patternBtns[i].setBounds (px + (i % 4) * 32, py + (i / 4) * 30, 30, 28);
    for (int i = 0; i < kBanks; ++i)
        bankBtns[i].setBounds (px + i * 32, py + 62, 30, 22);

    int x = 252;
    stepsLbl.setBounds (x, top, 80, 16);
    stepsSlider.setBounds (x, top + 18, 80, 60);
    tieBtn.setBounds (x, top + 82, 80, 24);
    x += 92;
    resLbl.setBounds (x, top, 90, 16);
    resolutionBox.setBounds (x, top + 20, 90, 26);
    x += 102;
    editLbl.setBounds (x, top, 70, 16);
    for (int i = 0; i < 4; ++i)
        pageBtns[i].setBounds (x, top + 18 + i * 22, 70, 21);
    x += 82;

    auto shuffle = addBox (x, 2 * inset::pad + 76, "SHUFFLE", inset::Surface::steel);
    shuffleBtn.setBounds (shuffle.removeFromTop (26));
    shuffleKnob.setBounds (shuffle.withTrimmedTop (2).withSizeKeepingCentre (64, shuffle.getHeight() - 2));
    x += 88 + 12;

    flamBtn.setBounds (x, top + 2, 70, 26);
    flamLbl.setBounds (x - 6, top + 32, 82, 14);
    flamKnob.setBounds (x + 3, top + 46, 64, 58);
    x += 82;
    gateLbl.setBounds (x, top + 32, 64, 14);
    gateKnob.setBounds (x, top + 46, 64, 58);
    x += 76;

    auto dyn = addBox (x, getWidth() - 14 - x, "DYNAMICS  /  VELOCITY", inset::Surface::steel);
    juce::Slider* vel[] = { &velHard, &velMed, &velSoft };
    for (int i = 0; i < 3; ++i)
    {
        auto row = juce::Rectangle<int> (dyn.getX(), dyn.getY() + i * 28 + 1, dyn.getWidth(), 26);
        dynBtns[i].setBounds (row.removeFromLeft (76));
        row.removeFromLeft (10);
        vel[i]->setBounds (row.withSizeKeepingCentre (row.getWidth(), 22));
    }

    const int selY = 134;
    selectLbl.setBounds (16, selY, 56, 28);
    const int laneW = 64;
    for (int i = 0; i < kLanes; ++i)
        laneBtns[i].setBounds (72 + i * (laneW + 4), selY, laneW, 28);
    const int nx = 72 + kLanes * (laneW + 4) + 12;
    noteLbl.setBounds (nx, selY - 10, 40, 12);
    noteSlider.setBounds (nx, selY + 2, juce::jmin (180, getWidth() - nx - 16), 26);

    grid.setBounds (16, selY + 36, getWidth() - 32, 100);

    const int ty = getHeight() - 36;
    editBtn.setBounds (16, ty, 90, 28);
    exportBtn.setBounds (112, ty, 90, 28);
    dragArea.setBounds (208, ty, 100, 28);
}
} // namespace sp::ui
