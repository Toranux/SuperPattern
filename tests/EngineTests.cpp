// Engine tests: timing, transport, devices, ties, state and project files.
// Run with ctest (cmake -DSP_BUILD_TESTS=ON). On Linux CI they run under xvfb.

#include "PluginProcessor.h"
#include "DrumSequencer.h"
#include "MelodySequencer.h"
#include "MonoSequencer.h"
#include "ChordSequencer.h"
#include "KarvanDrum.h"
#include "KarvanMelody.h"
#include "KarvanPhrases.h"
#include "KarvanKit.h"
#include <set>
#include "SandboxAccess.h"
#include "UI/TimelinePanel.h"
#include <iostream>

using namespace sp;
using namespace sp::drum;

static int failures = 0;
#define CHECK(cond) do { if (! (cond)) { ++failures; std::cerr << "FAILED: " #cond "  (" << __FILE__ << ":" << __LINE__ << ")\n"; } } while (0)
#define CHECK_NEAR(a, b, tol) CHECK (std::abs ((double) (a) - (double) (b)) <= (tol))

namespace
{
constexpr double sr = 48000.0;
constexpr int block = 512;

struct FakeHead : juce::AudioPlayHead
{
    double ppq = 0, bpm = 120;
    bool playing = false, reportPlaying = true;
    bool looping = false;
    double loopFrom = 0, loopTo = 0;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setPpqPosition (ppq);
        p.setIsPlaying (playing && reportPlaying);
        p.setTimeSignature (TimeSignature { 4, 4 });
        p.setIsLooping (looping);
        if (looping)
            p.setLoopPoints (LoopPoints { loopFrom, loopTo });
        return p;
    }
};

struct Event { long sample; juce::MidiMessage msg; };

struct Rig
{
    SuperPatternProcessor proc;
    FakeHead head;
    long t = 0;

    Rig()
    {
        proc.setPlayHead (&head);
        proc.prepareToPlay (sr, block);
        proc.hostOutEnabled = true;    // read events from the plugin MIDI out
        proc.setOutputDevice ({});
        proc.virtualOutEnabled = false;
        proc.setClockInput ({});
    }

    std::vector<Event> run (double seconds)
    {
        std::vector<Event> ev;
        juce::AudioBuffer<float> buf (2, block);
        const int blocks = (int) std::ceil (seconds * sr / block);
        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer m;
            proc.processBlock (buf, m);
            for (auto md : m)
                ev.push_back ({ t + md.samplePosition, md.getMessage() });
            t += block;
            if (head.playing)
                head.ppq += block / (sr * 60.0 / head.bpm);
        }
        return ev;
    }

    DrumSequencer& addDrum() { return *static_cast<DrumSequencer*> (proc.addDevice (DrumSequencer::typeID)); }
    MelodySequencer& addMelody() { return *static_cast<MelodySequencer*> (proc.addDevice (MelodySequencer::typeID)); }
    MonoSequencer& addMono() { return *static_cast<MonoSequencer*> (proc.addDevice (MonoSequencer::typeID)); }
};

std::vector<long> noteOns (const std::vector<Event>& ev, int note = -1, int channel = -1)
{
    std::vector<long> r;
    for (auto& e : ev)
        if (e.msg.isNoteOn() && (note < 0 || e.msg.getNoteNumber() == note) && (channel < 0 || e.msg.getChannel() == channel))
            r.push_back (e.sample);
    return r;
}

std::vector<long> noteOffs (const std::vector<Event>& ev, int note)
{
    std::vector<long> r;
    for (auto& e : ev)
        if (e.msg.isNoteOff() && e.msg.getNoteNumber() == note)
            r.push_back (e.sample);
    return r;
}

//==============================================================================
void testHostTiming()
{
    Rig r;
    auto& d = r.addDrum();
    d.channel = 1;
    for (int s : { 0, 4, 8, 12 })
        d.patterns[0].steps[0][(size_t) s].level = Hard;

    r.head.playing = true;
    const auto on = noteOns (r.run (2.1), 36);       // 120 BPM: one beat = 24000 samples
    CHECK (on.size() == 5);
    if (on.size() == 5)
    {
        CHECK_NEAR (on[0], 0, 1);
        CHECK_NEAR (on[1], 24000, 1);
        CHECK_NEAR (on[2], 48000, 1);
        CHECK_NEAR (on[3], 72000, 1);
        CHECK_NEAR (on[4], 96000, 1);                 // loops after 16 steps
    }
}

void testShuffleAndFlam()
{
    Rig r;
    auto& d = r.addDrum();
    d.patterns[0].shuffle = true;
    d.shuffleAmount = 0.5f;
    d.patterns[0].steps[0][0].level = Medium;
    d.patterns[0].steps[0][1].level = Medium;
    d.patterns[0].steps[1][4].level = Hard;
    d.patterns[0].steps[1][4].flam = true;

    r.head.playing = true;
    const auto ev = r.run (0.6);
    const auto kick = noteOns (ev, 36);
    CHECK (kick.size() == 2);
    if (kick.size() == 2)
        CHECK_NEAR (kick[1], 6000 + 1500, 1);         // 2nd 16th delayed by 25 %

    const auto snare = noteOns (ev, 38);
    CHECK (snare.size() == 2);                        // grace + main hit
    if (snare.size() == 2)
        CHECK_NEAR (snare[1] - snare[0], 0.020 * sr, 2);
}

void testTies()
{
    Rig r;
    auto& d = r.addDrum();
    d.patterns[0].steps[0][0].level = Hard;
    for (int k = 1; k < 4; ++k) d.patterns[0].steps[0][(size_t) k].tie = true;
    d.patterns[0].steps[0][4].level = Medium;

    CHECK (DrumSequencer::tiesAfter (d.patterns[0], 0, 0, 16) == 3);

    r.head.playing = true;
    const auto ev = r.run (0.7);
    const auto on = noteOns (ev, 36), off = noteOffs (ev, 36);
    CHECK (on.size() == 2 && off.size() == 2);
    if (on.size() == 2 && off.size() == 2)
    {
        CHECK_NEAR (on[0], 0, 1);
        CHECK_NEAR (off[0], 3.5 * 6000, 1);           // 3 tied steps + 50 % gate
        CHECK_NEAR (on[1], 24000, 1);
    }

    d.alter (0, 0);                                    // long note stays in one piece
    int heads = 0, longest = 0;
    for (int s = 0; s < 16; ++s)
        if (d.patterns[0].steps[0][(size_t) s].level.load() != Off)
        {
            ++heads;
            longest = juce::jmax (longest, DrumSequencer::tiesAfter (d.patterns[0], 0, s, 16));
        }
    CHECK (heads == 2);
    CHECK (longest == 3);
}

void testPatternSwitchOnBar()
{
    Rig r;
    auto& d = r.addDrum();
    d.notes[9] = 60;
    d.patterns[1].steps[9][0].level = Hard;
    d.patterns[1].length = 4;

    r.head.playing = true;
    r.head.ppq = 1.0;
    r.run (0.05);                                      // now playing
    d.requestPattern (1);
    CHECK (d.pendingPattern.load() == 1);
    const auto on = noteOns (r.run (2.0), 60);
    CHECK (! on.empty());
    if (! on.empty())
        CHECK_NEAR (on[0], 3.0 * 24000, block);        // switches on bar 2 (ppq 4)
    CHECK (d.selectedPattern.load() == 1);
}

void testChannelsBypassSoloAndPlayAll()
{
    Rig r;
    auto& a = r.addDrum();
    auto& b = r.addDrum();
    a.channel = 1;
    b.channel = 2;
    a.patterns[0].steps[0][0].level = Hard;
    b.patterns[0].steps[1][0].level = Hard;

    r.head.playing = true;
    auto ev = r.run (0.1);
    CHECK (noteOns (ev, 36, 1).size() == 1);
    CHECK (noteOns (ev, 38, 2).size() == 1);

    r.head.ppq = 0;
    b.bypass = true;
    ev = r.run (0.1);
    CHECK (noteOns (ev, 38).empty());
    b.bypass = false;

    // transport stopped: only the device started with RUN plays
    r.head.playing = false;
    r.run (0.05);
    b.running = true;
    ev = r.run (0.1);
    CHECK (noteOns (ev, 36).empty());
    CHECK (noteOns (ev, 38, 2).size() == 1);
    r.proc.stopAll();
    r.run (0.05);
    CHECK (! b.isPlaying.load());

    // SYNC off + PLAY ALL uses the internal tempo
    r.proc.syncEnabled = false;
    r.proc.internalBpm = 60.0f;
    r.proc.playAll = true;
    a.patterns[0].steps[0][4].level = Hard;
    ev = r.run (1.2);
    const auto on = noteOns (ev, 36);
    CHECK (on.size() == 2);
    if (on.size() == 2)
        CHECK_NEAR (on[1] - on[0], sr, block);         // one beat at 60 BPM
    r.proc.stopAll();
}

void testSilentHost()
{
    // Like MPC Beats: the host never says "playing" but the position moves.
    Rig r;
    auto& d = r.addDrum();
    d.patterns[0].steps[0][0].level = Hard;
    d.patterns[0].steps[0][4].level = Hard;
    r.head.playing = true;
    r.head.reportPlaying = false;
    CHECK (noteOns (r.run (1.1), 36).size() == 2);
}

void testMidiClock()
{
    Rig r;
    r.proc.setPlayHead (nullptr);
    auto& d = r.addDrum();
    d.patterns[0].steps[0][0].level = Hard;

    juce::MidiInputCallback& cb = r.proc;
    juce::AudioBuffer<float> buf (2, block);
    const double tickMs = 500.0 / 24.0;       // 120 BPM
    const double start = juce::Time::getMillisecondCounterHiRes();
    double nextTick = start;
    cb.handleIncomingMidiMessage (nullptr, juce::MidiMessage::midiStart());

    int hits = 0;
    for (int b = 0; b < 120; ++b)
    {
        const double until = start + (b + 1) * (block * 1000.0 / sr);
        while (juce::Time::getMillisecondCounterHiRes() < until)
            if (juce::Time::getMillisecondCounterHiRes() >= nextTick)
            {
                cb.handleIncomingMidiMessage (nullptr, juce::MidiMessage::midiClock());
                nextTick += tickMs;
            }
        juce::MidiBuffer m;
        r.proc.processBlock (buf, m);
        for (auto md : m) hits += md.getMessage().isNoteOn() ? 1 : 0;
    }
    CHECK (r.proc.clockDriven.load());
    CHECK (hits >= 1);
    CHECK_NEAR (r.proc.currentBpm.load(), 120.0, 3.0);

    cb.handleIncomingMidiMessage (nullptr, juce::MidiMessage::midiStop());
    juce::MidiBuffer m;
    r.proc.processBlock (buf, m);
    CHECK (! r.proc.transportPlaying.load());
}

void testRackAndState()
{
    SuperPatternProcessor p;
    auto* a = p.addDevice (DrumSequencer::typeID);
    auto* b = p.addDevice (DrumSequencer::typeID);
    CHECK (a->name == "Pattern 1" && b->name == "Pattern 2");
    p.removeDevice (a);
    auto* c = p.addDevice (DrumSequencer::typeID);
    CHECK (c->name == "Pattern 3");
    p.moveDevice (c, -1);
    CHECK (p.getDevices().front() == c);

    b->name = "Bass groove";
    b->channel = 2;
    b->collapsed = true;
    static_cast<DrumSequencer*> (b)->patterns[3].steps[2][7].level = Soft;
    static_cast<DrumSequencer*> (b)->patterns[3].steps[2][8].tie = true;
    p.editorWidth = 1500;
    p.editorHeight = 900;

    juce::MemoryBlock mb;
    p.getStateInformation (mb);
    SuperPatternProcessor q;
    q.setStateInformation (mb.getData(), (int) mb.getSize());
    CHECK (q.editorWidth == 1500 && q.editorHeight == 900);   // the window size comes back
    const auto devices = q.getDevices();
    CHECK (devices.size() == 2);
    if (devices.size() == 2)
    {
        CHECK (devices[1]->name == "Bass groove");
        CHECK (devices[1]->channel.load() == 2);
        CHECK (devices[1]->collapsed);
        auto* qb = static_cast<DrumSequencer*> (devices[1]);
        CHECK (qb->patterns[3].steps[2][7].level.load() == Soft);
        CHECK (qb->patterns[3].steps[2][8].tie.load());
    }
}

void testVersion1Migration()
{
    juce::XmlElement root ("SuperPattern");
    root.setAttribute ("version", 1);
    for (int l = 0; l < kLanes; ++l)
    {
        auto* e = root.createNewChildElement ("Lane");
        e->setAttribute ("note", 40 + l);
        e->setAttribute ("channel", 5);
    }
    auto* pe = root.createNewChildElement ("Pattern");
    pe->setAttribute ("length", 8);
    pe->setAttribute ("l0", "3000");

    juce::MemoryBlock mb;
    juce::AudioProcessor::copyXmlToBinary (root, mb);
    SuperPatternProcessor p;
    p.setStateInformation (mb.getData(), (int) mb.getSize());
    CHECK (p.getDevices().size() == 1);
    if (p.getDevices().size() == 1)
    {
        auto* d = static_cast<DrumSequencer*> (p.getDevices()[0]);
        CHECK (d->channel.load() == 5);
        CHECK (d->notes[0].load() == 40);
        CHECK (d->patterns[0].length.load() == 8);
        CHECK (d->patterns[0].steps[0][0].level.load() == Hard);
    }
}

void testProjectFiles()
{
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("SuperPatternTests");
    dir.deleteRecursively();
    dir.createDirectory();

    SuperPatternProcessor p;
    auto* d = static_cast<DrumSequencer*> (p.addDevice (DrumSequencer::typeID));
    d->name = "Kick line";
    d->patterns[0].steps[0][5].level = Hard;
    p.internalBpm = 97.0f;

    const auto file = dir.getChildFile ("My Song.superpattern");
    CHECK (p.saveProject (file));
    CHECK (p.getRecentProjects()[0] == file.getFullPathName());

    SuperPatternProcessor q;
    q.addDevice (DrumSequencer::typeID);
    CHECK (q.loadProject (file));
    CHECK (q.getDevices().size() == 1);
    CHECK (q.getDevices()[0]->name == "Kick line");
    CHECK_NEAR (q.internalBpm.load(), 97.0, 0.01);
    CHECK (q.getProjectFile() == file);

    for (int i = 0; i < 25; ++i)
        p.saveProject (dir.getChildFile ("p" + juce::String (i) + ".superpattern"));
    CHECK (p.getRecentProjects().size() == 20);

    q.newProject();
    CHECK (q.getDevices().empty());
    CHECK (q.getProjectFile() == juce::File());

    // Recent projects keep a security-scoped bookmark on macOS (sandbox); forgetting removes it.
    p.restoreRecentProjectAccess();
    const juce::File newest (p.getRecentProjects()[0]);
    p.forgetRecentProject (newest);
    CHECK (! p.getRecentProjects().contains (newest.getFullPathName()));
    dir.deleteRecursively();
}

void testSandboxBookmarks()
{
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("SuperPatternBookmark.superpattern");
    f.replaceWithText ("<SuperPattern/>");
    const auto bookmark = sandbox::createBookmark (f);
   #if JUCE_MAC
    CHECK (bookmark.isNotEmpty());
    CHECK (sandbox::resolveBookmark (bookmark).getFullPathName() == f.getFullPathName());
   #else
    CHECK (bookmark.isEmpty());
   #endif
    CHECK (sandbox::resolveBookmark ("not a bookmark") == juce::File());
    CHECK (sandbox::resolveBookmark ({}) == juce::File());
    f.deleteFile();
}

void testMidiExport()
{
    DrumSequencer d;
    d.patterns[0].steps[0][0].level = Hard;
    d.patterns[0].steps[0][1].tie = true;
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sp_test.mid");
    d.writeMidiFile (0, 120.0, f);

    juce::FileInputStream in (f);
    juce::MidiFile mf;
    CHECK (mf.readFrom (in));
    int ons = 0;
    double onTime = -1, offTime = -1;
    if (mf.getNumTracks() > 0)
        for (auto* e : *mf.getTrack (0))
        {
            if (e->message.isNoteOn())  { ++ons; onTime = e->message.getTimeStamp(); }
            if (e->message.isNoteOff()) offTime = e->message.getTimeStamp();
        }
    CHECK (ons == 1);
    CHECK_NEAR (offTime - onTime, 1.5 * 0.25 * 960, 1);   // tied: 1 step + 50 % gate
    f.deleteFile();
}
} // namespace

//==============================================================================
// Melody Pattern Sequencer
namespace
{
void flatMelody (MelodySequencer& m, int p, float value)
{
    for (auto& c : m.patterns[(size_t) p].contour) c = value;
}

std::vector<int> pitchesOf (const std::vector<Event>& ev)
{
    std::vector<int> r;
    for (auto& e : ev)
        if (e.msg.isNoteOn()) r.push_back (e.msg.getNoteNumber());
    return r;
}

void testMelodyRhythm()
{
    melody::PatternData d;
    d.ring = 16; d.hits = 4; d.rotate = 0;
    std::vector<int> hits;
    for (int s = 0; s < 16; ++s) if (MelodySequencer::isHit (d, s)) hits.push_back (s);
    CHECK ((hits == std::vector<int> { 0, 4, 8, 12 }));

    d.rotate = 1;
    hits.clear();
    for (int s = 0; s < 16; ++s) if (MelodySequencer::isHit (d, s)) hits.push_back (s);
    CHECK ((hits == std::vector<int> { 1, 5, 9, 13 }));

    d.ring = 32; d.hits = 5; d.rotate = 0;
    int count = 0;
    for (int s = 0; s < 32; ++s) count += MelodySequencer::isHit (d, s) ? 1 : 0;
    CHECK (count == 5);
    CHECK (MelodySequencer::isHit (d, 0));
    CHECK (MelodySequencer::isHit (d, 32));          // the ring repeats

    // Ties have their own ring: there can be more ties than notes.
    d.ring = 16; d.hits = 2; d.ties = 8;
    int ties = 0;
    for (int s = 0; s < 16; ++s) ties += MelodySequencer::isTie (d, s) ? 1 : 0;
    CHECK (ties == 8);
    CHECK (! MelodySequencer::isTie (d, 0));

    // A rhythm note on the same step wins over the tie.
    d.hits = 4; d.ties = 16;
    CHECK (MelodySequencer::isTie (d, 4) && ! MelodySequencer::isTieStep (d, 4));
    CHECK (MelodySequencer::isTieStep (d, 5));
}

void testMelodyTonalityAndRange()
{
    Rig r;
    auto& m = r.addMelody();
    m.key = 2;            // D
    m.mode = 1;           // Dorian
    m.octave = 2;         // D2 .. D5
    auto& p = m.patterns[0];
    p.hits = 16;
    p.harmony = (int) melody::Harmony::Scale;

    r.head.playing = true;
    const auto notes = pitchesOf (r.run (8.0));          // 4 bars at 120 BPM
    CHECK (notes.size() > 40);
    const int low = (2 + 2) * 12 + 2;
    for (int n : notes)
    {
        const int pc = ((n - 2) % 12 + 12) % 12;
        bool inScale = false;
        for (int st : melody::kModeSteps[1]) inScale = inScale || st == pc;
        CHECK (inScale);
        CHECK (n >= low && n <= low + 36);
    }

    // Chord tones only: each note belongs to the chord of its bar.
    m.mode = 0; m.key = 0;
    p.harmony = (int) melody::Harmony::Chord;
    const auto d = m.snapshot (0);
    const auto t = m.tonality();
    for (int k = 0; k < MelodySequencer::loopSteps (d); ++k)
    {
        const int pitch = MelodySequencer::pitchAt (d, t, k);
        if (pitch < 0) continue;
        const int degree = d.chords[(k / 16) % d.bars];
        const int pc = pitch % 12;
        bool chordTone = false;
        for (int i : { 0, 2, 4 }) chordTone = chordTone || melody::kModeSteps[0][(degree + i) % 7] == pc;
        CHECK (chordTone);
    }
}

std::vector<Event> pitchWheels (const std::vector<Event>& ev)
{
    std::vector<Event> r;
    for (auto& e : ev)
        if (e.msg.isPitchWheel()) r.push_back (e);
    return r;
}

void testMelodyTies()
{
    // Same pitch: the rhythm note is held through the ties. No extra notes, no bend.
    {
        Rig r;
        auto& m = r.addMelody();
        auto& p = m.patterns[0];
        flatMelody (m, 0, 0.5f);
        p.hits = 4; p.ties = 16; p.arpNotes = 1;          // tie on every step
        r.head.playing = true;
        const auto ev = r.run (2.05);                     // one bar
        const auto ons = pitchesOf (ev);
        CHECK (ons.size() == 5);                          // only the 4 rhythm notes + the next downbeat
        CHECK (pitchWheels (ev).empty());
        const auto off = noteOffs (ev, ons.empty() ? 0 : ons[0]);
        CHECK (! off.empty());
        if (! off.empty())
            CHECK (off[0] > 3 * 6000);                    // held through the tied steps 1-3
    }
    // Different pitch: NO second note. The held note is bent to the new pitch.
    {
        Rig r;
        auto& m = r.addMelody();
        m.bendRange = 12;
        m.glide = 0.5f;
        auto& p = m.patterns[0];
        p.harmony = (int) melody::Harmony::Scale;
        flatMelody (m, 0, 0.6f);
        for (int k = 0; k < 8; ++k) p.contour[(size_t) k] = 0.5f;
        p.hits = 1;                                       // one rhythm note on step 0
        p.ties = 1; p.tieRotate = 9;                      // one tie, on step 8
        const auto d = m.snapshot (0);
        const auto t = m.tonality();
        CHECK (MelodySequencer::isTieStep (d, 8));
        const int first = MelodySequencer::pitchAt (d, t, 0), second = MelodySequencer::pitchAt (d, t, 8);
        CHECK (first != second && std::abs (second - first) <= 12);
        CHECK (MelodySequencer::noteAt (d, t, 8, 0.8f, 100, 0).pitch < 0);   // a tie never starts a note
        const auto bend = MelodySequencer::bendAt (d, t, 8);
        CHECK (bend.valid && bend.base == first && bend.from == 0 && bend.to == second - first);

        r.head.playing = true;
        const auto ev = r.run (2.05);                     // to the next downbeat
        const auto ons = pitchesOf (ev);
        // No note-on for the tie: only the rhythm notes on step 0 and on the next downbeat (step 16,
        // where the melody is already at the higher pitch).
        CHECK (ons.size() == 2 && ons[0] == first && ons[1] == second);
        const auto pw = pitchWheels (ev);
        CHECK (pw.size() >= 3);
        if (pw.size() >= 3)
        {
            CHECK (pw.front().sample >= 48000);           // the slide starts at step 8 (two beats)
            CHECK (pw.front().msg.getPitchWheelValue() != 8192);
            const auto& peak = pw[pw.size() - 2];         // last point of the slide
            CHECK (peak.msg.getPitchWheelValue() == MelodySequencer::bendValue (second - first, 12));
            CHECK (peak.sample <= 48000 + 3000 + 1);      // glide = half a step
            CHECK_NEAR (pw.back().sample, 96000, 1);      // reset at the next rhythm note...
            CHECK (pw.back().msg.getPitchWheelValue() == 8192);
            const auto on = noteOns (ev, second);
            CHECK (on.size() == 1 && pw.back().sample <= on[0]);   // ...before its note-on
        }
    }
    // Bend values: centre, full range, clamped.
    CHECK (MelodySequencer::bendValue (0, 12) == 8192);
    CHECK (MelodySequencer::bendValue (12, 12) == 16383);
    CHECK (MelodySequencer::bendValue (-12, 12) == 0);
    CHECK (MelodySequencer::bendValue (30, 12) == 16383);
    // Ties without any rhythm note never sound.
    {
        MelodySequencer m;
        auto& p = m.patterns[0];
        flatMelody (m, 0, 0.5f);
        p.hits = 0; p.ties = 8;
        const auto d = m.snapshot (0);
        const auto t = m.tonality();
        for (int k = 0; k < 16; ++k)
        {
            CHECK (MelodySequencer::noteAt (d, t, k, 0.8f, 100, 0).pitch < 0);
            CHECK (! MelodySequencer::bendAt (d, t, k).valid);
        }
    }
}

void testMelodyArpeggio()
{
    MelodySequencer m;
    auto& p = m.patterns[0];
    flatMelody (m, 0, 0.3f);
    p.hits = 16; p.arpNotes = 3; p.arpMode = (int) melody::Arp::Up;
    p.harmony = (int) melody::Harmony::Chord;
    for (auto& c : p.chords) c = 0;                       // C major everywhere
    const auto d = m.snapshot (0);
    const auto t = m.tonality();

    std::vector<int> seqPitches;
    for (int k = 0; k < 6; ++k) seqPitches.push_back (MelodySequencer::pitchAt (d, t, k));
    CHECK (seqPitches[0] < seqPitches[1] && seqPitches[1] < seqPitches[2]);    // goes up
    CHECK (seqPitches[3] == seqPitches[0] && seqPitches[4] == seqPitches[1]); // and repeats
    for (int n : seqPitches)
        CHECK (n % 12 == 0 || n % 12 == 4 || n % 12 == 7);
}

void testMelodyChordNames()
{
    melody::Tonality t;     // C major
    const char* expected[7] = { "C", "Dm", "Em", "F", "G", "Am", "Bdim" };
    for (int i = 0; i < 7; ++i)
        CHECK (MelodySequencer::chordName (t, i) == expected[i]);
    CHECK (MelodySequencer::romanName (t, 0) == "I");
    CHECK (MelodySequencer::romanName (t, 5) == "vi");
    t.mode = 5;             // C minor
    CHECK (MelodySequencer::chordName (t, 0) == "Cm");
    CHECK (MelodySequencer::chordName (t, 2) == "D#");
    CHECK (MelodySequencer::numPositions (t) == 22);   // 3 octaves of 7 steps
}

void testMelodyState()
{
    SuperPatternProcessor proc;
    auto& m = *static_cast<MelodySequencer*> (proc.addDevice (MelodySequencer::typeID));
    m.key = 9; m.mode = 7; m.octave = 1; m.gate = 0.6f; m.swing = 0.3f; m.bendRange = 2; m.glide = 1.5f;
    auto& p = m.patterns[5];
    p.bars = 8; p.ring = 32; p.hits = 11; p.rotate = 3; p.ties = 4; p.tieRotate = 1;
    p.arpNotes = 4; p.arpMode = 2; p.harmony = 1; p.resolution = 2;
    p.chords[6] = 2;
    p.contour[17] = melody::kRest;
    p.contour[18] = 0.42f;

    juce::MemoryBlock mb;
    proc.getStateInformation (mb);
    SuperPatternProcessor other;
    other.setStateInformation (mb.getData(), (int) mb.getSize());
    const auto devices = other.getDevices();
    CHECK (devices.size() == 1);
    auto* m2 = devices.empty() ? nullptr : dynamic_cast<MelodySequencer*> (devices[0]);
    CHECK (m2 != nullptr);
    if (m2 == nullptr) return;

    CHECK (m2->key.load() == 9 && m2->mode.load() == 7 && m2->octave.load() == 1);
    CHECK_NEAR (m2->gate.load(), 0.6, 1e-4);
    CHECK_NEAR (m2->swing.load(), 0.3, 1e-4);
    CHECK (m2->bendRange.load() == 2);
    CHECK_NEAR (m2->glide.load(), 1.5, 1e-4);
    const auto a = m.snapshot (5), b = m2->snapshot (5);
    CHECK (b.bars == 8 && b.ring == 32 && b.hits == 11 && b.rotate == 3 && b.ties == 4 && b.tieRotate == 1);
    CHECK (b.arpNotes == 4 && b.arpMode == 2 && b.harmony == 1 && b.resolution == 2);
    for (int i = 0; i < melody::kMaxBars; ++i) CHECK (a.chords[i] == b.chords[i]);
    CHECK (b.contour[17] < 0.0f);
    for (int i = 0; i < melody::kMaxLoop; ++i)
        CHECK_NEAR (a.contour[i] < 0 ? -1.0f : a.contour[i], b.contour[i] < 0 ? -1.0f : b.contour[i], 0.003);
}

void testMelodyMidiExport()
{
    MelodySequencer m;
    auto& p = m.patterns[0];
    p.bars = 2; p.hits = 4; p.ties = 0;
    flatMelody (m, 0, 0.5f);
    const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sp_melody_test.mid");
    m.writeMidiFile (0, 120.0, f);

    juce::MidiFile mf;
    juce::FileInputStream in (f);
    CHECK (in.openedOk() && mf.readFrom (in));
    int ons = 0;
    if (mf.getNumTracks() > 0)
        for (auto* e : *mf.getTrack (0))
            ons += e->message.isNoteOn() ? 1 : 0;
    CHECK (ons == 8);                                     // 4 hits x 2 bars
    f.deleteFile();
}

//==============================================================================
// Mono Pattern Sequencer
/** Sets step s of pattern 0: note, velocity (0 = silent), tie. */
void monoStep (MonoSequencer& m, int s, int note, int gate, bool tie = false)
{
    auto& p = m.patterns[0];
    p.note[(size_t) s] = note;
    p.gate[(size_t) s] = gate;
    p.tie[(size_t) s] = tie;
}

std::vector<Event> controllers (const std::vector<Event>& ev, int cc)
{
    std::vector<Event> r;
    for (auto& e : ev)
        if (e.msg.isController() && e.msg.getControllerNumber() == cc)
            r.push_back (e);
    return r;
}

void testMonoNotesAndGate()
{
    Rig r;
    auto& m = r.addMono();
    m.patterns[0].length = 4;                               // 1/16: one step = 6000 samples at 120 BPM
    const int notes[4] = { 60, 62, 64, 65 };
    for (int s = 0; s < 4; ++s) monoStep (m, s, notes[s], 90 + s);
    m.gate = 0.5f;
    r.head.playing = true;
    const auto ev = r.run (0.52);                           // one beat = one pass, plus the next downbeat
    const auto ons = noteOns (ev);
    CHECK (ons.size() == 5);
    if (ons.size() == 5)
        for (int i = 0; i < 5; ++i)
            CHECK_NEAR (ons[(size_t) i], i * 6000, 1);
    const auto pitches = pitchesOf (ev);
    CHECK (pitches.size() == 5 && pitches[0] == 60 && pitches[3] == 65 && pitches[4] == 60);
    for (auto& e : ev)
        if (e.msg.isNoteOn() && e.msg.getNoteNumber() == 62)
            CHECK (e.msg.getVelocity() == 91);
    const auto off = noteOffs (ev, 60);
    CHECK (! off.empty() && std::abs (off[0] - 3000) <= 1);   // half a step

    // Pattern off: nothing plays.
    Rig r2;
    auto& m2 = r2.addMono();
    monoStep (m2, 0, 60, 100);
    m2.muted = true;
    r2.head.playing = true;
    CHECK (noteOns (r2.run (1.0)).empty());
}

void testMonoTies()
{
    // Same pitch: one long note through the tied steps.
    {
        Rig r;
        auto& m = r.addMono();
        m.patterns[0].length = 4;
        m.gate = 0.5f;
        monoStep (m, 0, 60, 100, true);
        monoStep (m, 1, 60, 100, true);
        monoStep (m, 2, 60, 100);
        monoStep (m, 3, 62, 100);
        r.head.playing = true;
        const auto ev = r.run (0.48);                       // one pass
        CHECK (noteOns (ev, 60).size() == 1);
        const auto off = noteOffs (ev, 60);
        CHECK (! off.empty() && std::abs (off[0] - (2 * 6000 + 3000)) <= 1);
        CHECK (noteOns (ev, 62).size() == 1);
    }
    // Another pitch: legato, the next note starts before the tied one ends.
    {
        Rig r;
        auto& m = r.addMono();
        m.patterns[0].length = 4;
        monoStep (m, 0, 60, 100, true);
        monoStep (m, 1, 67, 100);
        r.head.playing = true;
        const auto ev = r.run (0.48);
        const auto on67 = noteOns (ev, 67), off60 = noteOffs (ev, 60);
        CHECK (on67.size() == 1 && off60.size() == 1);
        if (on67.size() == 1 && off60.size() == 1)
        {
            CHECK_NEAR (on67[0], 6000, 1);
            CHECK (off60[0] > on67[0] && off60[0] < on67[0] + 200);
        }
    }
    // Tie into a silent step: held one step longer.
    {
        Rig r;
        auto& m = r.addMono();
        m.patterns[0].length = 4;
        m.gate = 0.5f;
        monoStep (m, 0, 60, 100, true);
        r.head.playing = true;
        const auto off = noteOffs (r.run (0.48), 60);
        CHECK (! off.empty() && std::abs (off[0] - 9000) <= 1);
    }
    // A pattern tied all round (same pitch) keeps sounding over the loop: no gap, no new note.
    {
        Rig r;
        auto& m = r.addMono();
        m.patterns[0].length = 2;
        monoStep (m, 0, 60, 100, true);
        monoStep (m, 1, 60, 100, true);
        r.head.playing = true;
        const auto ev = r.run (1.0);                        // 8 steps
        CHECK (noteOns (ev, 60).size() == 1);
        CHECK (noteOffs (ev, 60).empty());
    }
}

void testMonoCurve()
{
    {
        Rig r;
        auto& m = r.addMono();
        m.patterns[0].length = 4;
        m.curveDest = (int) mono::CurveDest::CC;
        m.curveCC = 74;
        m.patterns[0].curve[0] = 10;
        m.patterns[0].curve[2] = 100;
        r.head.playing = true;
        const auto cc = controllers (r.run (0.48), 74);
        // 10 at step 0, 0 at step 1 (empty, unipolar), 100 at step 2, 0 at step 3
        CHECK (cc.size() == 4);
        if (cc.size() == 4)
        {
            CHECK (cc[0].msg.getControllerValue() == 10 && cc[0].sample == 0);
            CHECK (cc[1].msg.getControllerValue() == 0);
            CHECK (cc[2].msg.getControllerValue() == 100);
            CHECK_NEAR (cc[2].sample, 12000, 1);
        }
    }
    {
        // Bipolar: empty steps sit in the middle. Same value twice: sent once.
        Rig r;
        auto& m = r.addMono();
        m.patterns[0].length = 4;
        m.bipolar = true;
        m.patterns[0].curve[3] = 127;
        r.head.playing = true;
        const auto cc = controllers (r.run (0.48), 74);
        CHECK (cc.size() == 2 && cc[0].msg.getControllerValue() == 64 && cc[1].msg.getControllerValue() == 127);
    }
    {
        // Smooth: points in between.
        Rig r;
        auto& m = r.addMono();
        m.patterns[0].length = 2;
        m.curveSmooth = true;
        m.patterns[0].curve[0] = 0;
        m.patterns[0].curve[1] = 120;
        r.head.playing = true;
        const auto cc = controllers (r.run (0.1), 74);      // first step only
        CHECK (cc.size() > 10);
        if (cc.size() > 10)
            CHECK (cc[5].msg.getControllerValue() > 0 && cc[5].msg.getControllerValue() < 120);
    }
    // Pitch bend and aftertouch
    CHECK (MonoSequencer::curveMessage (mono::CurveDest::PitchBend, 1, 0, 64, true).getPitchWheelValue() == 8192);
    CHECK (MonoSequencer::curveMessage (mono::CurveDest::PitchBend, 1, 0, 127, true).getPitchWheelValue() == 16383);
    CHECK (MonoSequencer::curveMessage (mono::CurveDest::PitchBend, 1, 0, 0, false).getPitchWheelValue() == 8192);
    CHECK (MonoSequencer::curveMessage (mono::CurveDest::Pressure, 1, 0, 33, false).getChannelPressureValue() == 33);
}

void testMonoOrderAndEdits()
{
    mono::PatternData d;
    d.length = 4;
    d.direction = (int) mono::Direction::Backward;
    CHECK (MonoSequencer::orderAt (d, 0) == 3 && MonoSequencer::orderAt (d, 3) == 0 && MonoSequencer::orderAt (d, 4) == 3);
    d.direction = (int) mono::Direction::PingPong;
    const int pp[] = { 0, 1, 2, 3, 2, 1, 0, 1 };
    for (int k = 0; k < 8; ++k) CHECK (MonoSequencer::orderAt (d, k) == pp[k]);
    CHECK (MonoSequencer::cycleSteps (d) == 6);
    d.direction = (int) mono::Direction::Random;
    bool allInRange = true, varies = false;
    for (int k = 0; k < 64; ++k)
    {
        const int s = MonoSequencer::orderAt (d, k);
        allInRange = allInRange && s >= 0 && s < 4;
        varies = varies || s != MonoSequencer::orderAt (d, 0);
        CHECK (s == MonoSequencer::orderAt (d, k));        // the same every time
    }
    CHECK (allInRange && varies);

    MonoSequencer m;
    auto& p = m.patterns[0];
    p.length = 4;
    monoStep (m, 0, 60, 100, true);
    monoStep (m, 1, 62, 80);
    monoStep (m, 3, 65, 70);
    p.curve[0] = 5;

    m.reversePattern (0);
    auto r = m.snapshot (0);
    CHECK (r.note[3] == 60 && r.note[2] == 62 && r.note[0] == 65 && r.curve[3] == 5);
    CHECK (r.tie[2] && ! r.tie[3]);                         // the 0->1 tie is now 2->3
    m.reversePattern (0);

    m.shiftSteps (0, 1);
    r = m.snapshot (0);
    CHECK (r.note[1] == 60 && r.tie[1] && r.note[0] == 65 && r.gate[0] == 70);
    m.shiftSteps (0, -1);

    m.transposePattern (0, 12);
    r = m.snapshot (0);
    CHECK (r.note[0] == 72 && r.curve[0] == 5);             // the curve doesn't move

    m.doublePattern (0);
    r = m.snapshot (0);
    CHECK (r.length == 8 && r.note[4] == 72 && r.gate[5] == 80);

    // Shorter keeps the hidden steps.
    p.length = 2;
    p.length = 8;
    CHECK (m.snapshot (0).gate[5] == 80);

    // Clear keeps length, resolution, direction and shuffle.
    p.resolution = 4;
    p.shuffle = true;
    m.clearPattern (0);
    r = m.snapshot (0);
    CHECK (r.isEmpty() && r.length == 8 && r.resolution == 4 && r.shuffle);

    juce::Random rng (3);
    m.alterPattern (0, rng);
    CHECK (m.snapshot (0).isEmpty());                       // Alter leaves an empty pattern alone

    m.scale = 1;                                            // C major
    m.randomizePattern (0, rng);
    r = m.snapshot (0);
    CHECK (! r.isEmpty());
    bool inScale = true;
    for (int i = 0; i < mono::kMaxSteps; ++i) inScale = inScale && m.inScale (r.note[i]);
    CHECK (inScale);
    m.alterPattern (0, rng);
    r = m.snapshot (0);
    for (int i = 0; i < mono::kMaxSteps; ++i) inScale = inScale && m.inScale (r.note[i]);
    CHECK (inScale);
    CHECK (m.snapToScale (61) == 60 && m.snapToScale (66) == 65);
}

void testMonoTransposeShuffleAndSwitch()
{
    Rig r;
    auto& m = r.addMono();
    m.patterns[0].length = 2;
    m.patterns[0].shuffle = true;
    m.shuffleAmount = 0.5f;
    monoStep (m, 0, 60, 100);
    monoStep (m, 1, 60, 100);
    m.transpose = 7;
    auto& b = m.patterns[1];
    b.length = 4;
    b.note[0] = 50; b.gate[0] = 100;
    r.head.playing = true;
    const auto ev = r.run (0.45);                           // steps 0-3 (one beat is 0.5 s)
    const auto on = noteOns (ev, 67);
    CHECK (on.size() == 4);
    if (on.size() >= 2)
        CHECK_NEAR (on[1], 6000 + 1500, 1);                 // second step comes late
    // Switch on the next bar
    m.requestPattern (1);
    CHECK (m.pendingPattern.load() == 1);
    const auto ev2 = r.run (2.0);
    const auto on57 = noteOns (ev2, 57);
    CHECK (! on57.empty() && std::abs (on57[0] - 96000) <= 1);
    CHECK (m.selectedPattern.load() == 1);
}

void testMonoStateAndExport()
{
    MonoSequencer m;
    m.name = "Acid";
    m.curveDest = (int) mono::CurveDest::PitchBend;
    m.curveCC = 12;
    m.bipolar = true;
    m.curveSmooth = true;
    m.transpose = -5;
    m.key = 9; m.scale = 6;
    m.viewOctave = 1;
    m.gate = 0.3f;
    auto& p = m.patterns[5];
    p.length = 12; p.resolution = 8; p.direction = 2; p.shuffle = true;
    p.note[11] = 99; p.gate[11] = 77; p.tie[11] = true; p.curve[11] = 0; p.curve[10] = 127;

    juce::XmlElement x ("Device");
    m.saveState (x);
    auto copy = findDeviceType (MonoSequencer::typeID)->create();
    copy->loadState (x);
    auto& c = *static_cast<MonoSequencer*> (copy.get());
    CHECK (c.name == "Acid" && c.curveDest.load() == (int) mono::CurveDest::PitchBend && c.curveCC.load() == 12);
    CHECK (c.bipolar.load() && c.curveSmooth.load() && c.transpose.load() == -5 && c.key.load() == 9 && c.scale.load() == 6);
    CHECK (c.viewOctave.load() == 1 && std::abs (c.gate.load() - 0.3f) < 0.001f);
    const auto d = c.snapshot (5);
    CHECK (d.length == 12 && d.resolution == 8 && d.direction == 2 && d.shuffle);
    CHECK (d.note[11] == 99 && d.gate[11] == 77 && d.tie[11] && d.curve[11] == 0 && d.curve[10] == 127 && d.curve[9] == mono::kEmpty);
    CHECK (c.snapshot (0).isEmpty());
    CHECK_NEAR (c.patternBeats (5), 12 * 0.125, 1.0e-9);

    // MIDI file: one note per sounding step of a pass (ties of the same pitch merge).
    MonoSequencer e;
    e.patterns[0].length = 8;
    for (int s : { 0, 2, 4, 5, 6 }) { e.patterns[0].gate[(size_t) s] = 100; }
    e.patterns[0].tie[4] = true;                            // 4 -> 5 same pitch: one note
    e.patterns[0].curve[0] = 50;
    const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sp_mono_test.mid");
    e.writeMidiFile (0, 120.0, f);
    juce::MidiFile mf;
    juce::FileInputStream in (f);
    CHECK (in.openedOk() && mf.readFrom (in));
    int ons = 0, ccs = 0;
    if (mf.getNumTracks() > 0)
        for (auto* ev : *mf.getTrack (0))
        {
            ons += ev->message.isNoteOn() ? 1 : 0;
            ccs += ev->message.isController() ? 1 : 0;
        }
    CHECK (ons == 4);
    CHECK (ccs == 2);                                       // 50, then 0
    f.deleteFile();
}

//==============================================================================
// Chord Pattern Sequencer
chord::PatternData chordData (const char* rhythm, int resolution = 2, bool sustain = false)
{
    chord::PatternData d;
    d.bars = 1;
    d.resolution = resolution;
    d.length = (int) std::strlen (rhythm);
    d.sustain = sustain;
    for (int i = 0; i < chord::kMaxSteps; ++i)
        d.rhythm[i] = i < d.length ? rhythm[i] : '.';
    for (auto& c : d.chords) c = 0;
    return d;
}

chord::Setup chordSetup (int instrument = 0)
{
    chord::Setup s;
    s.instrument = instrument;
    s.strumMs = 10.0f;
    s.humanize = 0.0f;
    s.gate = 0.9f;
    return s;
}

void testChordVoicingAndNames()
{
    auto s = chordSetup();
    // Guitar, C major: a barre shape with the root on the low string.
    auto v = ChordSequencer::voicing (s, 0, (int) chord::ChordType::Triad);
    const int c[6] = { 48, 55, 60, 64, 67, 72 };
    CHECK (v.count == 6 && v.treble == 2);
    for (int i = 0; i < 6 && i < v.count; ++i) CHECK (v.note[i] == c[i]);
    v = ChordSequencer::voicing (s, 5, (int) chord::ChordType::Triad);      // A minor
    CHECK (v.note[0] == 45 && v.note[3] - v.note[0] == 15);                 // minor third, an octave up
    CHECK (ChordSequencer::voicing (s, 0, (int) chord::ChordType::Power).count == 3);
    s.octave = 1;
    CHECK (ChordSequencer::voicing (s, 0, 0).note[0] == 60);

    // Piano: the root in the left hand, the right hand in the inversion nearest middle C.
    auto p = chordSetup (1);
    v = ChordSequencer::voicing (p, 0, (int) chord::ChordType::Triad);
    CHECK (v.count == 4 && v.treble == 1 && v.note[0] == 36 && v.note[1] == 60 && v.note[2] == 64 && v.note[3] == 67);
    v = ChordSequencer::voicing (p, 4, (int) chord::ChordType::Seventh);    // G7: G B D F
    CHECK (v.count == 5 && v.note[0] == 43);
    for (int i = 1; i < v.count; ++i)
    {
        const int pc = v.note[i] % 12;
        CHECK (pc == 7 || pc == 11 || pc == 2 || pc == 5);
        CHECK (std::abs (v.note[i] - 62) <= 9);
    }

    CHECK (ChordSequencer::chordName (s, 0, 0) == "C");
    CHECK (ChordSequencer::chordName (s, 5, 0) == "Am");
    CHECK (ChordSequencer::chordName (s, 6, 0) == "Bdim");
    CHECK (ChordSequencer::chordName (s, 0, (int) chord::ChordType::Seventh) == "Cmaj7");
    CHECK (ChordSequencer::chordName (s, 4, (int) chord::ChordType::Seventh) == "G7");
    CHECK (ChordSequencer::chordName (s, 1, (int) chord::ChordType::Seventh) == "Dm7");
    CHECK (ChordSequencer::chordName (s, 6, (int) chord::ChordType::Seventh) == "Bm7b5");
    CHECK (ChordSequencer::chordName (s, 0, (int) chord::ChordType::Sus4) == "Csus4");
    CHECK (ChordSequencer::chordName (s, 3, (int) chord::ChordType::Sus4) == "Fsus(#4)");
    CHECK (ChordSequencer::chordName (s, 0, (int) chord::ChordType::Power) == "C5");
    CHECK (ChordSequencer::romanName (s, 5) == "vi");
}

void testChordStrokes()
{
    const double bpms = 120.0 / 60000.0;   // beats per ms at 120 BPM
    const auto s = chordSetup();

    // Down strum: every string, low to high, 10 ms apart; ends at the gate before the next step.
    auto d = chordData ("D...");
    auto st = ChordSequencer::strokeNotes (d, s, 0, bpms);
    CHECK (st.count == 6);
    for (int i = 0; i < st.count; ++i)
    {
        CHECK_NEAR (st.hits[(size_t) i].start, i * 10.0 * bpms, 1.0e-9);
        if (i > 0) CHECK (st.hits[(size_t) i].pitch > st.hits[(size_t) i - 1].pitch);
        CHECK_NEAR (st.hits[(size_t) i].start + st.hits[(size_t) i].length, 0.25 * 0.9, 1.0e-6);
        CHECK (st.hits[(size_t) i].velocity == 100);
    }

    // Up strum: the top four strings, high to low, a little softer; small letters softer still.
    d = chordData ("U.u.");
    st = ChordSequencer::strokeNotes (d, s, 0, bpms);
    CHECK (st.count == 4 && st.hits[0].pitch == 72 && st.hits[3].pitch == 60 && st.hits[0].velocity == 85);
    CHECK (ChordSequencer::strokeNotes (d, s, 2, bpms).hits[0].velocity == 51);

    // A piano plays its chord (almost) together.
    st = ChordSequencer::strokeNotes (chordData ("D..."), chordSetup (1), 0, bpms);
    CHECK (st.count == 4 && st.hits[3].start < 0.01);

    // Holds carry the note on; rests and other strokes end it.
    st = ChordSequencer::strokeNotes (chordData ("D--."), s, 0, bpms);
    CHECK_NEAR (st.hits[0].length, 0.75 * 0.9, 1.0e-6);

    // Muted strokes are short; a rasgueado is four strums in one step.
    CHECK (ChordSequencer::strokeNotes (chordData ("X..."), s, 0, bpms).hits[0].length < 0.1);
    st = ChordSequencer::strokeNotes (chordData ("R..."), s, 0, bpms);
    CHECK (st.count == 24);
    for (int i = 6; i < st.count; ++i)    // each strum ends before the next one starts
        if (st.hits[(size_t) i].pitch == st.hits[(size_t) i - 6].pitch)
            CHECK (st.hits[(size_t) i - 6].start + st.hits[(size_t) i - 6].length < st.hits[(size_t) i].start);

    // Single notes: B bass, F the fifth, digits from the bottom (past the top: an octave up).
    auto one = [&] (const char* r) { return ChordSequencer::strokeNotes (chordData (r), s, 0, bpms).hits[0].pitch; };
    CHECK (one ("B...") == 48 && one ("F...") == 55 && one ("O...") == 60 && one ("4...") == 64 && one ("7...") == 72);
    CHECK (ChordSequencer::strokeNotes (chordData ("P..."), s, 0, bpms).count == 2);
    CHECK (ChordSequencer::strokeNotes (chordData ("-..."), s, 0, bpms).count == 0);

    // Let ring: a note sounds until the same string again (here the next pass of "13--").
    st = ChordSequencer::strokeNotes (chordData ("13--", 2, true), s, 0, bpms);
    CHECK (st.count == 1 && st.hits[0].pitch == 48);
    CHECK (st.hits[0].length > 0.95 && st.hits[0].length < 1.0);
    // ... or a rest, or a new chord.
    st = ChordSequencer::strokeNotes (chordData ("1.3-", 2, true), s, 0, bpms);
    CHECK (st.hits[0].length < 0.25);
    d = chordData ("1", 0, true);
    d.bars = 2;
    d.chords[1] = 4;
    st = ChordSequencer::strokeNotes (d, s, 0, bpms);           // 1/8 steps: rings until the G of bar 2
    CHECK (st.hits[0].length < 0.5);

    // Humanize changes timing and velocity, but the same way every time.
    auto h = chordSetup();
    h.humanize = 1.0f;
    const auto a = ChordSequencer::strokeNotes (chordData ("D..."), h, 0, bpms);
    const auto b = ChordSequencer::strokeNotes (chordData ("D..."), h, 0, bpms);
    bool differs = false;
    for (int i = 0; i < a.count; ++i)
    {
        CHECK (a.hits[(size_t) i].start == b.hits[(size_t) i].start && a.hits[(size_t) i].velocity == b.hits[(size_t) i].velocity);
        differs = differs || a.hits[(size_t) i].velocity != 100;
    }
    CHECK (differs);
}

void testChordStyles()
{
    juce::StringArray ids;
    for (int i = 0; i < chord::kNumStyles; ++i)
    {
        const auto& st = chord::kStyles[i];
        CHECK (! ids.contains (st.id));
        ids.add (st.id);
        CHECK (chord::findStyle (st.id) == i);
        const int len = (int) std::strlen (st.rhythm);
        CHECK (len >= 1 && len <= chord::kMaxSteps);
        for (int k = 0; k < len; ++k) CHECK (chord::isStroke (st.rhythm[k]));
        CHECK (chord::kStepsPerBar[st.resolution] % len == 0);          // whole passes per bar
        CHECK (st.category < chord::kNumCategories[st.instrument]);
    }
    for (int inst = 0; inst < chord::kNumInstruments; ++inst)           // every technique has styles
        for (int cat = 0; cat < chord::kNumCategories[inst]; ++cat)
        {
            int n = 0;
            for (int i = 0; i < chord::kNumStyles; ++i)
                n += chord::kStyles[i].instrument == inst && chord::kStyles[i].category == cat ? 1 : 0;
            CHECK (n >= 3);
        }
    CHECK (chord::findStyle ("nope") == -1);

    ChordSequencer c;
    c.applyStyle (0, chord::findStyle ("g-folk"));
    const auto d = c.snapshot (0);
    CHECK (d.length == 8 && d.resolution == 0 && juce::String (d.rhythm, 8) == "D-Du-uDu" && ! d.sustain);
    CHECK (c.styleName (0) == "Folk D-DU-UDU");
    c.patterns[0].rhythm[3] = 'U';
    CHECK (c.styleName (0).isEmpty());                                   // edited: an own rhythm
    c.instrument = 1;
    c.applyStyle (0, chord::findStyle ("p-alberti"));
    CHECK (c.styleName (0) == "Alberti bass" && c.snapshot (0).sustain == false);
}

void testChordPlaysInTime()
{
    Rig r;
    auto& c = *static_cast<ChordSequencer*> (r.proc.addDevice (ChordSequencer::typeID));
    c.humanize = 0.0f;
    c.strum = 10.0f;
    auto d = chordData ("D.......", 0);      // one down strum per bar of 1/8
    for (auto& x : d.chords) x = 0;
    c.restore (0, d);

    r.head.playing = true;
    auto ev = r.run (2.1);                   // 120 BPM: a bar = 96000 samples
    const auto low = noteOns (ev, 48), high = noteOns (ev, 72);
    CHECK (low.size() == 2 && high.size() == 2);
    if (low.size() == 2 && high.size() == 2)
    {
        CHECK_NEAR (low[0], 0, 1);
        CHECK_NEAR (low[1], 96000, 1);
        CHECK_NEAR (high[0], 5 * 480, 2);    // the sixth string 50 ms later
    }
    CHECK (noteOns (ev).size() == 12);

    // Every note ends, also when the transport stops in the middle.
    r.head.playing = false;
    auto rest = r.run (0.2);
    ev.insert (ev.end(), rest.begin(), rest.end());
    int balance = 0;
    for (auto& e : ev) balance += e.msg.isNoteOn() ? 1 : e.msg.isNoteOff() ? -1 : 0;
    CHECK (balance == 0);

    // Off: silent, still counting.
    c.muted = true;
    r.head.playing = true;
    CHECK (noteOns (r.run (1.0)).empty());
}

void testChordEditsStateAndExport()
{
    ChordSequencer c;
    juce::Random rng (3);
    for (int p = 0; p < chord::kPatterns; ++p)
        CHECK (c.isPatternUsed (p));                     // every pattern starts with a style
    c.clearPattern (2);
    CHECK (! c.isPatternUsed (2));
    c.varyRhythm (2, rng);
    CHECK (! c.isPatternUsed (2));                       // an empty rhythm stays empty
    c.newPattern (2, rng);
    CHECK (c.isPatternUsed (2) && chord::kStyles[c.snapshot (2).style].instrument == 0);
    for (int i = 0; i < 20; ++i)
    {
        c.varyRhythm (2, rng);
        c.newHarmony (2, rng);
    }
    const auto v = c.snapshot (2);
    for (int i = 0; i < chord::kMaxSteps; ++i) CHECK (chord::isStroke (v.rhythm[i]));
    for (int b = 0; b < chord::kMaxBars; ++b) CHECK (v.chords[b] >= 0 && v.chords[b] <= 6);

    auto d = chordData ("D-du", 3);
    d.bars = 2;
    c.restore (4, d);
    c.shiftRhythm (4, 1);
    CHECK (juce::String (c.snapshot (4).rhythm, 4) == "uD-d");
    CHECK_NEAR (c.patternBeats (4), 8.0, 1.0e-9);

    c.name = "Strums";
    c.instrument = 1; c.key = 2; c.mode = 5; c.octave = -1; c.velocity = 90;
    c.gate = 0.5f; c.strum = 25.0f; c.swing = 0.3f; c.humanize = 0.4f;
    c.patterns[4].types[1] = (int) chord::ChordType::Add9;
    c.patterns[4].sustain = true;
    juce::XmlElement x ("Device");
    c.saveState (x);
    auto copy = findDeviceType (ChordSequencer::typeID)->create();
    copy->loadState (x);
    auto& e = *static_cast<ChordSequencer*> (copy.get());
    CHECK (e.name == "Strums" && e.instrument.load() == 1 && e.key.load() == 2 && e.mode.load() == 5 && e.octave.load() == -1);
    CHECK (e.velocity.load() == 90 && std::abs (e.gate.load() - 0.5f) < 0.001f && std::abs (e.strum.load() - 25.0f) < 0.001f);
    CHECK (std::abs (e.swing.load() - 0.3f) < 0.001f && std::abs (e.humanize.load() - 0.4f) < 0.001f);
    const auto l = e.snapshot (4);
    CHECK (l.bars == 2 && l.resolution == 3 && l.length == 4 && l.sustain && l.types[1] == (int) chord::ChordType::Add9);
    CHECK (juce::String (l.rhythm, 4) == "uD-d");
    CHECK (l.style == c.snapshot (4).style);

    // MIDI file: a pass of the loop, every note ended.
    ChordSequencer m;
    m.humanize = 0.0f;
    m.restore (0, chordData ("D.U.", 2));               // 1 bar of 1/16: 4 down + 4 up strums
    const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sp_chord_test.mid");
    m.writeMidiFile (0, 120.0, f);
    juce::MidiFile mf;
    juce::FileInputStream in (f);
    CHECK (in.openedOk() && mf.readFrom (in));
    int ons = 0, offs = 0;
    if (mf.getNumTracks() > 0)
        for (auto* ev : *mf.getTrack (0))
        {
            ons += ev->message.isNoteOn() ? 1 : 0;
            offs += ev->message.isNoteOff() ? 1 : 0;
        }
    CHECK (ons == 4 * 6 + 4 * 4 && offs == ons);
    f.deleteFile();
}

void testTimelinePanelForgetsRemovedDevices()
{
    // The panel is built with the editor and stays alive while the timeline is off. Turning the
    // timeline on lays it out before its first refresh: it must not use a device removed meanwhile.
    SuperPatternProcessor proc;
    proc.setOutputDevice ({});
    proc.setClockInput ({});
    proc.addDevice (DrumSequencer::typeID);
    auto* gone = proc.addDevice (MonoSequencer::typeID);

    ui::TimelinePanel panel (proc);
    ui::TimelineView* view = nullptr;
    for (auto* c : panel.getChildren())
        if (auto* v = dynamic_cast<ui::TimelineView*> (c)) view = v;
    CHECK (view != nullptr);
    if (view == nullptr) return;
    CHECK (view->numTracks() == 2);

    proc.removeDevice (gone);
    panel.setBounds (0, 0, 1200, 300);         // what showing the panel does, before any refresh
    CHECK (view->numTracks() == 1);
}

//==============================================================================
// Timeline
using timeline::Clip;

/** Note times in beats from `start` (120 BPM at 48 kHz). */
std::vector<double> beatsOf (const std::vector<long>& samples, long start)
{
    std::vector<double> r;
    for (auto s : samples) r.push_back ((double) (s - start) / 24000.0);
    return r;
}

bool sameBeats (const std::vector<double>& got, std::initializer_list<double> want)
{
    if (got.size() != want.size()) return false;
    size_t i = 0;
    for (double w : want)
        if (std::abs (got[i++] - w) > 0.03) return false;
    return true;
}

/** Pattern p: one hit on step 0 of lane `lane`, `steps` sixteenths long. */
void onePatternHit (DrumSequencer& d, int p, int lane, int steps)
{
    d.patterns[(size_t) p].length = steps;
    d.patterns[(size_t) p].steps[(size_t) lane][0].level = Hard;
}

void testTimelineArrangement()
{
    Rig r;
    auto& d = r.addDrum();
    onePatternHit (d, 0, 0, 16);   // A1: 4 beats, kick
    onePatternHit (d, 1, 1, 8);    // A2: 2 beats, snare
    d.track.setClips ({ Clip (0, 2), Clip (1, 1) });
    r.proc.timelineEnabled = true;
    CHECK_NEAR (r.proc.songLength(), 10.0, 1.0e-9);

    r.head.playing = true;
    long t0 = r.t;
    auto ev = r.run (9.9);                                // 19.8 beats: the 10-beat song twice
    CHECK (sameBeats (beatsOf (noteOns (ev, 36), t0), { 0, 4, 10, 14 }));
    CHECK (sameBeats (beatsOf (noteOns (ev, 38), t0), { 8, 18 }));

    // A pattern gets shorter: its clips and everything after them move.
    r.head.playing = false;
    r.run (0.05);
    d.patterns[0].length = 8;                             // A1 is now 2 beats
    CHECK_NEAR (r.proc.songLength(), 6.0, 1.0e-9);
    r.head.ppq = 0.0;
    r.head.playing = true;
    t0 = r.t;
    ev = r.run (2.9);                                     // 5.8 beats
    CHECK (sameBeats (beatsOf (noteOns (ev, 36), t0), { 0, 2 }));
    CHECK (sameBeats (beatsOf (noteOns (ev, 38), t0), { 4 }));

    // Timeline off: the device plays its own selected pattern again.
    r.head.playing = false;
    r.run (0.05);
    r.proc.timelineEnabled = false;
    d.selectedPattern = 1;
    r.head.ppq = 0.0;
    r.head.playing = true;
    t0 = r.t;
    ev = r.run (2.9);
    CHECK (noteOns (ev, 36).empty());
    CHECK (sameBeats (beatsOf (noteOns (ev, 38), t0), { 0, 2, 4 }));
}

void testTimelineShortTracksRestsAndLoop()
{
    Rig r;
    auto& a = r.addDrum();
    auto& b = r.addDrum();
    b.channel = 2;
    onePatternHit (a, 0, 0, 16);                           // 4 beats
    onePatternHit (b, 0, 0, 16);
    a.track.setClips ({ Clip (0, 3) });                    // 12 beats: the song length
    b.track.setClips ({ Clip (timeline::kRest, 1), Clip (0, 1) });   // a bar of rest, then A1
    r.proc.timelineEnabled = true;
    CHECK_NEAR (r.proc.songLength(), 12.0, 1.0e-9);

    r.head.playing = true;
    long t0 = r.t;
    auto ev = r.run (11.9);                                // 23.8 beats
    CHECK (sameBeats (beatsOf (noteOns (ev, 36, 10), t0), { 0, 4, 8, 12, 16, 20 }));
    // b: rest, A1, then A1 keeps going until the song starts again.
    CHECK (sameBeats (beatsOf (noteOns (ev, 36, 2), t0), { 4, 8, 16, 20 }));

    // Without loop the song does not start again: every track holds its last clip.
    r.head.playing = false;
    r.run (0.05);
    r.proc.timelineLoop = false;
    r.head.ppq = 0.0;
    r.head.playing = true;
    t0 = r.t;
    ev = r.run (8.4);                                      // 16.8 beats
    CHECK (sameBeats (beatsOf (noteOns (ev, 36, 2), t0), { 4, 8, 12, 16 }));
}

void testTimelineClipValues()
{
    Rig r;
    auto& d = r.addDrum();
    onePatternHit (d, 0, 0, 16);
    d.velHard = 100;
    Clip loud (0, 1), quiet (0, 1);
    loud.values[DrumSequencer::pVolume] = 110.0f;
    quiet.values[DrumSequencer::pVolume] = 40.0f;
    quiet.values[DrumSequencer::pVelocity] = 0.5f;
    d.track.setClips ({ loud, quiet, Clip (0, 1) });
    r.proc.timelineEnabled = true;

    r.head.playing = true;
    const auto ev = r.run (5.9);                           // 11.8 beats: three clips
    std::vector<int> vels, volumes;
    for (auto& e : ev)
    {
        if (e.msg.isNoteOn()) vels.push_back (e.msg.getVelocity());
        if (e.msg.isController() && e.msg.getControllerNumber() == 7) volumes.push_back (e.msg.getControllerValue());
    }
    CHECK (vels == std::vector<int> ({ 100, 50, 100 }));  // the third clip sets nothing: own value
    CHECK (volumes == std::vector<int> ({ 110, 40 }));    // sent when it changes, not again for clip 3

    // Timeline off: the device's own values apply.
    r.proc.timelineEnabled = false;
    r.run (0.05);
    CHECK_NEAR (d.automated (DrumSequencer::pVelocity, 1.0f), 1.0, 1.0e-6);
}

void testTimelineMelodyStartsAtClip()
{
    // A clip starts its pattern from the first step, wherever it is on the timeline.
    auto firstPitches = [] (bool arranged)
    {
        Rig r;
        auto& m = r.addMelody();
        m.patterns[0].bars = 1;
        m.patterns[1].bars = 1;
        m.patterns[1].rotate = 3;                          // different rhythm for the first clip
        if (arranged)
        {
            m.track.setClips ({ Clip (1, 1), Clip (0, 2) });
            r.proc.timelineEnabled = true;
        }
        r.head.playing = true;
        auto ev = r.run (arranged ? 5.9 : 3.9);
        std::vector<std::pair<double, int>> notes;
        for (auto& e : ev)
            if (e.msg.isNoteOn())
            {
                const double beat = (double) e.sample / 24000.0 - (arranged ? 4.0 : 0.0);
                if (beat > -0.01) notes.push_back ({ beat, e.msg.getNoteNumber() });
            }
        return notes;
    };
    const auto plain = firstPitches (false), arranged = firstPitches (true);
    CHECK (! plain.empty() && plain.size() == arranged.size());
    for (size_t i = 0; i < juce::jmin (plain.size(), arranged.size()); ++i)
    {
        CHECK_NEAR (plain[i].first, arranged[i].first, 0.03);
        CHECK (plain[i].second == arranged[i].second);
    }
}

void testSongPlace()
{
    timeline::Song song;
    song.lengthBeats = 16.0;
    song.loopStart = 4.0;
    song.loopEnd = 12.0;

    auto at = [&] (double t) { return song.place (t); };
    CHECK_NEAR (song.timeOf (5.0, 3), 21.0, 1e-9);          // the inverse of place()
    CHECK_NEAR (song.timeOf (2.0, 3), 2.0, 1e-9);
    CHECK_NEAR (song.timeOf (13.0), 13.0, 1e-9);             // after a loop forever: wraps into it
    CHECK (song.passesWithin (32.0) == 3);                   // 4 intro + 3 x 8 + 4 after the loop
    CHECK (song.passesWithin (10.0) == 1);
    CHECK_NEAR (at (2.0).pos, 2.0, 1e-9);   CHECK (at (2.0).pass == 0);
    CHECK_NEAR (at (5.0).pos, 5.0, 1e-9);   CHECK (at (5.0).pass == 1);
    CHECK_NEAR (at (5.0).linearFor, 7.0, 1e-9);
    CHECK_NEAR (at (12.0).pos, 4.0, 1e-9);  CHECK (at (12.0).pass == 2);
    CHECK_NEAR (at (21.0).pos, 5.0, 1e-9);  CHECK (at (21.0).pass == 3);

    song.loopCount = 2;                      // the loop section plays twice, then the song goes on
    CHECK_NEAR (at (19.0).pos, 11.0, 1e-9); CHECK (at (19.0).pass == 2);
    CHECK_NEAR (at (20.0).pos, 12.0, 1e-9); CHECK (at (20.0).pass == 0);
    CHECK_NEAR (at (30.0).pos, 22.0, 1e-9);
    CHECK_NEAR (song.timeOf (11.0, 2), 19.0, 1e-9);
    CHECK_NEAR (song.timeOf (11.0, 5), 19.0, 1e-9);          // there are only 2 passes
    CHECK_NEAR (song.timeOf (22.0), 30.0, 1e-9);

    song.endOn = true;                       // end marker at the song end (16)
    CHECK (! at (23.0).ended);
    CHECK_NEAR (at (23.0).linearFor, 1.0, 1e-9);
    CHECK (at (24.0).ended);

    song.loop = false;
    song.end = 6.0;
    CHECK (! at (5.9).ended);
    CHECK (at (6.0).ended);
}

/** A1..A4: one bar each, a hit on lane p (notes 36, 38, 42, 46) on the first step. */
DrumSequencer& fourBars (Rig& r)
{
    auto& d = r.addDrum();
    for (int p = 0; p < 4; ++p)
        onePatternHit (d, p, p, 16);
    d.track.setClips ({ Clip (0, 1), Clip (1, 1), Clip (2, 1), Clip (3, 1) });
    r.proc.timelineEnabled = true;
    return d;
}

void testTimelineLoopSection()
{
    {
        Rig r;
        fourBars (r);
        r.proc.loopStart = 4.0;                            // loop bars 2-3 forever
        r.proc.loopEnd = 12.0;
        r.head.playing = true;
        const long t0 = r.t;
        const auto ev = r.run (11.9);                      // 23.8 beats
        CHECK (sameBeats (beatsOf (noteOns (ev, 36), t0), { 0 }));
        CHECK (sameBeats (beatsOf (noteOns (ev, 38), t0), { 4, 12, 20 }));
        CHECK (sameBeats (beatsOf (noteOns (ev, 42), t0), { 8, 16 }));
        CHECK (noteOns (ev, 46).empty());
        CHECK (r.proc.loopPass.load() == 3);
    }
    {
        Rig r;
        fourBars (r);
        r.proc.loopStart = 4.0;                            // loop bars 2-3 twice, then go on
        r.proc.loopEnd = 12.0;
        r.proc.loopCount = 2;
        r.head.playing = true;
        const long t0 = r.t;
        const auto ev = r.run (13.9);                      // 27.8 beats
        CHECK (sameBeats (beatsOf (noteOns (ev, 36), t0), { 0 }));
        CHECK (sameBeats (beatsOf (noteOns (ev, 38), t0), { 4, 12 }));
        CHECK (sameBeats (beatsOf (noteOns (ev, 42), t0), { 8, 16 }));
        CHECK (sameBeats (beatsOf (noteOns (ev, 46), t0), { 20, 24 }));   // A4, then held after the song
    }
    {
        Rig r;
        fourBars (r);
        r.proc.loopStart = 4.0;                            // ... and an end marker at the song end
        r.proc.loopEnd = 12.0;
        r.proc.loopCount = 2;
        r.proc.endEnabled = true;
        r.head.playing = true;
        const long t0 = r.t;
        const auto ev = r.run (15.9);                      // 31.8 beats
        CHECK (sameBeats (beatsOf (noteOns (ev, 46), t0), { 20 }));      // silent from beat 24 on
        CHECK (r.proc.songEnded.load());
    }
    {
        Rig r;
        fourBars (r);
        r.proc.timelineLoop = false;                       // no loop, end after bar 2
        r.proc.endEnabled = true;
        r.proc.endPosition = 8.0;
        r.head.playing = true;
        const long t0 = r.t;
        const auto ev = r.run (7.9);                       // 15.8 beats
        CHECK (sameBeats (beatsOf (noteOns (ev), t0), { 0, 4 }));
    }
}

void testTimelineTransport()
{
    {
        Rig r;                                             // Play all (no sync): stops at the end marker
        fourBars (r);
        r.proc.timelineLoop = false;
        r.proc.endEnabled = true;
        r.proc.endPosition = 8.0;
        r.proc.playAll = true;
        const long t0 = r.t;
        const auto ev = r.run (4.5);                       // 9 beats
        CHECK (sameBeats (beatsOf (noteOns (ev), t0), { 0, 4 }));
        CHECK (! r.proc.playAll.load());
        CHECK (! r.proc.transportPlaying.load());
    }
    {
        Rig r;                                             // synced: silent at the end, the host still plays
        auto& d = fourBars (r);
        auto clips = d.track.getClips();
        clips[0].values[timeline::kVolume] = 50.0f;
        clips[0].values[DrumSequencer::pGate] = 0.25f;
        d.track.setClips (clips);
        r.proc.timelineLoop = false;
        r.proc.endEnabled = true;
        r.proc.endPosition = 8.0;
        r.head.playing = true;
        auto ev = r.run (5.0);                             // 10 beats
        CHECK (r.proc.transportPlaying.load());
        CHECK (r.proc.songEnded.load());
        int vol = -1;
        for (auto& e : ev)
            if (e.msg.isController() && e.msg.getControllerNumber() == 7) vol = e.msg.getControllerValue();
        CHECK (vol == 50);

        r.head.playing = false;                            // stop: everything back to normal
        ev = r.run (0.1);
        vol = -1;
        for (auto& e : ev)
            if (e.msg.isController() && e.msg.getControllerNumber() == 7) vol = e.msg.getControllerValue();
        CHECK (vol == 100);
        CHECK (! r.proc.songEnded.load());
        CHECK_NEAR (d.automated (DrumSequencer::pGate, 0.8f), 0.8f, 1e-6);
    }
    {
        Rig r;                                             // the host loops bars 1-8: fit the loop into it
        fourBars (r);
        r.proc.loopStart = 4.0;
        r.proc.loopEnd = 12.0;
        r.head.looping = true;
        r.head.loopTo = 32.0;
        r.run (0.05);
        CHECK_NEAR (r.proc.hostLoopEnd.load(), 32.0, 1e-9);
        CHECK (r.proc.currentSong().loopCount == 3);
        r.proc.loopCount = 2;                              // REPEAT stays the maximum
        CHECK (r.proc.currentSong().loopCount == 2);
        r.proc.loopCount = 0;
        r.proc.fitToHost = false;                          // the user says no
        CHECK (r.proc.currentSong().loopCount == 0);
        r.proc.fitToHost = true;
        r.head.looping = false;                            // the host gives no range: as set
        r.run (0.05);
        CHECK (r.proc.hostLoopEnd.load() < 0.0);
        CHECK (r.proc.currentSong().loopCount == 0);
    }
    {
        Rig r;                                             // play from bar 3
        fourBars (r);
        r.proc.cuePosition = 8.0;
        r.head.playing = true;
        const long t0 = r.t;
        const auto ev = r.run (5.9);                       // 11.8 beats
        CHECK (sameBeats (beatsOf (noteOns (ev, 42), t0), { 0 }));
        CHECK (sameBeats (beatsOf (noteOns (ev, 46), t0), { 4 }));
        CHECK (sameBeats (beatsOf (noteOns (ev, 36), t0), { 8 }));
        CHECK (noteOns (ev, 38).empty());
    }
    {
        Rig r;                                             // jump to bar 3 while playing (keeps the beat in the bar)
        fourBars (r);
        r.head.playing = true;
        const long t0 = r.t;
        auto ev = r.run (1.0);                             // 2 beats into A1
        r.proc.seekRequest = 8.0;
        const auto more = r.run (2.9);
        ev.insert (ev.end(), more.begin(), more.end());
        CHECK (sameBeats (beatsOf (noteOns (ev, 36), t0), { 0 }));
        CHECK (noteOns (ev, 38).empty());
        CHECK (noteOns (ev, 42).empty());                  // bar 3 was entered at its 3rd beat
        CHECK (sameBeats (beatsOf (noteOns (ev, 46), t0), { 4 }));
        CHECK_NEAR (r.proc.cuePosition.load(), 0.0, 1e-9); // the engine doesn't move the cue (the UI does)
    }
}

void testTimelineSoloRun()
{
    Rig r;                                                 // RUN while stopped ignores the track
    auto& d = fourBars (r);
    auto clips = d.track.getClips();
    clips[0].values[DrumSequencer::pGate] = 0.25f;
    d.track.setClips (clips);
    d.selectedPattern = 2;                                 // A3: note 42
    d.running = true;
    const long t0 = r.t;
    const auto ev = r.run (4.9);                           // 9.8 beats
    CHECK (sameBeats (beatsOf (noteOns (ev, 42), t0), { 0, 4, 8 }));
    CHECK (noteOns (ev, 36).empty());
    CHECK (d.selectedPattern.load() == 2);                 // not switched to the track's A1
    CHECK_NEAR (d.automated (DrumSequencer::pGate, 0.8f), 0.8f, 1e-6);
}

std::vector<double> exportedOns (const juce::MidiMessageSequence& seq, int note)
{
    std::vector<double> r;
    for (auto* e : seq)
        if (e->message.isNoteOn() && e->message.getNoteNumber() == note)
            r.push_back (e->message.getTimeStamp());
    return r;
}

void testSongExport()
{
    Rig r;
    auto& d = fourBars (r);
    d.selectedPattern = 3;
    r.proc.loopStart = 4.0;                                // bars 2-3 twice, then bar 4
    r.proc.loopEnd = 12.0;
    r.proc.loopCount = 2;
    auto s = r.proc.songExportSettings();
    CHECK (s.song.endOn);
    CHECK_NEAR (songexport::lengthBeats (s.song), 24.0, 1e-9);
    auto seq = songexport::renderDevice (d, s);
    CHECK (sameBeats (exportedOns (seq, 36), { 0 }));
    CHECK (sameBeats (exportedOns (seq, 38), { 4, 12 }));
    CHECK (sameBeats (exportedOns (seq, 42), { 8, 16 }));
    CHECK (sameBeats (exportedOns (seq, 46), { 20 }));
    int ons = 0, offs = 0;
    for (auto* e : seq)
    {
        ons += e->message.isNoteOn() ? 1 : 0;
        offs += e->message.isNoteOff() ? 1 : 0;
    }
    CHECK (ons == 6 && offs == 6);                         // every note ends
    CHECK (d.selectedPattern.load() == 3);                 // the device itself isn't touched

    r.proc.loopCount = 0;                                  // a loop forever is exported once
    s = r.proc.songExportSettings();
    CHECK_NEAR (songexport::lengthBeats (s.song), 16.0, 1e-9);
    seq = songexport::renderDevice (d, s);
    CHECK (sameBeats (exportedOns (seq, 46), { 12 }));

    r.proc.endEnabled = true;                              // the end marker cuts the export
    r.proc.endPosition = 8.0;
    s = r.proc.songExportSettings();
    CHECK_NEAR (songexport::lengthBeats (s.song), 8.0, 1e-9);
    r.proc.endEnabled = false;

    // Files: one with a track per device, or one per device
    auto& m = r.addMelody();
    m.name = "Bass";
    d.name = "Drums";
    s = r.proc.songExportSettings();
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sp-song-export");
    dir.deleteRecursively();
    const auto one = dir.getChildFile ("song.mid");
    CHECK (songexport::writeOneFile ({ &d, &m }, s, one));
    juce::MidiFile mf;
    {
        juce::FileInputStream in (one);
        CHECK (in.openedOk() && mf.readFrom (in));
    }
    CHECK (mf.getNumTracks() == 3);                        // tempo track + 2 devices
    CHECK (mf.getTimeFormat() == 960);
    const auto files = songexport::writeSeparateFiles ({ &d, &m }, s, dir);
    CHECK (files.size() == 2);
    CHECK (dir.getChildFile ("Drums.mid").existsAsFile() && dir.getChildFile ("Bass.mid").existsAsFile());
    dir.deleteRecursively();
}

void testTimelineState()
{
    SuperPatternProcessor p;
    auto* d = static_cast<DrumSequencer*> (p.addDevice (DrumSequencer::typeID));
    auto* m = static_cast<MelodySequencer*> (p.addDevice (MelodySequencer::typeID));
    p.addDevice (DrumSequencer::typeID);                   // empty track: gets seeded
    d->selectedPattern = 5;
    Clip c (9, 4);
    c.values[DrumSequencer::pGate] = 0.25f;
    d->track.setClips ({ c, Clip (timeline::kRest, 2) });
    d->track.shownLanes = { DrumSequencer::pGate, DrumSequencer::pMute };
    Clip low (2, 1);
    low.values[MelodySequencer::pOctave] = -1.0f;          // a negative value is still a value
    m->track.setClips ({ low });
    p.timelineEnabled = true;
    p.timelineLoop = false;
    p.timelineHeight = 333;
    p.loopStart = 8.0;
    p.loopEnd = 24.0;
    p.loopCount = 3;
    p.endEnabled = true;
    p.endPosition = 40.0;
    p.fitToHost = false;
    p.seedEmptyTracks();
    CHECK (p.getDevices()[2]->track.size() == 1);
    CHECK (d->track.size() == 2);                          // not touched by the seeding

    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sp-timeline.superpattern");
    CHECK (p.saveProject (file));
    SuperPatternProcessor q;
    CHECK (q.loadProject (file));
    CHECK (q.timelineEnabled.load() && ! q.timelineLoop.load() && q.timelineHeight == 333);
    CHECK (q.loopStart.load() == 8.0 && q.loopEnd.load() == 24.0 && q.loopCount.load() == 3);
    CHECK (q.endEnabled.load() && q.endPosition.load() == 40.0 && ! q.fitToHost.load());
    const auto devices = q.getDevices();
    CHECK (devices.size() == 3);
    if (devices.size() == 3)
    {
        const auto clips = devices[0]->track.getClips();
        CHECK (clips.size() == 2);
        if (clips.size() == 2)
        {
            CHECK (clips[0].pattern == 9 && clips[0].repeats == 4);
            CHECK_NEAR (clips[0].values[DrumSequencer::pGate], 0.25, 1.0e-6);
            CHECK (! timeline::isSet (clips[0].values[DrumSequencer::pVelocity]));
            CHECK (clips[1].pattern == timeline::kRest && clips[1].repeats == 2);
        }
        CHECK (devices[0]->track.shownLanes == std::vector<int> ({ DrumSequencer::pGate, DrumSequencer::pMute }));
        const auto mc = devices[1]->track.getClips();
        CHECK (mc.size() == 1 && mc[0].pattern == 2);
        if (mc.size() == 1)
            CHECK_NEAR (mc[0].values[MelodySequencer::pOctave], -1.0, 1.0e-6);
        CHECK (devices[2]->track.size() == 1);
    }
    file.deleteFile();
}
} // namespace

namespace
{
//==============================================================================
// Karvan Drum
karvan::PatternData karvanData (const char* style, int section = 0, int cycles = 1, float complexity = 0.5f, int seed = 1)
{
    karvan::PatternData d;
    d.cycles = cycles;
    KarvanDrum::applyStyle (d, karvan::findStyle (style));
    d.section = section;
    d.cycles = cycles;
    d.complexity = complexity;
    d.seed = seed;
    KarvanDrum::generate (d);
    return d;
}

juce::String karvanPart (const karvan::PatternData& d, int part, int from = 0, int count = -1)
{
    return juce::String (d.strokes[part] + from, (size_t) (count < 0 ? d.totalSteps() - from : count));
}

void testKarvanCatalogue()
{
    using namespace karvan;
    CHECK (kNumInstruments <= 64);
    CHECK (kNumStyles >= 130);
    juce::StringArray ids;
    for (int i = 0; i < kNumInstruments; ++i)
    {
        CHECK (! ids.contains (kInstruments[i].id));
        ids.add (kInstruments[i].id);
        CHECK (kInstruments[i].sounds[0][0] != 0 && kInstruments[i].sounds[1][0] != 0);   // every instrument has a dum and a tek
        for (int a = 0; a < kArticulations; ++a)
        {
            // The basic sounds have a General MIDI note; a recorded roll, flam or extra sound needs a kit.
            CHECK (defaultNote (i, a) >= -1 && defaultNote (i, a) <= 127);
            CHECK ((defaultNote (i, a) >= 0) == (a < kRoll && soundName (i, a).isNotEmpty()));
        }
    }

    ids.clear();
    int perGroup[16][kMaxRegionGroups] {};
    for (int s = 0; s < kNumStyles; ++s)
    {
        const auto& st = kStyles[s];
        const bool unique = ! ids.contains (st.id);
        if (! unique) std::cerr << "duplicate style id " << st.id << "\n";
        CHECK (unique);
        ids.add (st.id);
        CHECK (st.region >= 0 && st.region < kNumRegions);
        CHECK (st.group >= 0 && st.group < kMaxRegionGroups && kRegions[st.region].groups[st.group] != nullptr);
        ++perGroup[st.region][st.group];
        CHECK (st.tempoLo < st.tempoHi);

        // The grouping adds up to the cycle, and every letter is a stroke.
        const int len = (int) std::strlen (st.skeleton);
        int groups[kMaxGroups];
        const int n = parseGrouping (st.grouping, groups);
        int sum = 0;
        for (int g = 0; g < n; ++g) sum += groups[g];
        if (sum != len) std::cerr << st.id << ": grouping " << st.grouping << " = " << sum << ", cycle has " << len << " steps\n";
        CHECK (sum == len && len <= karvan::kMaxSteps && n > 0);
        for (int i = 0; i < len; ++i) CHECK (isStroke ((juce::juce_wchar) st.skeleton[i]));

        bool anyInstrument = false;
        for (int r = 0; r < kParts; ++r)
        {
            if (st.instruments[r][0] != 0)
            {
                const int in = findInstrument (st.instruments[r]);
                if (in < 0 || kInstruments[in].role != r) std::cerr << st.id << ": bad instrument " << st.instruments[r] << "\n";
                CHECK (in >= 0 && kInstruments[in].role == r);
                anyInstrument = true;
            }
            if (st.parts[r] != nullptr)
            {
                CHECK ((int) std::strlen (st.parts[r]) == len);
                for (int i = 0; i < len; ++i) CHECK (isStroke ((juce::juce_wchar) st.parts[r][i]));
            }
        }
        CHECK (anyInstrument);
    }
    // Every group of every region has styles.
    for (int r = 0; r < kNumRegions; ++r)
        for (int g = 0; g < kMaxRegionGroups && kRegions[r].groups[g] != nullptr && kRegions[r].groups[g][0] != 0; ++g)
            CHECK (perGroup[r][g] > 0);
    CHECK (findStyle ("Baba Karam") == findStyle ("fa-babakaram") && findStyle ("nope") == -1);
}

void testKarvanGenerator()
{
    using namespace karvan;
    // Every style, section, length and complexity gives valid, repeatable parts.
    for (int s = 0; s < kNumStyles; ++s)
        for (int section = 0; section < kNumSections; ++section)
            for (int cycles : { 1, 2, 4 })
                for (float cx : { 0.0f, 1.0f })
                {
                    auto a = karvanData (kStyles[s].id, section, cycles, cx, 7);
                    auto b = karvanData (kStyles[s].id, section, cycles, cx, 7);
                    CHECK (a.totalSteps() <= karvan::kMaxSteps && a.totalSteps() == a.length * a.cycles);
                    for (int r = 0; r < kParts; ++r)
                    {
                        CHECK (std::memcmp (a.strokes[r], b.strokes[r], karvan::kMaxSteps) == 0);
                        for (int i = 0; i < karvan::kMaxSteps; ++i) CHECK (isStroke ((juce::juce_wchar) a.strokes[r][i]));
                        if (a.instruments[r] < 0) CHECK (karvanPart (a, r).containsOnly ("."));
                    }
                    if (section == (int) Section::Groove)
                        CHECK (! a.isEmpty());
                }

    // The cycle never moves: in a groove every stroke of the iqa is still there, however busy.
    for (float cx : { 0.0f, 0.5f, 1.0f })
        for (int seed = 1; seed < 6; ++seed)
        {
            const auto d = karvanData ("ar-maqsum", 0, 1, cx, seed);
            const auto drum = karvanPart (d, 0);
            for (int i : { 0, 8 }) CHECK (drum[i] == 'D');
            for (int i : { 2, 6, 12 }) CHECK (drum[i] == 'T' || drum[i] == 'S');
        }
    // Complexity 0: a Groove is the cycle exactly as written, nothing added.
    for (int st = 0; st < kNumStyles; ++st)
        for (int seed : { 1, 9 })
        {
            const auto d = karvanData (kStyles[st].id, 0, 2, 0.0f, seed);
            if (d.instruments[0] < 0 || kStyles[st].parts[0] != nullptr) continue;
            for (int c = 0; c < d.cycles; ++c)
                CHECK (karvanPart (d, 0, c * d.length, d.length) == juce::String (kStyles[st].skeleton));
        }
    // Above it the ornaments grow around the cycle; Persian leaves no beat empty from 50 %.
    {
        const auto plain = karvanData ("fa-shesh-hasht", 0, 1, 0.0f);
        const auto rich  = karvanData ("fa-shesh-hasht", 0, 1, 1.0f);
        CHECK (karvanPart (plain, 0) == "D...T.D...T.");
        const auto r = karvanPart (rich, 0);
        CHECK (r[0] == 'D' && r[4] == 'T' && r[6] == 'D' && r[10] == 'T');      // the cycle stays
        CHECK (r[2] == 'D' && r[8] == 'D');                                       // a tom after each dum
        auto hits = [] (const juce::String& x) { int n = 0; for (auto c : x) n += c != '.' ? 1 : 0; return n; };
        CHECK (hits (r) > hits (karvanPart (plain, 0)) + 3);
    }
    auto ghosts = [] (const juce::String& x) { int n = 0; for (auto c : x) n += (c == 't' || c == 'k' || c == 'p') ? 1 : 0; return n; };
    CHECK (ghosts (karvanPart (karvanData ("ar-maqsum", 0, 1, 1.0f), 0)) > 2);

    // Explicit parts: the Bandari dohol on every dotted beat, claps on 3 and 6.
    auto bandari = karvanData ("fa-bandari");
    CHECK (karvanPart (bandari, 1) == "D.....D.....");
    CHECK (karvanPart (bandari, 4) == "....D.....D.");
    CHECK (juce::String (kInstruments[bandari.instruments[0]].id) == "doholak");

    // A tihai: the Teentaal fill ends in a phrase played three times (dha at both ends of each,
    // the last dha falls on the next sam, so five are written).
    auto tihai = karvanData ("in-teentaal", (int) Section::Fill, 1, 0.5f);
    const auto tail = karvanPart (tihai, 0, 16);
    int dhas = 0;
    for (auto c : tail) dhas += c == 'B' ? 1 : 0;
    CHECK (dhas >= 5);
    {
        auto theka = karvanPart (tihai, 0, 0, 8);
        for (int i = 0; i < theka.length(); ++i)
            if (juce::CharacterFunctions::isLowerCase (theka[i])) theka = theka.replaceSection (i, 1, ".");
        CHECK (theka == "B.H.H.B.");                              // the theka before it stays (te-ka may sit between the bols)
    }

    // Persian fills roll (riz); Balkan fills hammer the tapan and roll on the last beat.
    auto persian = karvanData ("fa-shesh-hasht", (int) Section::Fill, 1, 0.3f);
    CHECK (karvanPart (persian, 0).contains ("R"));
    auto balkan = karvanData ("ba-ruchenitsa", (int) Section::Fill, 2, 0.3f);
    CHECK (karvanPart (balkan, 1).contains ("R"));

    // Ending: everyone together on the first step of the last cycle, then silence.
    auto ending = karvanData ("fa-bandari", (int) Section::Ending, 2);
    for (int r = 0; r < kParts; ++r)
        if (ending.instruments[r] >= 0)
            CHECK (karvanPart (ending, r, 12) == "D...........");
    // Intro: the drums wait for the last cycle.
    auto intro = karvanData ("fa-bandari", (int) Section::Intro, 2);
    CHECK (karvanPart (intro, 0, 0, 12).containsOnly (".") && karvanPart (intro, 1, 0, 12).containsOnly ("."));
    CHECK (! karvanPart (intro, 3, 0, 12).containsOnly ("."));
    // Break: the others stop after the first step.
    auto br = karvanData ("ar-saidi", (int) Section::Break, 1);
    CHECK (karvanPart (br, 1, 0, 12) == "D...........");    // then the pickup into the next part

    // Interlocking claps in the Gulf: two groups.
    auto gulf = karvanData ("kh-khaliji");
    CHECK (karvanPart (gulf, 4).contains ("D") && karvanPart (gulf, 4).contains ("T"));

    // Long cycles allow fewer repeats.
    auto ektaal = karvanData ("in-ektaal", 0, 4);
    CHECK (ektaal.cycles == 1 && ektaal.totalSteps() == 48);
}

void testKarvanPlays()
{
    using namespace karvan;
    Rig r;
    auto& k = *static_cast<KarvanDrum*> (r.proc.addDevice (KarvanDrum::typeID));
    k.humanize = 0.0f;
    k.accent = 0.0f;
    auto d = karvanData ("ar-maqsum");
    for (auto& part : d.strokes) for (auto& c : part) c = '.';
    std::memcpy (d.strokes[0], "D...T...R---t...", 16);     // darbuka: dum, tek, a roll of one beat, a ghost
    std::memcpy (d.strokes[3], "T...............", 16);     // sagat
    d.swing = 0.0f;
    k.restore (0, d);
    CHECK_NEAR (k.patternBeats (0), 4.0, 1.0e-9);
    k.splitChannels = true;
    k.ornaments = 0.0f;                                     // ghost notes off

    r.head.playing = true;
    auto ev = r.run (3.9);                                  // 120 BPM: a beat = 24000 samples, a bar = 96000
    const auto dum = noteOns (ev, 64, 10), tek = noteOns (ev, 63, 10), ka = noteOns (ev, 62, 10);
    CHECK (dum.size() == 2);
    if (dum.size() == 2) { CHECK_NEAR (dum[0], 0, 1); CHECK_NEAR (dum[1], 96000, 1); }
    // The roll: 8 strokes per beat, tek and ka in turn; plus the tek on beat 2.
    CHECK (tek.size() == 2 * (1 + 4) && ka.size() == 2 * 4);
    if (tek.size() >= 2) CHECK_NEAR (tek[1] - tek[0], 24000, 1);
    // Metal on its own channel (split): the device channel + 3.
    CHECK (noteOns (ev, 81, 13).size() == 2 && noteOns (ev, -1, 11).empty());

    // Ghost notes come back with Ornaments; a part switched off is silent.
    k.ornaments = 1.0f;
    k.patterns[0].on[3] = false;
    auto ev2 = r.run (2.0);
    CHECK (noteOns (ev2, 63, 10).size() == 1 + 4 + 1);    // one bar: tek, the roll's teks and the ghost
    CHECK (noteOns (ev2, 81).empty());

    // Every note ends.
    r.head.playing = false;
    auto rest = r.run (0.2);
    ev2.insert (ev2.end(), rest.begin(), rest.end());
    int balance = 0;
    for (auto& e : ev2) balance += e.msg.isNoteOn() ? 1 : e.msg.isNoteOff() ? -1 : 0;
    CHECK (balance == 0);

    // A missing sound falls back: the tabla has no shake (silent), the dohol's pop becomes tek.
    CHECK (KarvanDrum::articulationFor (findInstrument ("tabla"), 'J') == -1);
    CHECK (KarvanDrum::articulationFor (findInstrument ("dohol"), 'P') == 1);
    CHECK (KarvanDrum::articulationFor (findInstrument ("riq"), 'J') == 5);
}

void testKarvanOddMeterSwitch()
{
    // Ruchenitsa 7/16: a pattern lasts 1.75 beats; a new pattern starts when the loop ends.
    Rig r;
    auto& k = *static_cast<KarvanDrum*> (r.proc.addDevice (KarvanDrum::typeID));
    k.humanize = 0.0f;
    auto a = karvanData ("ba-ruchenitsa");
    for (auto& part : a.strokes) for (auto& c : part) c = '.';
    a.strokes[0][0] = 'D';
    k.restore (0, a);
    auto b = a;
    b.strokes[0][0] = 'T';
    k.restore (1, b);
    CHECK_NEAR (k.patternBeats (0), 1.75, 1.0e-9);

    r.head.playing = true;
    r.run (0.5);                                             // 1 beat in: inside the first loop
    k.requestPattern (1);
    auto ev = r.run (1.0);
    const auto teks = noteOns (ev, 63);
    CHECK (! teks.empty());
    if (! teks.empty())
        CHECK_NEAR (teks[0], 1.75 * 24000, 2);               // at the end of the first 7/16 loop
}

void testKarvanEditsAndState()
{
    using namespace karvan;
    KarvanDrum k;
    for (int p = 0; p < karvan::kPatterns; ++p)
        CHECK (k.isPatternUsed (p));                         // every pattern starts with a style
    CHECK (kStyles[k.snapshot (0).style].region == 0);       // bank A is Persian

    juce::Random rng (5);
    k.clearPattern (3);
    CHECK (! k.isPatternUsed (3));
    k.vary (3, rng);
    CHECK (! k.isPatternUsed (3));                           // an empty pattern stays empty
    k.generateNew (3, rng);
    CHECK (k.isPatternUsed (3));
    k.setEnsemble (3, "percussion");
    CHECK (! k.patterns[3].on[0].load() && k.patterns[3].on[2].load());
    k.setEnsemble (3, "drum");
    CHECK (k.patterns[3].on[0].load() && ! k.patterns[3].on[1].load());

    auto d = karvanData ("fa-babakaram", 1, 2, 0.7f, 42);
    d.on[4] = false;
    d.instruments[2] = findInstrument ("daf");
    d.strokes[0][1] = 'F';
    k.restore (5, d);
    k.shiftPattern (5, 1);
    CHECK (k.snapshot (5).strokes[0][2] == 'F');
    k.shiftPattern (5, -1);

    k.name = "Zarb";
    k.velocity = 99; k.accent = 0.2f; k.ornaments = 0.6f; k.humanize = 0.3f; k.roll = 12;
    k.splitChannels = true;
    k.levels[3] = 0.4f;
    k.setSoundNotes (findInstrument ("tombak"), 0, { 40, 41 });
    juce::XmlElement x ("Device");
    k.saveState (x);
    auto copy = findDeviceType (KarvanDrum::typeID)->create();
    copy->loadState (x);
    auto& e = *static_cast<KarvanDrum*> (copy.get());
    CHECK (e.name == "Zarb" && e.velocity.load() == 99 && e.roll.load() == 12 && e.splitChannels.load());
    CHECK (std::abs (e.accent.load() - 0.2f) < 0.001f && std::abs (e.ornaments.load() - 0.6f) < 0.001f);
    CHECK (std::abs (e.levels[3].load() - 0.4f) < 0.001f && std::abs (e.levels[0].load() - 1.0f) < 0.001f);
    CHECK (e.soundNotes (findInstrument ("tombak"), 0) == std::vector<int> ({ 40, 41 }));
    CHECK (e.soundNotes (findInstrument ("darbuka"), 0) == std::vector<int> ({ 64 }));
    for (int p = 0; p < karvan::kPatterns; ++p)
    {
        const auto a = k.snapshot (p), b = e.snapshot (p);
        CHECK (a.style == b.style && a.section == b.section && a.cycles == b.cycles && a.seed == b.seed);
        CHECK (a.length == b.length && a.numGroups == b.numGroups && a.resolution == b.resolution);
        for (int r = 0; r < kParts; ++r)
        {
            CHECK (a.instruments[r] == b.instruments[r] && a.on[r] == b.on[r]);
            CHECK (std::memcmp (a.strokes[r], b.strokes[r], (size_t) a.totalSteps()) == 0);
        }
    }

    // MIDI export: one bar of the maqsum.
    const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("karvan_test.mid");
    k.applyStyle (6, findStyle ("ar-maqsum"));
    k.writeMidiFile (6, 120.0, f);
    juce::MidiFile mf;
    juce::FileInputStream in (f);
    CHECK (in.openedOk() && mf.readFrom (in));
    if (mf.getNumTracks() > 0)
    {
        int ons = 0;
        for (auto* ev : *mf.getTrack (0)) ons += ev->message.isNoteOn() ? 1 : 0;
        CHECK (ons >= 5);
    }
    f.deleteFile();
}

//==============================================================================
// Karvan Melody
karvan::mel::PatternData melodyData (const char* style, int section = 0, int cycles = 2, float complexity = 0.5f, int seed = 1,
                                     const char* mode = nullptr)
{
    karvan::mel::PatternData d;
    d.cycles = cycles;
    KarvanMelody::applyStyle (d, karvan::findStyle (style), true);
    if (mode != nullptr) d.mode = karvan::mel::findMode (mode);
    d.section = section;
    d.cycles = cycles;
    d.complexity = complexity;
    d.seed = seed;
    KarvanMelody::generate (d);
    return d;
}

void testKarvanMelodyCatalogue()
{
    using namespace karvan::mel;
    juce::StringArray ids;
    for (int m = 0; m < kNumModes; ++m)
    {
        const auto& md = kModes[m];
        CHECK (! ids.contains (md.id));
        ids.add (md.id);
        CHECK (md.count >= 5 && md.count <= kMaxDegrees && md.cents[0] == 0.0f);
        for (int i = 1; i < md.count; ++i) CHECK (md.cents[i] > md.cents[i - 1] && md.cents[i] < 1200.0f);
        CHECK (md.shahed >= 0 && md.shahed <= md.count && md.ist >= 0 && md.ist < md.count);
        CHECK (md.region >= 0 && md.region < karvan::kNumRegions);
    }
    CHECK (kNumModes >= 80);
    CHECK (std::abs (kModes[findMode ("shur")].cents[1] - 150.0f) < 0.1f);        // the koron second
    ids.clear();
    for (int i = 0; i < kNumInstruments; ++i)
    {
        CHECK (! ids.contains (kInstruments[i].id));
        ids.add (kInstruments[i].id);
        CHECK (kInstruments[i].roles != 0 && kInstruments[i].lo < kInstruments[i].hi);
    }
    // Every style starts with a mode and a lead that may play the lead.
    for (int s = 0; s < karvan::kNumStyles; ++s)
    {
        const auto def = defaultsFor (s);
        CHECK (def.mode >= 0 && def.mode < kNumModes);
        CHECK (def.instruments[0] >= 0 && (kInstruments[def.instruments[0]].roles & 1u) != 0);
        for (int r = 0; r < kParts; ++r)
            if (def.instruments[r] >= 0) CHECK ((kInstruments[def.instruments[r]].roles >> r & 1u) != 0);
    }
}

void testKarvanMelodyGenerator()
{
    using namespace karvan::mel;
    for (int s = 0; s < karvan::kNumStyles; ++s)
        for (int section = 0; section < karvan::kNumSections; ++section)
            for (int cycles : { 1, 2, 4 })
                for (float cx : { 0.0f, 1.0f })
                {
                    auto a = melodyData (karvan::kStyles[s].id, section, cycles, cx, 3);
                    auto b = melodyData (karvan::kStyles[s].id, section, cycles, cx, 3);
                    for (int r = 0; r < kParts; ++r)
                        for (int i = 0; i < karvan::kMaxSteps; ++i)
                        {
                            CHECK (isEvent (a.events[r][i]) && isOrnament (a.ornaments[r][i]));
                            CHECK (a.degrees[r][i] >= -21 && a.degrees[r][i] <= 35);
                            CHECK (a.events[r][i] == b.events[r][i] && a.degrees[r][i] == b.degrees[r][i]);
                        }
                    if (section == (int) karvan::Section::Groove && ! (songModel (karvan::kStyles[s].id) != nullptr && phraseModel (kModes[a.mode].id) != nullptr))
                    {
                        // The melody answers home: its last note is the mode's stop note (the learned
                        // final where the mode has a model), held to the end. Song styles end a loop on
                        // a measured block end instead.
                        int last = -1;
                        for (int i = 0; i < a.totalSteps(); ++i) if (isOnset (a.events[0][i])) last = i;
                        CHECK (last >= 0);
                        const auto& md = kModes[a.mode];
                        const auto* learned = phraseModel (md.id);
                        if (last >= 0 && learned == nullptr) CHECK (a.degrees[0][last] == md.ist);
                        if (last >= 0 && learned != nullptr)
                        {
                            const int dg = a.degrees[0][last], idx = ((dg % md.count) + md.count) % md.count;
                            CHECK (juce::roundToInt (md.cents[idx]) == learned->home % 1200);
                        }
                        for (int i = last + 1; i < a.totalSteps(); ++i) CHECK (a.events[0][i] == '-');
                    }
                }

    // A Persian style gets a Persian mode and the tar; an Indian tala a raga and a drone.
    auto persian = melodyData ("fa-chaharmezrab");
    CHECK (kModes[persian.mode].region == 0 && juce::String (kInstruments[persian.instruments[0]].id) == "tar");
    auto indian = melodyData ("in-teentaal");
    CHECK (kModes[indian.mode].region == 9 && kInstruments[indian.instruments[3]].drone);
    // The drone holds Pa and Sa: long notes, nothing in between.
    int onsets = 0;
    for (int i = 0; i < indian.totalSteps(); ++i) onsets += isOnset (indian.events[3][i]) ? 1 : 0;
    CHECK (onsets == 4 * indian.cycles);

    // Ending: one last note on the stop note for everyone, then silence.
    auto ending = melodyData ("ar-maqsum", (int) karvan::Section::Ending, 2);
    for (int r = 0; r < kParts; ++r)
        if (ending.instruments[r] >= 0)
        {
            CHECK (isOnset (ending.events[r][16]));
            for (int i = 20; i < 32; ++i) CHECK (! isOnset (ending.events[r][i]));
        }
    // Intro: the lead waits for the last cycle.
    auto intro = melodyData ("fa-shesh-hasht", (int) karvan::Section::Intro, 2);
    for (int i = 0; i < 12; ++i) CHECK (! isOnset (intro.events[0][i]));
    CHECK (! intro.isEmpty());
}

void testKarvanLearnedPhrases()
{
    using namespace karvan::mel;
    // The modes MelodyLab measured have a learned model (Persian radif, Turkish makam, Andalusian tab',
    // Hindustani raga), in Karvan's frame: its notes are the mode's degrees. The others have none.
    const juce::StringArray measured { "hicaz", "hicazkar", "huseyni", "karcigar", "kurdi", "muhayyer", "nihavend", "tr-rast",
                                       "tr-saba", "ussak", "ma-hijaz", "rasd", "raml-maya", "yaman", "bhairav", "khamaj", "todi",
                                       "marwa", "bhupali", "malkauns", "desh", "mohanam" };
    for (int m = 0; m < kNumModes; ++m)
    {
        const auto* model = phraseModel (kModes[m].id);
        CHECK ((model != nullptr) == (kModes[m].region == 0 || measured.contains (kModes[m].id)));
        if (model == nullptr) continue;
        for (int c : model->degrees)
        {
            bool found = false;
            for (int i = 0; i < kModes[m].count; ++i) found = found || juce::roundToInt (kModes[m].cents[i]) == c;
            CHECK (found);
        }
    }
    CHECK (phraseModel ("bayati") == nullptr && phraseModel ("kalyani") == nullptr);
    // Saba's fourth is where the makam data plays it (430), and the model keeps it.
    CHECK (juce::roundToInt (kModes[findMode ("tr-saba")].cents[3]) == 430 && phraseModel ("tr-saba")->hasDegree (430));

    // A silence after each phrase but the last (measured): rests inside the lead, none after the last note.
    int silent = 0;
    for (int seed = 1; seed <= 20; ++seed)
    {
        auto d = melodyData ("fa-chaharmezrab", 0, 4, 0.5f, seed, "shur");
        CHECK (phraseModel ("shur") != nullptr && ! phraseModel ("shur")->phraseRests.empty());
        int first = -1, last = -1;
        for (int i = 0; i < d.totalSteps(); ++i) if (isOnset (d.events[0][i])) { if (first < 0) first = i; last = i; }
        for (int i = first; i < last; ++i) silent += d.events[0][i] == '.' ? 1 : 0;
        for (int i = last + 1; i < d.totalSteps(); ++i) CHECK (d.events[0][i] == '-');
    }
    CHECK (silent > 0);

    // Shur moves like the radif: mostly steps, few leaps (data: steps 72-83%, leaps 8-14%).
    int steps = 0, leaps = 0, moves = 0;
    for (const char* style : { "fa-chaharmezrab", "fa-pishdaramad", "fa-zarbi-24" })
        for (int seed = 1; seed <= 30; ++seed)
        {
            auto d = melodyData (style, 0, 4, 0.5f, seed, "shur");
            CHECK (juce::String (kModes[d.mode].id) == "shur");
            double before = -1000;
            for (int i = 0; i < d.totalSteps(); ++i)
                if (isOnset (d.events[0][i]))
                {
                    const auto& md = kModes[d.mode];
                    const int dg = d.degrees[0][i], oct = dg >= 0 ? dg / md.count : -((-dg + md.count - 1) / md.count);
                    const double cents = oct * 1200.0 + (double) md.cents[dg - oct * md.count];
                    if (before > -1000)
                    {
                        const double move = std::abs (cents - before);
                        ++moves;
                        if (move > 0 && move <= 250) ++steps;
                        if (move > 250) ++leaps;
                    }
                    before = cents;
                }
        }
    CHECK (moves > 500);
    CHECK (steps * 100 > moves * 60 && leaps * 100 < moves * 20);

    // 6/8 phrases lie on the songs' bar rhythms: onsets only on eighths.
    auto six = melodyData ("fa-chaharmezrab", 0, 4, 0.5f, 7);
    for (int i = 0; i < six.totalSteps(); ++i)
        if (isOnset (six.events[0][i])) CHECK (i % 2 == 0);

    // Each style brings the mode learned for it (Baba Karam: Homayun, Gilaki: Dashti), even in one group.
    CHECK (juce::String (kModes[melodyData ("fa-babakaram").mode].id) == "homayun");
    CHECK (juce::String (kModes[melodyData ("no-gilaki").mode].id) == "dashti");
    CHECK (! KarvanMelody::sameTradition (karvan::findStyle ("fa-babakaram"), karvan::findStyle ("fa-pop-68")));
    // Reng has its own bars (learned from the radif, on sixteenths): some onsets fall between the eighths.
    CHECK (styleModel ("fa-reng") != nullptr && ! styleModel ("fa-reng")->rhythm.empty());
    int between = 0;
    for (int seed = 1; seed <= 10; ++seed)
    {
        auto reng = melodyData ("fa-reng", 0, 4, 0.5f, seed);
        for (int i = 0; i < reng.totalSteps(); ++i) between += isOnset (reng.events[0][i]) && i % 2 == 1 ? 1 : 0;
    }
    CHECK (between > 0);
}

void testKarvanMovingDegree()
{
    using namespace karvan::mel;
    // Hijaz's sixth is 850 going up and 800 coming down; the next note decides.
    karvan::mel::PatternData d;
    d.mode = findMode ("hijaz");
    d.instruments[0] = findInstrument ("oud");
    d.length = 8;
    d.cycles = 1;
    Setup s;
    s.key = 7;
    s.humanize = 0.0f;
    auto sixth = [&] (int next)
    {
        d.events[0][0] = 'N'; d.degrees[0][0] = 5;
        d.events[0][4] = 'N'; d.degrees[0][4] = next;
        const auto notes = KarvanMelody::stepNotes (d, s, 0, 0, 0.001);
        for (int i = 0; i < notes.count; ++i)
            if (notes.hits[(size_t) i].pitch >= 0) return notes.hits[(size_t) i].pitch;
        return -1;
    };
    const int up = sixth (6), down = sixth (4);
    CHECK (up == down + 1);   // 850 rounds up to the next key with a -50 bend; 800 sits on its key
    CHECK (kModes[findMode ("hijaz")].moving == 5 && kModes[findMode ("shur")].moving < 0);
}

void testKarvanSongLead()
{
    using namespace karvan::mel;
    // Dance and song styles are the song kind: rhythm and form from their group, moves from their scale.
    const auto* style = styleModel ("fa-babakaram");
    const auto* song = songModel ("fa-babakaram");
    CHECK (style != nullptr && style->song && style->group == "Baba Karam" && style->pitch == "Baba Karam");
    CHECK (song != nullptr && song->grid == 6 && ! song->barCells.empty() && ! song->steps.empty() && song->chromaticLower > 0.1f);
    CHECK (styleModel ("fa-pop-68") != nullptr && styleModel ("fa-pop-68")->pitch == "6/8 dance / phrygian");
    CHECK (songModel ("fa-reng") == nullptr && songModel ("fa-chaharmezrab") == nullptr && songModel ("ar-maqsum") == nullptr);

    // Baba Karam: dense motif bars (a bar = 4 dotted quarters = 24 sixteenths), each bar's motif often
    // coming back in the next, and the chromatic lower neighbour now and then.
    int notes = 0, bars = 0, repeats = 0, chromatic = 0;
    for (int seed = 1; seed <= 40; ++seed)
    {
        auto d = melodyData ("fa-babakaram", 0, 2, 0.5f, seed);
        CHECK (juce::String (kModes[d.mode].id) == "homayun" && d.totalSteps() == 48);
        std::vector<std::vector<int>> motifs (2);
        for (int i = 0; i < d.totalSteps(); ++i)
            if (isOnset (d.events[0][i]))
            {
                ++notes;
                motifs[(size_t) (i / 24)].push_back (d.degrees[0][i]);
                if (d.ornaments[0][i] == 'l') ++chromatic;
            }
        bars += 2;
        // The second bar starts like the first (exact, same start, small change), or moves on.
        const auto& a = motifs[0];
        const auto& b = motifs[1];
        int same = 0;
        for (size_t k = 0; k < juce::jmin (a.size(), b.size()); ++k) same += a[k] == b[k] ? 1 : 0;
        repeats += same * 2 >= (int) juce::jmin (a.size(), b.size()) && ! a.empty() ? 1 : 0;
    }
    CHECK (notes >= bars * 5);
    CHECK (repeats >= 4);
    CHECK (chromatic > 0);

    // A chromatic note plays a semitone under the degree above: in Homayun on G, F# under G.
    {
        Rig r;
        auto& k = *static_cast<KarvanMelody*> (r.proc.addDevice (KarvanMelody::typeID));
        k.humanize = 0.0f;
        k.key = 7;
        auto d = melodyData ("fa-babakaram");
        for (int p = 0; p < kParts; ++p) for (int i = 0; i < karvan::kMaxSteps; ++i) { d.events[p][i] = '.'; d.ornaments[p][i] = '.'; }
        d.instruments[0] = findInstrument ("tar");
        d.cycles = 1;
        d.events[0][0] = 'N'; d.degrees[0][0] = -1; d.ornaments[0][0] = 'l';
        k.restore (0, d);
        r.head.playing = true;
        auto ev = r.run (1.0);
        CHECK (noteOns (ev, 66, 1).size() == 1);
    }

    // Every song style writes a lead in every cycle count, inside the songs' range.
    for (int s = 0; s < karvan::kNumStyles; ++s)
    {
        const auto* sm = songModel (karvan::kStyles[s].id);
        if (sm == nullptr) continue;
        for (int cycles : { 1, 2, 4 })
        {
            auto p = melodyData (karvan::kStyles[s].id, 0, cycles, 0.5f, 5);
            const auto& md = kModes[p.mode];
            int onsets = 0;
            for (int i = 0; i < p.totalSteps(); ++i)
                if (isOnset (p.events[0][i]))
                {
                    ++onsets;
                    const int dg = p.degrees[0][i], oct = dg >= 0 ? dg / md.count : -((-dg + md.count - 1) / md.count);
                    const int cents = oct * 1200 + juce::roundToInt (md.cents[dg - oct * md.count]);
                    CHECK (cents >= sm->rangeLo - 1200 && cents <= sm->rangeHi + 1200);
                }
            CHECK (onsets > 0);
        }
    }

    // Motrebi is gone; its projects open in Zarbi 2/4.
    CHECK (karvan::findStyle ("fa-motrebi") == karvan::findStyle ("fa-zarbi-24"));
}

void testKarvanMelodyPlays()
{
    using namespace karvan::mel;
    Rig r;
    auto& k = *static_cast<KarvanMelody*> (r.proc.addDevice (KarvanMelody::typeID));
    k.humanize = 0.0f;
    k.key = 7;                                   // G
    auto d = melodyData ("fa-chaharmezrab");
    for (int p = 0; p < kParts; ++p) for (int i = 0; i < karvan::kMaxSteps; ++i) { d.events[p][i] = '.'; d.ornaments[p][i] = '.'; }
    d.mode = findMode ("shur");
    d.instruments[0] = findInstrument ("tar");
    d.cycles = 1;
    d.events[0][0] = 'N'; d.degrees[0][0] = 0;  // G3
    d.events[0][6] = 'N'; d.degrees[0][6] = 1;  // A koron: A3 - 50 cents
    k.restore (0, d);
    CHECK (KarvanMelody::pitchName (KarvanMelody::pitchOf (k.snapshot (0), k.setup(), 0, 1)) == "A3-50");

    r.head.playing = true;
    auto ev = r.run (1.4);                        // 6/8 at 120: a cycle is 3 beats
    CHECK (noteOns (ev, 67, 1).size() == 1 && noteOns (ev, 69, 1).size() == 1);
    // The koron comes as a pitch bend just before its note (range 2: -50 cents = 8192 - 2048).
    int bendBeforeA = -1;
    for (auto& e : ev)
    {
        if (e.msg.isPitchWheel() && e.msg.getChannel() == 1) bendBeforeA = e.msg.getPitchWheelValue();
        if (e.msg.isNoteOn() && e.msg.getNoteNumber() == 69) break;
    }
    CHECK (bendBeforeA == 6144);

    // Stopping puts the bend back.
    r.head.playing = false;
    auto stop = r.run (0.1);
    bool reset = false;
    for (auto& e : stop) reset = reset || (e.msg.isPitchWheel() && e.msg.getPitchWheelValue() == 8192);
    CHECK (reset);

    // Without microtones: the nearest semitone, no bends.
    k.microtones = false;
    r.head.playing = true;
    auto plain = r.run (1.4);
    for (auto& e : plain) CHECK (! e.msg.isPitchWheel());
    CHECK (noteOns (plain, 69, 1).size() == 1);
    r.head.playing = false;
    r.run (0.1);

    // Ornaments: a tremolo repeats the note; Ornaments 0 plays it plain.
    k.microtones = true;
    auto t = k.snapshot (0);
    t.ornaments[0][0] = 'r';
    t.events[0][1] = t.events[0][2] = t.events[0][3] = '-';
    k.restore (0, t);
    k.speed = 12;
    r.head.playing = true;
    CHECK (noteOns (r.run (1.4), 67, 1).size() > 3);
    r.head.playing = false;
    r.run (0.1);
    k.ornaments = 0.0f;
    r.head.playing = true;
    CHECK (noteOns (r.run (1.4), 67, 1).size() == 1);
}

void testKarvanMelodyState()
{
    using namespace karvan::mel;
    KarvanMelody k;
    for (int p = 0; p < karvan::kPatterns; ++p) CHECK (k.isPatternUsed (p));
    juce::Random rng (9);
    k.generateNew (2, rng);
    k.vary (2, rng);
    k.transpose (2, 1);
    k.key = 2; k.octave = -1; k.gate = 0.7f; k.speed = 16; k.microtones = false; k.bendRange = 12;
    k.levels[2] = 0.3f; k.octaves[3] = -1;
    juce::XmlElement x ("Device");
    k.saveState (x);
    auto copy = findDeviceType (KarvanMelody::typeID)->create();
    copy->loadState (x);
    auto& e = *static_cast<KarvanMelody*> (copy.get());
    CHECK (e.key.load() == 2 && e.octave.load() == -1 && e.speed.load() == 16 && ! e.microtones.load() && e.bendRange.load() == 12);
    CHECK (std::abs (e.levels[2].load() - 0.3f) < 0.001f && e.octaves[3].load() == -1);
    for (int p = 0; p < karvan::kPatterns; ++p)
    {
        const auto a = k.snapshot (p), b = e.snapshot (p);
        CHECK (a.style == b.style && a.mode == b.mode && a.section == b.section && a.cycles == b.cycles);
        for (int r = 0; r < kParts; ++r)
        {
            CHECK (a.instruments[r] == b.instruments[r] && a.on[r] == b.on[r]);
            for (int i = 0; i < a.totalSteps(); ++i)
                CHECK (a.events[r][i] == b.events[r][i] && a.ornaments[r][i] == b.ornaments[r][i]
                       && (! isOnset (a.events[r][i]) || a.degrees[r][i] == b.degrees[r][i]));
        }
    }
    // Export: notes and pitch bends.
    const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("karvan_melody_test.mid");
    k.microtones = true;
    k.writeMidiFile (0, 100.0, f);
    juce::MidiFile mf;
    juce::FileInputStream in (f);
    CHECK (in.openedOk() && mf.readFrom (in));
    int ons = 0, bends = 0;
    if (mf.getNumTracks() > 0)
        for (auto* ev : *mf.getTrack (0)) { ons += ev->message.isNoteOn() ? 1 : 0; bends += ev->message.isPitchWheel() ? 1 : 0; }
    CHECK (ons > 4 && bends > 0);
    f.deleteFile();
}

void testKarvanKits()
{
    using namespace karvan;
    const int tombak = findInstrument ("tombak");
    // The names of your MPC tombak (ConvertWithMoss from an SF2), in program order, with the keys that play them.
    const std::vector<KitSample> samples {
        { "tombak_rip1", 60 }, { "tombak_rip2", 61 }, { "tombak_tom1", 62 }, { "tombak_tom2", 63 }, { "tombak_peleng1", 64 },
        { "tombak_pleng2", 65 }, { "tombak_rat1", 67 }, { "tombak_rat2", 68 }, { "tombak_riz1", 69 }, { "tombak_riz2", 70 },
        { "tombak_tik1", 72 }, { "tombak_tik2", 73 }, { "tombak_tik3", 74 }, { "tombak_tik4", 75 }, { "tombak_taragh1", 76 },
        { "tombak_taragh2", 77 }, { "tombak_khert1", 79 }, { "tombak_khert2", 80 }, { "tombak_khert3", 81 }, { "IRN_ZARB 7", 90 } };
    const auto m = matchSamples (tombak, samples);
    CHECK (m.matched == 19 && m.unmatched.size() == 1);
    CHECK (m.notes[0] == std::vector<int> ({ 62, 63 }));                      // tom
    CHECK (m.notes[1] == std::vector<int> ({ 72, 73, 74, 75 }));              // tik = bak
    CHECK (m.notes[4] == std::vector<int> ({ 64, 65 }));                      // peleng
    CHECK (m.notes[kRoll] == std::vector<int> ({ 69, 70 }));                  // riz
    CHECK (m.notes[kFlam] == std::vector<int> ({ 60, 61 }));                  // rip
    CHECK (m.notes[kExtra] == std::vector<int> ({ 76, 77 }) && m.notes[kExtra + 1] == std::vector<int> ({ 67, 68 })
           && m.notes[kExtra + 2] == std::vector<int> ({ 79, 80, 81 }));      // taragh, rat, khert
    CHECK (m.notes[2] == m.notes[1]);                                          // no left-hand bak: the bak

    // The MPC 3 track format (the JSON after its header lines).
    juce::String error;
    const auto track = parseMpcProgram (R"(ACVS
3.7.0.38
SerialisableTrackData
json
{ "data": { "program": { "type": 1, "drum": { "instruments": [
  { "lowNote": 62, "highNote": 62, "layersv": [ { "sampleName": "tombak_tom1" } ] },
  { "lowNote": 0, "highNote": 127, "layersv": [ { "sampleName": "" } ] } ] } } } })", error);
    CHECK (track.size() == 1 && track[0].note == 62 && track[0].name == "tombak_tom1");

    // An MPC 3 drum kit (.xtd): pad i plays padNoteMap.noteForPad[i]; one kit holds several instruments.
    const auto kit = parseMpcProgram (R"(ACVS
3.8.0.25
SerialisableTrackData
json
{ "data": { "program": { "type": 0, "padNoteMap": { "noteForPad": { "value0": 36, "value1": 37, "value2": 38 } },
  "drum": { "instruments": [
  { "lowNote": 0, "highNote": 127, "layersv": [ { "sampleName": "Tombak Bak 1" } ] },
  { "lowNote": 0, "highNote": 127, "layersv": [ { "sampleName": "Tombak Bak Left 1" } ] },
  { "lowNote": 0, "highNote": 127, "layersv": [ { "sampleName": "Daf Tom 1" } ] } ] } } } })", error);
    CHECK (kit.size() == 3 && kit[0].note == 36 && kit[2].note == 38);
    const auto mixed = matchSamples (tombak, kit);
    CHECK (mixed.notes[1] == std::vector<int> ({ 36 }) && mixed.notes[2] == std::vector<int> ({ 37 }));   // bak, bak (left)
    CHECK (mixed.notes[0].empty() && mixed.unmatched.size() == 1);                                       // the daf's tom is not the tombak's

    // Playing: alternates are both used; a recorded riz is one long note instead of single strokes.
    KarvanDrum k;
    k.setSoundNotes (tombak, 0, { 62, 63 });
    k.setSoundNotes (tombak, kRoll, { 69 });
    auto d = karvanData ("fa-shesh-hasht");
    for (auto& part : d.strokes) for (auto& c : part) c = '.';
    d.instruments[0] = tombak;
    for (int i = 0; i < 12; i += 2) d.strokes[0][i] = 'D';
    k.restore (0, d);
    auto s = k.setup();
    s.humanize = 0.0f;
    const auto p = k.snapshot (0);
    std::set<int> toms;
    for (int c = 0; c < 8; ++c)
        for (int i = 0; i < 12; i += 2)
        {
            const auto st = KarvanDrum::strokeNotes (p, s, 0, c * 12 + i, 0.002);
            if (st.count > 0) toms.insert (st.hits[0].pitch);
        }
    CHECK (toms == std::set<int> ({ 62, 63 }));
    auto r = p;
    std::memcpy (r.strokes[0], "R---........", 12);
    const auto roll = KarvanDrum::strokeNotes (r, s, 0, 0, 0.002);
    CHECK (roll.count == 1 && roll.hits[0].pitch == 69 && roll.hits[0].length > 0.9);
    s.notes[(size_t) tombak][(size_t) kRoll].fill (-1);
    CHECK (KarvanDrum::strokeNotes (r, s, 0, 0, 0.002).count > 4);            // no recorded riz: single strokes

    // A sound without a note plays the closest one the kit has: peleng and eshare -> bak, bak -> tom.
    {
        auto e = s;
        for (auto& sound : e.notes[(size_t) tombak]) sound.fill (-1);
        e.notes[(size_t) tombak][0][0] = 36;
        e.notes[(size_t) tombak][1][0] = 40;
        auto q = p;
        std::memcpy (q.strokes[0], "PSKT........", 12);
        for (int i = 0; i < 4; ++i)
        {
            const auto h = KarvanDrum::strokeNotes (q, e, 0, i, 0.002);
            CHECK (h.count == 1 && h.hits[0].pitch == 40);
        }
        e.notes[(size_t) tombak][1][0] = -1;
        CHECK (KarvanDrum::strokeNotes (q, e, 0, 0, 0.002).hits[0].pitch == 36);
    }

    // Kit files keep every sound, alternates included.
    const auto json = kitToJson (k.kit(), "Mine");
    {
        // A kit is complete: what it doesn't name plays nothing (never a General MIDI note on a wrong pad).
        KitNotes persian = generalMidiKit();
        juce::String e;
        CHECK (kitFromJson (juce::JSON::parse (R"({ "format": "karvankit", "version": 1, "others": "silent",
                                                    "instruments": { "tombak": { "dum": [ "C1" ] } } })"), persian, e));
        CHECK (persian[(size_t) tombak][0][0] == 36 && persian[(size_t) findInstrument ("dayereh")][0][0] == -1);
        KitNotes old = generalMidiKit();   // an older file without "others": the rest keeps its notes
        CHECK (kitFromJson (juce::JSON::parse (R"({ "format": "karvankit", "instruments": { "tombak": { "dum": [ "C1" ] } } })"), old, e));
        CHECK (old[(size_t) findInstrument ("dayereh")][0][0] == defaultNote (findInstrument ("dayereh"), 0));
    }
    auto loaded = generalMidiKit();
    CHECK (kitFromJson (juce::JSON::parse (juce::JSON::toString (json)), loaded, error));
    CHECK (loaded == k.kit());
}
} // namespace

int main()
{
    // Keep the user's real recent-project list untouched.
    const auto settingsDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("SuperPatternTestSettings");
    settingsDir.deleteRecursively();
    #if JUCE_WINDOWS
     _putenv_s ("SUPERPATTERN_SETTINGS_DIR", settingsDir.getFullPathName().toRawUTF8());
    #else
     setenv ("SUPERPATTERN_SETTINGS_DIR", settingsDir.getFullPathName().toRawUTF8(), 1);
    #endif

    juce::ScopedJuceInitialiser_GUI juce;

    testHostTiming();
    testShuffleAndFlam();
    testTies();
    testPatternSwitchOnBar();
    testChannelsBypassSoloAndPlayAll();
    testSilentHost();
    testMidiClock();
    testRackAndState();
    testVersion1Migration();
    testProjectFiles();
    testSandboxBookmarks();
    testMidiExport();
    testMelodyRhythm();
    testMelodyTonalityAndRange();
    testMelodyTies();
    testMelodyArpeggio();
    testMelodyChordNames();
    testMelodyState();
    testMelodyMidiExport();
    testMonoNotesAndGate();
    testMonoTies();
    testMonoCurve();
    testMonoOrderAndEdits();
    testMonoTransposeShuffleAndSwitch();
    testMonoStateAndExport();
    testChordVoicingAndNames();
    testChordStrokes();
    testChordStyles();
    testChordPlaysInTime();
    testChordEditsStateAndExport();
    testKarvanCatalogue();
    testKarvanGenerator();
    testKarvanPlays();
    testKarvanOddMeterSwitch();
    testKarvanEditsAndState();
    testKarvanKits();
    testKarvanMelodyCatalogue();
    testKarvanMelodyGenerator();
    testKarvanLearnedPhrases();
    testKarvanSongLead();
    testKarvanMovingDegree();
    testKarvanMelodyPlays();
    testKarvanMelodyState();
    testTimelineArrangement();
    testTimelineShortTracksRestsAndLoop();
    testTimelineClipValues();
    testTimelineMelodyStartsAtClip();
    testSongPlace();
    testTimelineLoopSection();
    testTimelineTransport();
    testTimelineSoloRun();
    testSongExport();
    testTimelineState();
    testTimelinePanelForgetsRemovedDevices();

    if (failures == 0)
        std::cout << "All SuperPattern engine tests passed.\n";
    else
        std::cerr << failures << " check(s) failed.\n";
    return failures == 0 ? 0 : 1;
}
