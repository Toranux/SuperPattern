// Engine tests: timing, transport, devices, ties, state and project files.
// Run with ctest (cmake -DSP_BUILD_TESTS=ON). On Linux CI they run under xvfb.

#include "PluginProcessor.h"
#include "DrumSequencer.h"
#include "MelodySequencer.h"
#include "MonoSequencer.h"
#include "ChordSequencer.h"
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
