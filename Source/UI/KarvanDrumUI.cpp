#include "KarvanDrumUI.h"
#include "../KarvanKit.h"

namespace sp::ui
{
using namespace karvan;

static PatternData karvanClipboard;          // shared by all Karvan sequencers
static bool karvanClipboardValid = false;

namespace
{
    bool isLetter (char c) { return juce::CharacterFunctions::isLetter ((juce::juce_wchar) c); }
    char upper (char c)    { return (char) juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) c); }
    char lower (char c)    { return (char) juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) c); }

    /** A small six-pointed star (the slap). */
    juce::Path star (juce::Point<float> c, float r)
    {
        juce::Path p;
        for (int t = 0; t < 2; ++t)
        {
            const float a0 = juce::MathConstants<float>::pi * (t == 0 ? -0.5f : 0.5f);
            p.addTriangle (c.x + r * std::cos (a0), c.y + r * std::sin (a0),
                           c.x + r * std::cos (a0 + 2.094f), c.y + r * std::sin (a0 + 2.094f),
                           c.x + r * std::cos (a0 + 4.189f), c.y + r * std::sin (a0 + 4.189f));
        }
        return p;
    }

    const char* letterHelp (char c)
    {
        switch (c)
        {
            case '.': return "Rest";
            case '-': return "Roll goes on";
            case 'B': return "Dum + tek together (dha)";
            case 'H': return "Dum + pop together (dhin)";
            case 'R': return "Roll (riz); '-' after it makes it longer. With a recorded roll in the kit it plays that";
            case 'F': return "Flam: a grace note, then tek (or the kit's recorded flam, e.g. the tombak's rip)";
            default:  return "";
        }
    }

    /** What the selected instrument calls a stroke. */
    juce::String soundFor (int instrument, char c)
    {
        const char* at = std::strchr (kArticulationLetters, c);
        if (at != nullptr && *at != 0 && instrument >= 0 && c != 'R' && c != 'F')
        {
            const auto name = soundName (instrument, (int) (at - kArticulationLetters));
            return name.isNotEmpty() ? name : juce::String ("-");
        }
        switch (c)
        {
            case 'B': return "Dha";
            case 'H': return "Dhin";
            case 'R': return "Roll";
            case 'F': return "Flam";
            case '-': return "Hold";
            case '.': return "Rest";
            default:  return {};
        }
    }

}

juce::Colour partColour (int part)
{
    // Muted, close in brightness, so no lane shouts.
    static const juce::Colour colours[kParts] = {
        juce::Colour (0xffc2a36d),      // drum: saffron
        juce::Colour (0xffb67d6c),      // bass drum: terracotta
        col::karvanDrum.brighter (0.15f), // frame drum: turquoise
        juce::Colour (0xffc4bba6),      // metal: ivory
        juce::Colour (0xffb9919c) };    // hands: dusty rose
    return colours[juce::jlimit (0, kParts - 1, part)];
}

//==============================================================================
void paintKarvanStroke (juce::Graphics& g, juce::Rectangle<float> r, char stroke, juce::Colour colour)
{
    const char u = upper (stroke);
    const bool ghost = isLetter (stroke) && stroke != u;
    const auto c = colour.withMultipliedAlpha (ghost ? 0.5f : 1.0f);
    const auto centre = r.getCentre();
    const float s = juce::jmin (r.getWidth(), r.getHeight()) * (ghost ? 0.75f : 1.0f);
    auto circle = [&] (float f) { return juce::Rectangle<float> (s * f, s * f).withCentre (centre); };

    g.setColour (c);
    switch (u)
    {
        case '.': g.setColour (colour.withAlpha (0.18f)); g.fillEllipse (juce::Rectangle<float> (2.5f, 2.5f).withCentre (centre)); break;
        case '-': g.setColour (c.withMultipliedAlpha (0.8f)); g.fillRect (r.getX(), centre.y - 1.0f, r.getWidth(), 2.0f); break;
        case 'D': g.fillEllipse (circle (0.72f)); break;                                        // dum: the full, low stroke
        case 'T': g.fillEllipse (circle (0.38f)); break;                                        // tek: small and sharp
        case 'K': g.drawEllipse (circle (0.36f), 1.5f); break;                                  // ka: the other hand, lighter
        case 'S': g.fillPath (star (centre, s * 0.34f)); break;                                 // slap
        case 'P':                                                                               // pop / peleng: a diamond
        {
            juce::Path p;
            const float d = s * 0.3f;
            p.addQuadrilateral (centre.x, centre.y - d, centre.x + d * 0.7f, centre.y, centre.x, centre.y + d, centre.x - d * 0.7f, centre.y);
            g.fillPath (p);
            break;
        }
        case 'J':                                                                               // jingles: three dots
            for (int i = -1; i <= 1; ++i)
                g.fillEllipse (juce::Rectangle<float> (s * 0.14f, s * 0.14f).withCentre (centre.translated ((float) i * s * 0.2f, (float) (i * i) * -s * 0.08f)));
            break;
        case 'B':
            g.fillEllipse (circle (0.72f));
            g.setColour (col::karvanInk.withAlpha (0.85f));
            g.fillEllipse (circle (0.26f));
            break;
        case 'H':
        {
            g.fillEllipse (circle (0.72f));
            juce::Path p;
            const float d = s * 0.18f;
            p.addQuadrilateral (centre.x, centre.y - d, centre.x + d * 0.7f, centre.y, centre.x, centre.y + d, centre.x - d * 0.7f, centre.y);
            g.setColour (col::karvanInk.withAlpha (0.85f));
            g.fillPath (p);
            break;
        }
        case 'R':                                                                               // roll: a zigzag
        {
            juce::Path p;
            const float w = r.getWidth() * 0.8f, h = s * 0.22f, x0 = centre.x - w * 0.5f;
            p.startNewSubPath (x0, centre.y);
            for (int i = 1; i <= 4; ++i)
                p.lineTo (x0 + w * (float) i / 4.0f, centre.y + ((i % 2) == 1 ? -h : h));
            g.strokePath (p, juce::PathStrokeType (1.6f));
            break;
        }
        case 'F':
            g.fillEllipse (juce::Rectangle<float> (s * 0.16f, s * 0.16f).withCentre (centre.translated (-s * 0.2f, 0.0f)));
            g.fillEllipse (juce::Rectangle<float> (s * 0.34f, s * 0.34f).withCentre (centre.translated (s * 0.1f, 0.0f)));
            break;
        default: break;
    }
}

void KarvanBrushButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    getLookAndFeel().drawButtonBackground (g, *this, colour, over, down);
    auto r = getLocalBounds().toFloat().reduced (3.0f, 2.0f);
    const auto ink = getToggleState() ? col::karvanInk : col::karvanIvory;
    auto glyph = r.removeFromLeft (juce::jmin (22.0f, r.getHeight()));
    paintKarvanStroke (g, glyph, stroke, getToggleState() ? col::karvanInk : colour);
    g.setColour (ink);
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.drawText (juce::String::charToString ((juce::juce_wchar) stroke), r.removeFromTop (r.getHeight() * 0.5f), juce::Justification::centredLeft, false);
    g.setFont (juce::FontOptions (9.5f));
    g.setColour (ink.withAlpha (0.8f));
    g.drawText (soundName, r, juce::Justification::centredLeft, true);
}

//==============================================================================
// EnsembleGrid
int EnsembleGrid::total() const
{
    auto& p = pattern();
    return juce::jlimit (1, kMaxSteps, p.length.load() * juce::jmax (1, p.cycles.load()));
}

juce::Rectangle<float> EnsembleGrid::cell (int part, int step) const
{
    const float w = (float) getWidth() / (float) total();
    const float h = (float) (getHeight() - headerHeight) / (float) kParts;
    return { (float) step * w, (float) headerHeight + (float) part * h, w, h };
}

void EnsembleGrid::paint (juce::Graphics& g)
{
    const auto d = seq.snapshot (seq.selectedPattern.load());
    const int n = d.totalSteps();
    const int len = juce::jmax (1, d.length);
    const auto area = getLocalBounds().toFloat();

    g.setColour (col::karvanInk);
    g.fillRoundedRectangle (area.withTrimmedTop ((float) headerHeight), 4.0f);

    // Beat groups: every second group a lighter tile; numbers on top.
    int group = 0;
    for (int i = 0; i < n; ++i)
    {
        const int inCycle = i % len;
        const bool gs = d.isGroupStart (inCycle);
        if (inCycle == 0) group = 0;
        else if (gs) ++group;
        const auto top = cell (0, i);
        if (group % 2 == 1)
        {
            g.setColour (col::karvanIvory.withAlpha (0.035f));
            g.fillRect (top.getX(), (float) headerHeight, top.getWidth(), area.getHeight() - (float) headerHeight);
        }
        if (gs)
        {
            g.setColour (inCycle == 0 ? col::karvanGold.withAlpha (0.8f) : col::karvanGold.withAlpha (0.35f));
            g.fillRect (top.getX(), (float) headerHeight, inCycle == 0 ? 1.5f : 1.0f, area.getHeight() - (float) headerHeight);
            if (inCycle == 0)
            {
                // The cycle number; a small lozenge marks each other beat group.
                g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
                g.setColour (col::karvanGold);
                g.drawText ("CYCLE " + juce::String (i / len + 1), juce::Rectangle<float> (top.getX() + 2.0f, 0.0f, 60.0f, (float) headerHeight),
                            juce::Justification::centredLeft, false);
            }
            else
            {
                juce::Path p;
                const float cx = top.getX() + 1.0f, cy = (float) headerHeight * 0.5f;
                p.addQuadrilateral (cx, cy - 3.0f, cx + 2.5f, cy, cx, cy + 3.0f, cx - 2.5f, cy);
                g.setColour (col::karvanGold.withAlpha (0.7f));
                g.fillPath (p);
            }
        }
    }

    for (int r = 0; r < kParts; ++r)
    {
        const bool live = d.on[r] && d.instruments[r] >= 0;
        const auto row = cell (r, 0).withWidth (area.getWidth());
        if (r == lane)
        {
            g.setColour (partColour (r).withAlpha (0.08f));
            g.fillRect (row);
        }
        g.setColour (col::karvanGold.withAlpha (0.12f));
        g.fillRect (row.getX(), row.getBottom() - 0.5f, row.getWidth(), 1.0f);
        const auto colour = live ? partColour (r) : partColour (r).withAlpha (0.25f);
        for (int i = 0; i < n; ++i)
            paintKarvanStroke (g, cell (r, i).reduced (1.0f, 3.0f), d.strokes[r][i], colour);
    }

    const int cur = seq.currentStep.load();
    if (cur >= 0 && seq.isPlaying.load())
    {
        const auto c = cell (0, cur % n);
        g.setColour (col::karvanIvory.withAlpha (0.12f));
        g.fillRect (c.getX(), (float) headerHeight, c.getWidth(), area.getHeight() - (float) headerHeight);
    }
    g.setColour (col::karvanGold.withAlpha (0.4f));
    g.drawRoundedRectangle (area.withTrimmedTop ((float) headerHeight).reduced (0.5f), 4.0f, 1.0f);
}

void EnsembleGrid::edit (const juce::MouseEvent& e, bool first)
{
    const int step = juce::jlimit (0, total() - 1, (int) (e.position.x / ((float) getWidth() / (float) total())));
    if (first)
    {
        const float h = (float) (getHeight() - headerHeight) / (float) kParts;
        const int newLane = juce::jlimit (0, kParts - 1, (int) ((e.position.y - (float) headerHeight) / h));
        if (newLane != lane)
        {
            lane = newLane;
            if (onLaneChange) onLaneChange();
        }
    }
    if (! first && step == lastStep) return;
    lastStep = step;

    char c = erasing ? '.' : brush;
    if (e.mods.isShiftDown() && isLetter (c)) c = lower (c);
    pattern().strokes[(size_t) lane][(size_t) step] = c;

    // Hear it (when nothing plays).
    const int inst = pattern().instruments[(size_t) lane].load();
    const char u = upper (c);
    // A recorded roll or flam plays itself; otherwise the tek it is made of.
    const bool recorded = (u == 'R' && ! seq.soundNotes (inst, kRoll).empty()) || (u == 'F' && ! seq.soundNotes (inst, kFlam).empty());
    const char sound = (u == 'B' || u == 'H') ? 'D' : ((u == 'R' || u == 'F') && ! recorded) ? 'T' : u;
    const auto notes = seq.soundNotes (inst, KarvanDrum::articulationFor (inst, sound));
    if (! seq.isPlaying.load() && ! erasing && ! notes.empty())
    {
        const int ch = seq.splitChannels.load() ? (seq.channel.load() - 1 + lane) % 16 + 1 : seq.channel.load();
        proc.previewNote (ch, notes[0], c != u ? 50 : 100);
    }
    repaint();
    if (onChange) onChange();
}

void EnsembleGrid::mouseDown (const juce::MouseEvent& e)
{
    erasing = e.mods.isAltDown() || e.mods.isPopupMenu();
    lastStep = -1;
    edit (e, true);
}

void EnsembleGrid::mouseDrag (const juce::MouseEvent& e)
{
    edit (e, false);
}

//==============================================================================
/** The notes each sound of the pattern's instruments sends (the pads of your sampler). */
class SoundsPanel : public juce::Component
{
public:
    /** `kitAction`: 0 import an MPC program, 1 load a kit, 2 save the kit (the body runs the file dialogs). */
    SoundsPanel (SuperPatternProcessor& p, KarvanDrum& d, const juce::String& status, std::function<void (int)> kitAction)
        : proc (p), seq (d), action (std::move (kitAction))
    {
        setLookAndFeel (&lookAndFeel);
        const auto pat = seq.snapshot (seq.selectedPattern.load());
        int height = 52;
        for (int r = 0; r < kParts; ++r)
        {
            const int inst = pat.instruments[r];
            if (inst < 0) continue;
            Row row;
            row.part = r;
            row.instrument = inst;
            row.name = std::make_unique<juce::Label>();
            styleLabel (*row.name, juce::String (kRoleNames[r]).toUpperCase() + "\n" + kInstruments[inst].name);
            row.name->setColour (juce::Label::textColourId, partColour (r));
            addAndMakeVisible (*row.name);
            for (int a = 0; a < kArticulations; ++a)
            {
                const auto name = soundName (inst, a);
                if (name.isEmpty()) continue;
                Sound s;
                s.articulation = a;
                s.play = std::make_unique<juce::TextButton> (name);
                s.play->setTooltip ("Play it");
                s.play->onClick = [this, r, inst, a]
                {
                    const auto notes = seq.soundNotes (inst, a);
                    if (notes.empty()) return;
                    const int ch = seq.splitChannels.load() ? (seq.channel.load() - 1 + r) % 16 + 1 : seq.channel.load();
                    proc.previewNote (ch, notes[0], 100);
                };
                s.notes = std::make_unique<juce::TextEditor>();
                s.notes->setJustification (juce::Justification::centred);
                s.notes->setTooltip ("The note of this sound, e.g. D3. Several notes (D3 D#3) are played in turn. Empty: none. Middle C = C3.");
                s.notes->setColour (juce::TextEditor::backgroundColourId, col::karvanInk);
                s.notes->setColour (juce::TextEditor::textColourId, col::karvanIvory);
                s.notes->setColour (juce::TextEditor::outlineColourId, col::karvanGold.withAlpha (0.25f));
                auto* editor = s.notes.get();
                editor->onReturnKey = editor->onFocusLost = [this, inst, a, editor] { apply (inst, a, *editor); };
                addAndMakeVisible (*s.play);
                addAndMakeVisible (*s.notes);
                row.sounds.push_back (std::move (s));
            }
            height += 8 + 46 * ((int) (row.sounds.size() + kColumns - 1) / kColumns);
            rows.push_back (std::move (row));
        }
        show();

        auto button = [this] (juce::TextButton& b, const char* text, const char* tip, int id)
        {
            b.setButtonText (text);
            b.setTooltip (tip);
            b.onClick = [this, id] { if (action) action (id); };
            addAndMakeVisible (b);
        };
        button (importBtn, "Import MPC program...", "Read an MPC program (.xpm, or a .xty / .xtd track) and give its samples to an instrument's sounds by their names", 0);
        button (loadBtn, "Load kit...", "Load a .karvankit file", 1);
        button (saveBtn, "Save kit...", "Save these notes as a .karvankit file, for other projects", 2);
        gmBtn.setButtonText ("General MIDI");
        gmBtn.setTooltip ("Every sound back to its General MIDI note");
        gmBtn.onClick = [this] { seq.resetNotes(); show(); };
        addAndMakeVisible (gmBtn);
        split.setButtonText ("Split channels");
        split.setTooltip ("Each part on its own MIDI channel: drum = the device channel, bass +1, frame +2, metal +3, hands +4. "
                          "Off: one channel for everything (one drum program with all the sounds)");
        split.setToggleState (seq.splitChannels.load(), juce::dontSendNotification);
        split.onClick = [this] { seq.splitChannels = ! seq.splitChannels.load(); split.setToggleState (seq.splitChannels.load(), juce::dontSendNotification); };
        addAndMakeVisible (split);
        info.setText (status.isNotEmpty() ? status
                                          : juce::String ("Give each sound the note of its pad or key. Shift-click a cell in the grid to hear a ghost note."),
                      juce::dontSendNotification);
        info.setFont (juce::FontOptions (11.0f));
        info.setColour (juce::Label::textColourId, col::karvanIvory.withAlpha (0.75f));
        info.setJustificationType (juce::Justification::topLeft);
        addAndMakeVisible (info);
        setSize (160 + kColumns * 104, height + 64);
    }

    ~SoundsPanel() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::karvanBg);
        g.setColour (col::karvanGold.withAlpha (0.4f));
        g.drawRect (getLocalBounds(), 1);
    }

    void resized() override
    {
        int x = 8;
        for (juce::Component* b : { (juce::Component*) &importBtn, (juce::Component*) &loadBtn, (juce::Component*) &saveBtn, (juce::Component*) &gmBtn })
        {
            const int w = b == &importBtn ? 170 : 104;
            b->setBounds (x, 10, w, 26);
            x += w + 6;
        }
        split.setBounds (getWidth() - 130, 10, 122, 26);
        int y = 52;
        for (auto& row : rows)
        {
            row.name->setBounds (8, y, 150, 40);
            for (size_t i = 0; i < row.sounds.size(); ++i)
            {
                auto& s = row.sounds[i];
                const int cx = 160 + (int) (i % kColumns) * 104, cy = y + (int) (i / kColumns) * 46;
                s.play->setBounds (cx, cy, 100, 20);
                s.notes->setBounds (cx, cy + 22, 100, 22);
            }
            y += 8 + 46 * ((int) (row.sounds.size() + kColumns - 1) / kColumns);
        }
        info.setBounds (8, y + 4, getWidth() - 16, getHeight() - y - 8);
    }

private:
    static constexpr int kColumns = 6;

    void show()
    {
        for (auto& row : rows)
            for (auto& s : row.sounds)
            {
                juce::StringArray names;
                for (int n : seq.soundNotes (row.instrument, s.articulation)) names.add (control::noteName (n));
                s.notes->setText (names.joinIntoString (" "), false);
            }
    }

    void apply (int inst, int a, juce::TextEditor& editor)
    {
        std::vector<int> notes;
        bool ok = true;
        for (auto& t : juce::StringArray::fromTokens (editor.getText(), " ,", {}))
        {
            if (t.trim().isEmpty() || (int) notes.size() >= kAlternates) continue;
            try { notes.push_back (control::parseNote (t, "note")); }
            catch (const control::ApiError&) { ok = false; }
        }
        editor.setColour (juce::TextEditor::textColourId, ok ? col::karvanIvory : juce::Colour (0xffd9826f));
        if (ok) seq.setSoundNotes (inst, a, notes);
    }

    struct Sound { int articulation = 0; std::unique_ptr<juce::TextButton> play; std::unique_ptr<juce::TextEditor> notes; };
    struct Row { int part = 0, instrument = 0; std::unique_ptr<juce::Label> name; std::vector<Sound> sounds; };
    KarvanLookAndFeel lookAndFeel { col::karvanDrum };   // first: the children are gone before it
    SuperPatternProcessor& proc;
    KarvanDrum& seq;
    std::function<void (int)> action;
    std::vector<Row> rows;
    juce::TextButton importBtn, loadBtn, saveBtn, gmBtn;
    juce::ToggleButton split;
    juce::Label info;
};

//==============================================================================
// Body
KarvanDrumBody::KarvanDrumBody (SuperPatternProcessor& p, KarvanDrum& d)
    : proc (p), seq (d),
      patternSelector (d.selectedPattern, d.pendingPattern, d.muted,
                       [&d] (int i) { d.requestPattern (i); }, col::karvanGold, col::karvanDrum),
      browser (*this, col::karvanDrum, [this] (int style) { seq.applyStyle (selected(), style); refresh (blinkState); }),
      dragArea ([this]
      {
          const int pi = selected();
          auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (fileName (pi));
          return seq.writeMidiFile (pi, proc.currentBpm.load(), f);
      }),
      grid (p, d)
{
    setLookAndFeel (&lookAndFeel);
    auto onLooks = [this] { refresh (blinkState); };

    patternSelector.onChange = onLooks;
    addAndMakeVisible (patternSelector);

    // FEEL
    auto knob = [this] (juce::Slider& s, juce::Label& l, const char* name, double lo, double hi, const char* suffix, const char* tip)
    {
        styleKnob (s, lo, hi, 1, suffix);
        s.setTooltip (tip);
        addAndMakeVisible (s);
        styleLabel (l, name);
        addAndMakeVisible (l);
    };
    knob (velKnob, velLbl, "VELOCITY", 1, 127, "", "Velocity of a normal dum (other sounds and ghost notes are softer)");
    knob (accentKnob, accentLbl, "ACCENT", 0, 100, "%", "How much the start of each beat group and of the cycle stands out");
    knob (ornKnob, ornLbl, "ORNAMENTS", 0, 100, "%", "How many ghost notes play: 0 = only the main strokes");
    knob (swingKnob, swingLbl, "SWING", 0, 100, "%", "Swing of this pattern (the Gulf styles swing by themselves)");
    knob (humanKnob, humanLbl, "HUMAN", 0, 100, "%", "Small changes of timing and velocity, the same on every pass");
    knob (rollKnob, rollLbl, "ROLL", 4, 16, "", "Roll speed: strokes per beat (8 = 32nd notes)");
    velKnob.onValueChange    = [this] { seq.velocity = (int) velKnob.getValue(); };
    accentKnob.onValueChange = [this] { seq.accent = (float) accentKnob.getValue() / 100.0f; };
    ornKnob.onValueChange    = [this] { seq.ornaments = (float) ornKnob.getValue() / 100.0f; };
    swingKnob.onValueChange  = [this] { pattern().swing = (float) swingKnob.getValue() / 100.0f; grid.repaint(); };
    humanKnob.onValueChange  = [this] { seq.humanize = (float) humanKnob.getValue() / 100.0f; };
    rollKnob.onValueChange   = [this] { seq.roll = (int) rollKnob.getValue(); };

    // TOOLS
    generateBtn.setTooltip ("Automatic: write the whole pattern again (a new variation of the style, section and complexity)");
    generateBtn.setColour (juce::TextButton::buttonOnColourId, col::karvanGold);
    generateBtn.setToggleState (true, juce::dontSendNotification);
    generateBtn.onClick = [this, onLooks] { generateBtn.setToggleState (true, juce::dontSendNotification); seq.generateNew (selected(), rng); onLooks(); };
    varyBtn.setTooltip ("Change a few ornaments; the cycle itself stays");
    varyBtn.onClick = [this, onLooks] { seq.vary (selected(), rng); onLooks(); };
    editBtn.onClick = [this] { showEditMenu(); };
    soundsBtn.setTooltip ("The MIDI note of each sound (match your sampler's pads), and one channel per part");
    soundsBtn.onClick = [this] { showSounds(); };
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
    dragArea.colour = col::karvanGold;
    for (juce::Component* c : { (juce::Component*) &generateBtn, (juce::Component*) &varyBtn, (juce::Component*) &editBtn,
                                (juce::Component*) &soundsBtn, (juce::Component*) &exportBtn, (juce::Component*) &dragArea })
        addAndMakeVisible (c);

    // STYLE
    browser.describe = [this] (int style)
    {
        const auto& st = kStyles[style];
        juce::StringArray players;
        for (int r = 0; r < kParts; ++r)
            if (pattern().instruments[(size_t) r].load() >= 0)
                players.add (kInstruments[pattern().instruments[(size_t) r].load()].name);
        return juce::String (st.name) + "   " + st.meter + "   " + juce::String (st.tempoLo) + "-" + juce::String (st.tempoHi) + " BPM\n"
             + juce::String (kRegions[st.region].name) + ", " + kRegions[st.region].groups[st.group] + ":  " + players.joinIntoString (", ")
             + "\n" + st.help;
    };

    // ARRANGEMENT
    static const char* sectionTips[kNumSections] = {
        "The rhythm with light ornaments; every second cycle is varied",
        "Busier: more ornaments, slaps and short rolls",
        "The last cycle ends in a fill, the way this tradition does it (a tihai for Indian talas)",
        "The bare cycle on the drum, the others stop; a pickup leads back",
        "Percussion first, the drums come in",
        "Everyone stops together on one stroke" };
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
        cycleBtns[i].setTooltip ("Write the cycle out " + juce::String (n) + (n == 1 ? " time" : " times") + " (later cycles are varied)");
        cycleBtns[i].onClick = [this, n, onLooks] { pattern().cycles = n; seq.regenerate (selected()); onLooks(); };
        addAndMakeVisible (cycleBtns[i]);
    }
    complexitySlider.setSliderStyle (juce::Slider::LinearHorizontal);
    complexitySlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 20);
    complexitySlider.setRange (0, 100, 1);
    complexitySlider.setTextValueSuffix ("%");
    complexitySlider.setTooltip ("0 = the cycle exactly as written. Higher: ornaments, rolls, longer fills (Persian: no empty beat from 50 %)");
    complexitySlider.onValueChange = [this] { pattern().complexity = (float) complexitySlider.getValue() / 100.0f; seq.regenerate (selected()); grid.repaint(); };
    addAndMakeVisible (complexitySlider);
    fullBtn.setTooltip ("Every part plays");
    drumsBtn.setTooltip ("Only the drum and the bass drum");
    percBtn.setTooltip ("Only the frame drum, metal and hands");
    fullBtn.onClick  = [this, onLooks] { seq.setEnsemble (selected(), "full"); onLooks(); };
    drumsBtn.onClick = [this, onLooks] { seq.setEnsemble (selected(), "drums"); onLooks(); };
    percBtn.onClick  = [this, onLooks] { seq.setEnsemble (selected(), "percussion"); onLooks(); };
    addAndMakeVisible (fullBtn);
    addAndMakeVisible (drumsBtn);
    addAndMakeVisible (percBtn);

    // ENSEMBLE
    for (int r = 0; r < kParts; ++r)
    {
        partBtns[r].setButtonText (juce::String (kRoleNames[r]).toUpperCase());
        partBtns[r].setColour (juce::TextButton::buttonOnColourId, partColour (r));
        partBtns[r].setTooltip ("This part on / off");
        partBtns[r].onClick = [this, r, onLooks]
        {
            auto& on = pattern().on[(size_t) r];
            on = ! on.load();
            grid.lane = r;
            onLooks();
        };
        addAndMakeVisible (partBtns[r]);

        auto& box = instrumentBoxes[r];
        box.addItem ("None", 1);
        for (int i = 0; i < kNumInstruments; ++i)
            if (kInstruments[i].role == r)
                box.addItem (kInstruments[i].name, i + 2);
        box.setTooltip ("The instrument of this part (the strokes stay)");
        box.onChange = [this, r, onLooks]
        {
            pattern().instruments[(size_t) r] = instrumentBoxes[r].getSelectedId() - 2;
            grid.lane = r;
            onLooks();
        };
        addAndMakeVisible (box);

        auto& lv = levelKnobs[r];
        lv.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        lv.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        lv.setRange (0, 100, 1);
        lv.setTooltip ("Level of this part");
        lv.onValueChange = [this, r] { seq.levels[(size_t) r] = (float) levelKnobs[r].getValue() / 100.0f; };
        addAndMakeVisible (lv);
    }
    grid.onChange = [this] { grid.repaint(); };
    grid.onLaneChange = [this] { updatePalette(); grid.repaint(); };
    grid.setTooltip ("Click or drag to paint the stroke picked below. Shift: ghost note. Alt or right-drag: rest.");
    addAndMakeVisible (grid);

    softBtn.setTooltip ("Paint ghost notes (soft; the Ornaments knob thins them out). Shift does the same while painting.");
    softBtn.onClick = [this] { softBtn.setToggleState (! softBtn.getToggleState(), juce::dontSendNotification); pickBrush (upper (grid.brush)); };
    addAndMakeVisible (softBtn);
    for (const char* s = kStrokeLetters; *s != 0; ++s)
    {
        auto b = std::make_unique<KarvanBrushButton> (*s);
        b->onClick = [this, c = *s] { pickBrush (c); };
        addAndMakeVisible (*b);
        palette.push_back (std::move (b));
    }

    velKnob.setValue (seq.velocity.load(), juce::dontSendNotification);
    accentKnob.setValue (seq.accent.load() * 100.0, juce::dontSendNotification);
    ornKnob.setValue (seq.ornaments.load() * 100.0, juce::dontSendNotification);
    swingKnob.setValue (pattern().swing.load() * 100.0, juce::dontSendNotification);
    humanKnob.setValue (seq.humanize.load() * 100.0, juce::dontSendNotification);
    rollKnob.setValue (seq.roll.load(), juce::dontSendNotification);
    refresh (0);
}

KarvanDrumBody::~KarvanDrumBody()
{
    setLookAndFeel (nullptr);
}

juce::String KarvanDrumBody::fileName (int p) const
{
    return juce::File::createLegalFileName (seq.name).replaceCharacter (' ', '_') + "_" + timeline::patternName (p) + ".mid";
}

void KarvanDrumBody::pickBrush (char c)
{
    grid.brush = softBtn.getToggleState() && isLetter (c) ? lower (c) : c;
    for (auto& b : palette)
        b->setToggleState (b->stroke == upper (grid.brush), juce::dontSendNotification);
}

void KarvanDrumBody::updatePalette()
{
    const int inst = pattern().instruments[(size_t) grid.lane].load();
    for (auto& b : palette)
    {
        b->soundName = soundFor (inst, b->stroke);
        b->colour = partColour (grid.lane);
        const auto help = juce::String (letterHelp (b->stroke));
        b->setTooltip (juce::String::charToString ((juce::juce_wchar) b->stroke) + "  "
                       + (help.isNotEmpty() ? help : b->soundName + (inst >= 0 ? " on the " + juce::String (kInstruments[inst].name) : juce::String())));
        b->repaint();
    }
}

void KarvanDrumBody::refresh (int blink)
{
    blinkState = blink;
    auto& pat = pattern();
    patternSelector.refresh (blink);

    browser.show (pat.style.load(), selected());

    // Knobs follow changes from elsewhere (the AI, a loaded project), but not while being turned.
    auto follow = [] (juce::Slider& s, double v) { if (! s.isMouseButtonDown()) s.setValue (v, juce::dontSendNotification); };
    follow (velKnob, seq.velocity.load());
    follow (accentKnob, juce::roundToInt (seq.accent.load() * 100.0f));
    follow (ornKnob, juce::roundToInt (seq.ornaments.load() * 100.0f));
    follow (swingKnob, juce::roundToInt (pat.swing.load() * 100.0f));
    follow (humanKnob, juce::roundToInt (seq.humanize.load() * 100.0f));
    follow (rollKnob, seq.roll.load());
    follow (complexitySlider, juce::roundToInt (pat.complexity.load() * 100.0f));

    for (int i = 0; i < kNumSections; ++i)
        sectionBtns[i].setToggleState (pat.section.load() == i, juce::dontSendNotification);
    for (int i = 0; i < 3; ++i)
    {
        const int n = kCycleChoices[i];
        cycleBtns[i].setToggleState (pat.cycles.load() == n, juce::dontSendNotification);
        cycleBtns[i].setEnabled (n * pat.length.load() <= kMaxSteps);
    }
    bool all = true, drums = true, perc = true;
    for (int r = 0; r < kParts; ++r)
    {
        const bool on = pat.on[(size_t) r].load();
        all = all && on;
        drums = drums && on == (r < 2);
        perc = perc && on == (r >= 2);
        partBtns[r].setToggleState (on, juce::dontSendNotification);
        instrumentBoxes[r].setSelectedId (pat.instruments[(size_t) r].load() + 2, juce::dontSendNotification);
        follow (levelKnobs[r], juce::roundToInt (seq.levels[(size_t) r].load() * 100.0f));
    }
    fullBtn.setToggleState (all, juce::dontSendNotification);
    drumsBtn.setToggleState (drums, juce::dontSendNotification);
    percBtn.setToggleState (perc, juce::dontSendNotification);

    updatePalette();
    pickBrush (grid.brush);
    grid.repaint();
}

void KarvanDrumBody::paintSummary (juce::Graphics& g, juce::Rectangle<int> area)
{
    const int p = selected();
    const auto d = seq.snapshot (p);
    const auto& st = kStyles[d.style];

    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.setColour (col::karvanGold);
    g.drawText (timeline::patternName (p), area.removeFromLeft (30), juce::Justification::centredLeft);

    juce::String info = juce::String (kRegions[st.region].name) + "  " + st.name + "  " + st.meter + "  " + kSectionNames[d.section];
    if (seq.muted.load()) info << "  off";
    g.setFont (juce::FontOptions (11.0f));
    g.setColour (col::text);
    g.drawText (info, area, juce::Justification::centredLeft, true);
}

void KarvanDrumBody::showEditMenu()
{
    juce::PopupMenu m;
    const int p = selected();
    const auto d = seq.snapshot (p);
    auto done = [this] { refresh (blinkState); };

    m.addSectionHeader ("Pattern " + timeline::patternName (p));
    m.addItem ("Copy Pattern", [this, p] { karvanClipboard = seq.snapshot (p); karvanClipboardValid = true; });
    m.addItem ("Cut Pattern",  [this, p, done] { karvanClipboard = seq.snapshot (p); karvanClipboardValid = true; seq.clearPattern (p); done(); });
    m.addItem ("Paste Pattern", karvanClipboardValid, false, [this, p, done] { seq.restore (p, karvanClipboard); browser.show (pattern().style.load(), -2); done(); });
    m.addItem ("Clear", [this, p, done] { seq.clearPattern (p); done(); });
    m.addSeparator();
    m.addItem ("Shift Left",  [this, p, done] { seq.shiftPattern (p, -1); done(); });
    m.addItem ("Shift Right", [this, p, done] { seq.shiftPattern (p, +1); done(); });
    m.addItem ("Vary", ! d.isEmpty(), false, [this, p, done] { seq.vary (p, rng); done(); });
    m.addItem ("Write Again (undo my edits)", [this, p, done] { seq.regenerate (p); done(); });
    m.addItem ("Instruments of the Style", [this, p, done]
    {
        auto x = seq.snapshot (p);
        const auto strokes = x;
        KarvanDrum::applyStyle (x, x.style);
        std::memcpy (x.strokes, strokes.strokes, sizeof (x.strokes));
        seq.restore (p, x);
        done();
    });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (editBtn));
}

void KarvanDrumBody::showSounds (const juce::String& status)
{
    auto panel = std::make_unique<SoundsPanel> (proc, seq, status, [this] (int what)
    {
        // Close the panel first: the file dialog would close it anyway.
        if (soundsBox != nullptr) soundsBox->dismiss();
        juce::Component::SafePointer<KarvanDrumBody> safe (this);
        juce::MessageManager::callAsync ([safe, what]
        {
            if (safe == nullptr) return;
            if (what == 0) safe->importKit();
            else if (what == 1) safe->loadKit();
            else safe->saveKit();
        });
    });
    soundsBox = juce::Component::SafePointer<juce::CallOutBox> (&juce::CallOutBox::launchAsynchronously (std::move (panel), soundsBtn.getScreenBounds(), nullptr));
}

void KarvanDrumBody::importKit()
{
    chooser = std::make_unique<juce::FileChooser> ("Import an MPC program", juce::File(), "*.xpm;*.xty;*.xtd");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (file == juce::File()) return;
        juce::String error;
        const auto samples = readMpcProgram (file, error);
        if (samples.empty()) { showSounds (error); return; }

        // Which instrument of the pattern gets the samples?
        juce::PopupMenu m;
        m.addSectionHeader ("Give the samples of " + file.getFileNameWithoutExtension() + " to");
        const auto d = seq.snapshot (selected());
        for (int r = 0; r < kParts; ++r)
            if (d.instruments[r] >= 0)
                m.addItem (juce::String (kRoleNames[r]) + ": " + kInstruments[d.instruments[r]].name, [this, samples, inst = d.instruments[r], name = file.getFileName()]
                {
                    const auto match = matchSamples (inst, samples);
                    for (int a = 0; a < kArticulations; ++a)
                        if (! match.notes[(size_t) a].empty())
                            seq.setSoundNotes (inst, a, match.notes[(size_t) a]);
                    juce::String status = name + ": " + juce::String (match.matched) + " of " + juce::String ((int) samples.size())
                                        + " samples placed on the " + kInstruments[inst].name + ".";
                    if (! match.unmatched.empty())
                    {
                        juce::StringArray left;
                        for (auto& s : match.unmatched) left.add (s.name + " (" + control::noteName (s.note) + ")");
                        status << "\nNames that don't say which sound they are (type their note into a sound):\n" << left.joinIntoString (",  ");
                    }
                    showSounds (status);
                });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (soundsBtn));
    });
}

void KarvanDrumBody::loadKit()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a Karvan kit", juce::File(), "*.karvankit");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (file == juce::File()) return;
        auto k = seq.kit();
        juce::String error;
        if (kitFromJson (juce::JSON::parse (file), k, error)) { seq.setKit (k); showSounds ("Loaded " + file.getFileName()); }
        else showSounds (error);
    });
}

void KarvanDrumBody::saveKit()
{
    chooser = std::make_unique<juce::FileChooser> ("Save the kit",
        juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("My kit.karvankit"), "*.karvankit");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                            | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
    {
        auto file = fc.getResult();
        if (file == juce::File()) return;
        file = file.withFileExtension ("karvankit");
        const bool ok = file.replaceWithText (juce::JSON::toString (kitToJson (seq.kit(), file.getFileNameWithoutExtension())));
        showSounds (ok ? "Saved " + file.getFileName() : "Can't write " + file.getFullPathName());
    });
}

void KarvanDrumBody::paintBackdrop()
{
    if (getWidth() > 0 && getHeight() > 0)
        backdrop = karvanlook::makeBackdrop (getWidth(), getHeight(), col::karvanDrum);
}

void KarvanDrumBody::paint (juce::Graphics& g)
{
    if (backdrop.isValid())
        g.drawImageAt (backdrop, 0, 0);
    for (auto& b : boxes)
        karvanlook::paintBox (g, b, col::karvanDrum);

    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    g.setColour (col::karvanIvory.withAlpha (0.6f));
    g.drawText ("STROKE", paletteGutter.withHeight (12), juce::Justification::topLeft, false);
}

void KarvanDrumBody::resized()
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

    auto reg = addBox (y1, h1, 340, "REGION");
    browser.layoutRegions (reg);

    constexpr int knobW = 52;
    auto feel = addBox (y1, h1, 6 * knobW, "FEEL");
    juce::Slider* knobs[] = { &velKnob, &accentKnob, &ornKnob, &swingKnob, &humanKnob, &rollKnob };
    juce::Label* labels[] = { &velLbl, &accentLbl, &ornLbl, &swingLbl, &humanLbl, &rollLbl };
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
    soundsBtn.setBounds (tools.getX() + third + 4, tools.getY() + 32, third, 26);
    exportBtn.setBounds (tools.getX() + 2 * (third + 4), tools.getY() + 32, toolsInner - 2 * (third + 4), 26);
    dragArea.setBounds (tools.getX(), tools.getY() + 64, toolsInner, 26);

    // Row 2: the groups of the region, the styles of a group, and what the chosen one is.
    const int y2 = y1 + h1 + 8, h2 = 100, fullInner = right - left - 2 * inset::pad;
    x = left;
    auto st = addBox (y2, h2, fullInner, "STYLE");
    browser.layoutStyles (st);

    // Row 3: how the generator writes it.
    const int y3 = y2 + h2 + 8, h3 = 52;
    x = left;
    auto sec = addBox (y3, h3, 6 * 78 + 5 * 4, "SECTION");
    for (int i = 0; i < kNumSections; ++i)
        sectionBtns[i].setBounds (sec.getX() + i * 82, sec.getY(), 78, 28);
    auto cyc = addBox (y3, h3, 3 * 34 + 2 * 4, "CYCLES");
    for (int i = 0; i < 3; ++i)
        cycleBtns[i].setBounds (cyc.getX() + i * 38, cyc.getY(), 34, 28);
    auto cx = addBox (y3, h3, 200, "COMPLEXITY");
    complexitySlider.setBounds (cx.withHeight (28));
    const int playersInner = juce::jmax (200, right - x - 2 * inset::pad);
    auto pl = addBox (y3, h3, playersInner, "PLAYERS");
    const int pw = (playersInner - 8) / 3;
    fullBtn.setBounds (pl.getX(), pl.getY(), pw, 28);
    drumsBtn.setBounds (pl.getX() + pw + 4, pl.getY(), pw, 28);
    percBtn.setBounds (pl.getX() + 2 * (pw + 4), pl.getY(), playersInner - 2 * (pw + 4), 28);

    // Row 4: the ensemble.
    const int y4 = y3 + h3 + 8;
    x = left;
    auto en = addBox (y4, getHeight() - 16 - y4, fullInner, "ENSEMBLE");
    constexpr int gutter = 226, paletteH = 34;
    const int gridX = en.getX() + gutter + 6, gridW = en.getRight() - gridX;
    const int gridH = en.getHeight() - paletteH - 6;
    grid.setBounds (gridX, en.getY(), gridW, gridH);
    const float rowH = (float) (gridH - EnsembleGrid::headerHeight) / (float) kParts;
    for (int r = 0; r < kParts; ++r)
    {
        const int ry = en.getY() + EnsembleGrid::headerHeight + juce::roundToInt ((float) r * rowH);
        const int rh = juce::roundToInt (rowH) - 4;
        partBtns[r].setBounds (en.getX(), ry + 2, 76, rh);
        instrumentBoxes[r].setBounds (en.getX() + 80, ry + 2, 112, rh);
        levelKnobs[r].setBounds (en.getX() + 196, ry, 30, rh + 4);
    }
    const int py = en.getBottom() - paletteH;
    paletteGutter = { en.getX(), py, 150, paletteH };
    softBtn.setBounds (en.getX() + gutter - 76, py, 76, paletteH);
    const int count = (int) palette.size();
    const float bw = (float) (gridW - 3 * (count - 1)) / (float) count;
    for (int i = 0; i < count; ++i)
        palette[(size_t) i]->setBounds (gridX + juce::roundToInt ((float) i * (bw + 3.0f)), py, juce::roundToInt (bw), paletteH);

    paintBackdrop();
}
} // namespace sp::ui
