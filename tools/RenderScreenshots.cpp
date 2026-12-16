// Renders the screenshots in docs/images from demo content.
// Build with -DSP_BUILD_SCREENSHOTS=ON, run:  SuperPatternScreenshots <output-folder>
// (On a headless Linux machine run it under xvfb-run.)

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "DrumSequencer.h"
#include "MelodySequencer.h"
#include "UI/MelodySequencerUI.h"
#include "MonoSequencer.h"
#include "ChordSequencer.h"
#include "KarvanDrum.h"
#include "KarvanMelody.h"
#include "UI/AiSettingsPanel.h"
#include "Control/ControlServer.h"
#include <iostream>

using namespace sp;
using namespace sp::drum;
using namespace sp::ui;

namespace
{
struct DemoHead : juce::AudioPlayHead
{
    double ppq = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (96.0);
        p.setPpqPosition (ppq);
        p.setIsPlaying (true);
        p.setTimeSignature (TimeSignature { 4, 4 });
        return p;
    }
};

void hits (DrumSequencer& d, int pattern, int lane, std::initializer_list<int> steps, Level level = Medium)
{
    for (int s : steps)
        d.patterns[(size_t) pattern].steps[(size_t) lane][(size_t) s].level = level;
}

void tie (DrumSequencer& d, int pattern, int lane, int from, int to)
{
    for (int s = from; s <= to; ++s)
        d.patterns[(size_t) pattern].steps[(size_t) lane][(size_t) s].tie = true;
}

DrumSequencer& add (SuperPatternProcessor& p, const juce::String& name, int channel)
{
    auto& d = *static_cast<DrumSequencer*> (p.addDevice (DrumSequencer::typeID));
    d.name = name;
    d.channel = channel;
    return d;
}

void buildDemo (SuperPatternProcessor& p)
{
    auto& drums = add (p, "Drums", 10);
    hits (drums, 0, 0, { 0, 6, 8, 11 }, Hard);                    // kick
    hits (drums, 0, 1, { 4, 12 }, Hard);                          // snare
    hits (drums, 0, 2, { 0, 2, 4, 6, 8, 10, 12, 14 }, Medium);    // closed hat
    hits (drums, 0, 2, { 1, 5, 9, 13 }, Soft);
    hits (drums, 0, 3, { 15 }, Medium);                           // open hat
    drums.patterns[0].steps[1][15].level = Soft;
    drums.patterns[0].steps[1][15].flam = true;
    drums.patterns[0].shuffle = true;
    drums.shuffleAmount = 0.35f;

    auto& bass = add (p, "Bass line", 2);
    bass.notes[0] = 36; bass.notes[1] = 39; bass.notes[2] = 43;
    hits (bass, 0, 0, { 0 }, Hard);   tie (bass, 0, 0, 1, 2);
    hits (bass, 0, 0, { 6 }, Medium);
    hits (bass, 0, 1, { 8 }, Hard);   tie (bass, 0, 1, 9, 11);
    hits (bass, 0, 2, { 14 }, Soft);
    bass.collapsed = true;

    auto& lead = *static_cast<MelodySequencer*> (p.addDevice (MelodySequencer::typeID));
    lead.name = "Lead";
    lead.channel = 4;
    lead.key = 9;
    lead.mode = 5;
    lead.patterns[0].arpNotes = 3;
    lead.patterns[0].ties = 2;
    lead.collapsed = true;

    auto& chords = add (p, "Chord stabs", 3);
    hits (chords, 0, 0, { 3, 10 }, Medium);
    chords.collapsed = true;

    auto& perc = add (p, "Percussion", 10);
    hits (perc, 0, 4, { 2, 7, 13 }, Soft);
    perc.collapsed = true;
    perc.bypass = true;
}

void play (SuperPatternProcessor& p, DemoHead& head, double beats)
{
    p.setPlayHead (&head);
    p.prepareToPlay (48000.0, 512);
    p.hostOutEnabled = false;
    juce::AudioBuffer<float> buf (2, 512);
    const double perBlock = 512.0 / (48000.0 * 60.0 / 96.0);
    for (double b = 0; b < beats; b += perBlock)
    {
        juce::MidiBuffer m;
        p.processBlock (buf, m);
        head.ppq += perBlock;
    }
}

void save (const juce::Image& img, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream os (file);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::cout << "wrote " << file.getFullPathName() << "\n";
}

template <typename T>
void collect (juce::Component& c, std::vector<T*>& found)
{
    if (auto* t = dynamic_cast<T*> (&c)) found.push_back (t);
    for (auto* child : c.getChildren()) collect (*child, found);
}

template <typename T>
T* findFirst (juce::Component& root)
{
    std::vector<T*> found;
    collect (root, found);
    return found.empty() ? nullptr : found.front();
}

/** Bounds of `c` in `root`'s coordinates. */
juce::Rectangle<int> areaOf (juce::Component& root, juce::Component& c)
{
    return root.getLocalArea (&c, c.getLocalBounds());
}

MelodySequencer& addMelody (SuperPatternProcessor& p, const juce::String& name, int channel)
{
    auto& m = *static_cast<MelodySequencer*> (p.addDevice (MelodySequencer::typeID));
    m.name = name;
    m.channel = channel;
    m.key = 9;            // A minor, i - VI - III - VII
    m.mode = 5;
    for (int i = 0; i < melody::kMaxBars; ++i)
        m.patterns[0].chords[(size_t) i] = std::array<int, 4> { 0, 5, 2, 6 }[(size_t) (i % 4)];
    return m;
}

juce::Image snapshot (juce::Component& c, juce::Rectangle<int> area, float scale)
{
    return c.createComponentSnapshot (area, true, scale);
}
} // namespace

int main (int argc, char** argv)
{
    // Never touch the user's own settings.
    const auto settingsDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("SuperPatternScreenshotSettings");
    settingsDir.deleteRecursively();
   #if JUCE_WINDOWS
    _putenv_s ("SUPERPATTERN_SETTINGS_DIR", settingsDir.getFullPathName().toRawUTF8());
   #else
    setenv ("SUPERPATTERN_SETTINGS_DIR", settingsDir.getFullPathName().toRawUTF8(), 1);
   #endif

    juce::ScopedJuceInitialiser_GUI juce;
    const juce::File out (argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                   : juce::File::getCurrentWorkingDirectory().getChildFile ("docs/images"));
    out.createDirectory();
    constexpr float scale = 1.5f;

    // 1. Main view: rack with one expanded device and three collapsed ones, playing.
    {
        SuperPatternProcessor p;
        p.setOutputDevice ({});
        p.setClockInput ({});
        buildDemo (p);
        DemoHead head;
        play (p, head, 1.3);

        std::unique_ptr<SuperPatternEditor> ed (static_cast<SuperPatternEditor*> (p.createEditor()));
        ed->setSize (1240, 640);
        ed->setVisible (true);
        ed->refreshNow();
        save (snapshot (*ed, ed->getLocalBounds(), scale), out.getChildFile ("main.png"));

        // 2. Toolbar only
        save (snapshot (*ed, { 0, 0, 1240, 112 }, scale), out.getChildFile ("toolbar.png"));

        // 3. All devices collapsed
        for (auto* d : p.getDevices()) d->collapsed = true;
        p.rackVersion++;          // forces the editor to lay out again
        ed->refreshNow();
        ed->setSize (1240, 340);
        save (snapshot (*ed, ed->getLocalBounds(), scale), out.getChildFile ("collapsed.png"));
    }

    // 4. Long notes (tie) and flam close-up
    {
        SuperPatternProcessor p;
        p.setOutputDevice ({});
        p.setClockInput ({});
        auto& d = add (p, "Long notes", 1);
        hits (d, 0, 0, { 0 }, Hard);   tie (d, 0, 0, 1, 3);
        hits (d, 0, 0, { 4 }, Soft);
        hits (d, 0, 0, { 6 }, Medium); tie (d, 0, 0, 7, 7);
        hits (d, 0, 0, { 8 }, Hard);   tie (d, 0, 0, 9, 13);
        hits (d, 0, 0, { 15 }, Medium);
        d.patterns[0].steps[0][15].flam = true;
        d.patterns[0].steps[0][4].flam = true;

        std::unique_ptr<SuperPatternEditor> ed (static_cast<SuperPatternEditor*> (p.createEditor()));
        ed->setSize (1240, 520);
        ed->setVisible (true);
        ed->refreshNow();
        // the step grid sits at the lower part of the device
        save (snapshot (*ed, { 10, 112 + 10 + 34 + 142, 1220, 186 }, scale), out.getChildFile ("steps-tie-flam.png"));
    }

    // 5. Melody Pattern Sequencer: one device on its own
    {
        SuperPatternProcessor p;
        p.setOutputDevice ({});
        p.setClockInput ({});
        auto& m = addMelody (p, "Lead", 2);
        auto& pat = m.patterns[0];
        pat.hits = 7;
        pat.ties = 3;
        pat.arpNotes = 3;
        DemoHead head;
        play (p, head, 5.3);

        std::unique_ptr<SuperPatternEditor> ed (static_cast<SuperPatternEditor*> (p.createEditor()));
        ed->setSize (1240, 560);
        ed->setVisible (true);
        ed->refreshNow();
        save (snapshot (*ed, { 0, 112, 1240, 34 + 392 + 20 }, scale), out.getChildFile ("melody.png"));
    }

    // 5b. Mono Pattern Sequencer: an acid line with a filter curve
    {
        SuperPatternProcessor p;
        p.setOutputDevice ({});
        p.setClockInput ({});
        auto& m = *static_cast<MonoSequencer*> (p.addDevice (MonoSequencer::typeID));
        m.name = "Acid";
        m.channel = 4;
        m.key = 9;
        m.scale = 6;                                   // A minor
        m.viewOctave = 1;
        auto& pat = m.patterns[0];
        const int notes[16] = { 45, 45, 57, 48, 45, 55, 52, 45, 43, 45, 57, 60, 52, 45, 50, 52 };
        const int gates[16] = { 120, 70, 110, 0, 90, 100, 0, 127, 80, 70, 115, 90, 0, 120, 75, 95 };
        const bool tie[16]  = { false, true, false, false, false, true, false, false, true, false, false, true, false, false, true, false };
        for (int i = 0; i < 16; ++i)
        {
            pat.note[(size_t) i] = notes[i];
            pat.gate[(size_t) i] = gates[i];
            pat.tie[(size_t) i] = tie[i];
            pat.curve[(size_t) i] = 20 + (int) (90.0 * (0.5 + 0.5 * std::sin (i * 0.45)));
        }
        pat.shuffle = true;
        DemoHead head;
        play (p, head, 1.37);

        std::unique_ptr<SuperPatternEditor> ed (static_cast<SuperPatternEditor*> (p.createEditor()));
        ed->setSize (1240, 640);
        ed->setVisible (true);
        ed->refreshNow();
        save (snapshot (*ed, { 0, 112, 1240, 34 + 470 + 20 }, scale), out.getChildFile ("mono.png"));
    }

    // 5c. Chord Pattern Sequencer: a folk guitar strum over four chords
    {
        SuperPatternProcessor p;
        p.setOutputDevice ({});
        p.setClockInput ({});
        auto& c = *static_cast<ChordSequencer*> (p.addDevice (ChordSequencer::typeID));
        c.name = "Campfire";
        c.key = 7;                                     // G major
        c.applyStyle (0, chord::findStyle ("g-folk"));
        auto d = c.snapshot (0);
        const int chords[4] = { 0, 4, 5, 3 };
        for (int i = 0; i < 4; ++i) d.chords[i] = chords[i];
        d.types[3] = (int) chord::ChordType::Add9;
        c.restore (0, d);
        DemoHead head;
        play (p, head, 2.6);

        std::unique_ptr<SuperPatternEditor> ed (static_cast<SuperPatternEditor*> (p.createEditor()));
        ed->setSize (1240, 680);
        ed->setVisible (true);
        ed->refreshNow();
        save (snapshot (*ed, { 0, 112, 1240, 34 + 500 + 20 }, scale), out.getChildFile ("chord.png"));
    }

    // 5d. Karvan Drum: a Persian 6/8 with tombak, dayereh and snaps, two cycles
    {
        SuperPatternProcessor p;
        p.setOutputDevice ({});
        p.setClockInput ({});
        auto& k = *static_cast<KarvanDrum*> (p.addDevice (KarvanDrum::typeID));
        k.name = "Karvan Drum";
        auto d = k.snapshot (0);
        d.cycles = 4;
        d.complexity = 0.6f;
        d.seed = 3;
        k.restore (0, d);
        k.applyStyle (0, karvan::findStyle ("fa-shesh-hasht"));
        DemoHead head;
        play (p, head, 2.6);

        std::unique_ptr<SuperPatternEditor> ed (static_cast<SuperPatternEditor*> (p.createEditor()));
        ed->setSize (1240, 780);
        ed->setVisible (true);
        ed->refreshNow();
        save (snapshot (*ed, { 0, 112, 1240, 34 + 600 + 20 }, scale), out.getChildFile ("karvan.png"));
    }

    // 5e. Karvan Melody: Shur on the tar with kamancheh and santur, over a Persian 6/8
    {
        SuperPatternProcessor p;
        p.setOutputDevice ({});
        p.setClockInput ({});
        auto& k = *static_cast<KarvanMelody*> (p.addDevice (KarvanMelody::typeID));
        k.name = "Karvan Melody";
        auto d = k.snapshot (0);
        d.cycles = 4;
        d.complexity = 0.55f;
        d.seed = 5;
        k.restore (0, d);
        k.applyStyle (0, karvan::findStyle ("fa-chaharmezrab"));
        DemoHead head;
        play (p, head, 2.6);

        std::unique_ptr<SuperPatternEditor> ed (static_cast<SuperPatternEditor*> (p.createEditor()));
        ed->setSize (1240, 820);
        ed->setVisible (true);
        ed->refreshNow();
        save (snapshot (*ed, { 0, 112, 1240, 34 + 640 + 20 }, scale), out.getChildFile ("karvan-melody.png"));
    }

    // 6. Drums + melody bass + melody lead, playing (the full window) and close-ups
    {
        SuperPatternProcessor p;
        p.setOutputDevice ({});
        p.setClockInput ({});

        auto& drums = add (p, "Drums", 10);
        hits (drums, 0, 0, { 0, 4, 8, 12 }, Hard);
        hits (drums, 0, 1, { 4, 12 }, Hard);
        hits (drums, 0, 2, { 2, 6, 10, 14 }, Medium);
        hits (drums, 0, 2, { 0, 4, 8, 12 }, Soft);

        auto& bass = addMelody (p, "Bass", 2);
        bass.octave = 1;                           // A1 - A4
        bass.glide = 0.8f;
        auto& bp = bass.patterns[0];
        bp.hits = 6;                               // played notes on 1, 4, 7, 9, 12, 15
        bp.ties = 6;                               // slides on the steps in between
        bp.harmony = (int) melody::Harmony::Beats;

        auto& lead = addMelody (p, "Lead", 3);
        lead.octave = 3;
        auto& lp = lead.patterns[0];
        lp.hits = 9;
        lp.ties = 3;
        lp.arpNotes = 3;
        lead.collapsed = true;

        DemoHead head;
        play (p, head, 6.6);

        std::unique_ptr<SuperPatternEditor> ed (static_cast<SuperPatternEditor*> (p.createEditor()));
        ed->setSize (1240, 966);
        ed->setVisible (true);
        ed->refreshNow();
        save (snapshot (*ed, ed->getLocalBounds(), scale), out.getChildFile ("melody-rack.png"));

        // Close-ups of the expanded bass
        std::vector<RhythmRing*> rings;
        collect (*ed, rings);
        auto* harmony = findFirst<HarmonyStrip> (*ed);
        auto* pad = findFirst<PitchPad> (*ed);
        auto* body = findFirst<MelodySequencerBody> (*ed);
        if (rings.size() >= 2 && harmony != nullptr && pad != nullptr && body != nullptr)
        {
            const auto ringArea = areaOf (*ed, *rings[0]).getUnion (areaOf (*ed, *rings[1]))
                                    .expanded (14, 10).withTrimmedBottom (-18);
            save (snapshot (*ed, ringArea, 2.0f), out.getChildFile ("melody-rings.png"));

            const auto b = areaOf (*ed, *body);
            save (snapshot (*ed, b.withHeight (146), scale), out.getChildFile ("melody-controls.png"));

            const auto padArea = areaOf (*ed, *harmony).getUnion (areaOf (*ed, *pad))
                                   .withLeft (b.getX() + 8).withRight (b.getRight() - 8).expanded (0, 6);
            save (snapshot (*ed, padArea, scale), out.getChildFile ("melody-pad.png"));
        }
    }

    // 8. Timeline: drums, bass and lead arranged into a song, with two value lanes
    {
        SuperPatternProcessor p;
        p.setOutputDevice ({});
        p.setClockInput ({});
        using timeline::Clip;

        auto& drums = add (p, "Drums", 10);
        hits (drums, 0, 0, { 0, 4, 8, 12 }, Hard);
        hits (drums, 0, 1, { 4, 12 }, Hard);
        hits (drums, 0, 2, { 2, 6, 10, 14 }, Medium);
        hits (drums, 1, 0, { 0, 6, 8, 11 }, Hard);                 // B: busier groove
        hits (drums, 1, 1, { 4, 12 }, Hard);
        hits (drums, 1, 2, { 0, 2, 4, 6, 8, 10, 12, 14 }, Medium);
        hits (drums, 8, 1, { 0, 2, 4, 6, 8, 9, 10, 11, 12, 13, 14, 15 }, Medium);   // B1: fill
        drums.patterns[8].length = 16;
        Clip intro (0, 2), fill (8, 1), groove (1, 4), outro (0, 2);
        intro.values[DrumSequencer::pVolume] = 80.0f;
        groove.values[DrumSequencer::pVolume] = 110.0f;
        outro.values[DrumSequencer::pVolume] = 70.0f;
        intro.values[DrumSequencer::pGate] = 0.3f;
        groove.values[DrumSequencer::pGate] = 0.6f;
        drums.track.setClips ({ intro, fill, groove, fill, outro });
        drums.track.shownLanes = { DrumSequencer::pVolume, DrumSequencer::pGate };
        drums.collapsed = true;

        auto& bass = addMelody (p, "Bass", 2);
        bass.octave = 1;
        bass.patterns[0].bars = 2;
        bass.patterns[1].bars = 4;
        bass.track.setClips ({ Clip (timeline::kRest, 2), Clip (0, 1), Clip (1, 1), Clip (0, 2) });
        bass.collapsed = true;

        auto& lead = addMelody (p, "Lead", 3);
        lead.octave = 3;
        lead.patterns[0].bars = 4;
        Clip quiet (0, 1);
        quiet.values[MelodySequencer::pVelocity] = 70.0f;
        lead.track.setClips ({ Clip (timeline::kRest, 4), quiet, Clip (2, 1) });
        lead.track.shownLanes = { MelodySequencer::pVelocity };
        lead.collapsed = true;

        p.timelineEnabled = true;
        p.loopStart = 16.0;          // bars 5-8, three times, then on to the end
        p.loopEnd = 32.0;
        p.loopCount = 3;
        p.endEnabled = true;
        p.endPosition = 52.0;
        p.timelineHeight = 330;
        p.timelineZoom = 13.0f;
        DemoHead head;
        play (p, head, 42.5);       // second pass of the loop

        std::unique_ptr<SuperPatternEditor> ed (static_cast<SuperPatternEditor*> (p.createEditor()));
        ed->setSize (1240, 640);
        ed->setVisible (true);
        ed->refreshNow();
        save (snapshot (*ed, ed->getLocalBounds(), scale), out.getChildFile ("timeline.png"));
        if (auto* panel = findFirst<TimelinePanel> (*ed))
        {
            save (snapshot (*ed, areaOf (*ed, *panel), scale), out.getChildFile ("timeline-panel.png"));

            // MIDI export mode: checkboxes on the tracks
            for (auto* c : panel->getChildren())
                if (auto* b = dynamic_cast<juce::TextButton*> (c); b != nullptr && b->getButtonText() == "EXPORT")
                    b->setToggleState (true, juce::sendNotificationSync);
            ed->refreshNow();
            save (snapshot (*ed, areaOf (*ed, *panel).withHeight (TimelinePanel::gripHeight + TimelinePanel::barHeight + 300),
                            scale), out.getChildFile ("timeline-export.png"));
        }
    }

    // 7. Empty rack
    {
        SuperPatternProcessor p;
        p.setOutputDevice ({});
        p.setClockInput ({});
        std::unique_ptr<SuperPatternEditor> ed (static_cast<SuperPatternEditor*> (p.createEditor()));
        ed->setSize (1240, 420);
        ed->setVisible (true);
        ed->refreshNow();
        save (snapshot (*ed, ed->getLocalBounds(), scale), out.getChildFile ("empty-rack.png"));
    }

    // 8. Settings > AI assistants
    {
        SuperPatternProcessor p;
        sp::control::Server::setEnabled (true);
        sp::ui::LookAndFeel lnf;
        sp::ui::AiSettingsPanel panel (juce::File ("/Applications/SuperPattern.app/Contents/MacOS/superpattern-mcp"));
        panel.setLookAndFeel (&lnf);
        panel.setVisible (true);
        save (snapshot (panel, panel.getLocalBounds(), scale), out.getChildFile ("ai-settings.png"));
        panel.setLookAndFeel (nullptr);
    }
    settingsDir.deleteRecursively();
    return 0;
}
