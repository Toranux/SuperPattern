#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "SandboxAccess.h"
#include "Control/ControlServer.h"

static std::atomic<int> instanceCounter { 0 };

std::function<void()> SuperPatternProcessor::showAudioSettings;

//==============================================================================
SuperPatternProcessor::SuperPatternProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    // Own virtual MIDI port (works in hosts that can see it; MPC cannot -> use IAC).
    const int n = ++instanceCounter;
    virtualPortName = n == 1 ? "SuperPattern Out" : "SuperPattern Out " + juce::String (n);
   #if JUCE_LINUX || JUCE_BSD || JUCE_MAC || JUCE_IOS
    virtualOut = juce::MidiOutput::createNewDevice (virtualPortName);   // not available on Windows
   #endif
    if (virtualOut != nullptr)
        virtualOut->startBackgroundThread();

    // Defaults: the macOS IAC bus for output and clock, if it is enabled.
    for (auto& d : juce::MidiOutput::getAvailableDevices())
        if (d.name.containsIgnoreCase ("IAC")) { setOutputDevice (d.name); break; }
    if (getOutputDeviceName().isEmpty())
        virtualOutEnabled = virtualOut != nullptr;

    for (auto& d : juce::MidiInput::getAvailableDevices())
        if (d.name.containsIgnoreCase ("IAC")) { setClockInput (d.name); break; }

    resetHistory();
    startTimer (250);
    sp::control::Server::attach (*this);
}

SuperPatternProcessor::~SuperPatternProcessor()
{
    sp::control::Server::detach (*this);
    stopTimer();
    aliveToken.reset();
    for (int ch = 1; ch <= 16; ++ch)
        sendNowToOutputs (juce::MidiMessage::allNotesOff (ch));
    if (virtualOut != nullptr)
        virtualOut->stopBackgroundThread();
    setOutputDevice ({});
    setClockInput ({});
}

void SuperPatternProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    for (auto& s : slots)
        if (auto* d = s.load())
            d->prepare (sr);
}

//==============================================================================
// Rack
juce::String SuperPatternProcessor::nextDefaultName (const sp::DeviceType& type) const
{
    const juce::ScopedLock sl (rackLock);
    int highest = 0;
    const auto prefix = type.defaultName + " ";
    for (auto* d : order)
        if (d->name.startsWith (prefix))
            highest = juce::jmax (highest, d->name.substring (prefix.length()).getIntValue());
    return prefix + juce::String (highest + 1);
}

sp::Device* SuperPatternProcessor::addDevice (const juce::String& typeId)
{
    auto* type = sp::findDeviceType (typeId);
    if (type == nullptr)
        return nullptr;

    auto device = type->create();
    device->name = nextDefaultName (*type);
    device->prepare (sampleRate);

    const juce::ScopedLock sl (rackLock);
    for (auto& s : slots)
    {
        if (s.load() == nullptr)
        {
            auto* raw = device.get();
            owned.push_back (std::move (device));
            order.push_back (raw);      // new devices go to the bottom
            s.store (raw);
            ++rackVersion;
            return raw;
        }
    }
    return nullptr;
}

void SuperPatternProcessor::removeDevice (sp::Device* d)
{
    const juce::ScopedLock sl (rackLock);
    for (auto& s : slots)
        if (s.load() == d)
            s.store (nullptr);

    order.erase (std::remove (order.begin(), order.end(), d), order.end());
    for (auto it = owned.begin(); it != owned.end(); ++it)
    {
        if (it->get() == d)
        {
            // Keep it alive until the audio thread can no longer be using it.
            graveyard.push_back ({ std::move (*it), blockCounter.load(), juce::Time::getMillisecondCounterHiRes() });
            owned.erase (it);
            break;
        }
    }
    sendNowToOutputs (juce::MidiMessage::allNotesOff (d->channel.load()));
    ++rackVersion;
}

void SuperPatternProcessor::moveDevice (sp::Device* d, int direction)
{
    const juce::ScopedLock sl (rackLock);
    auto it = std::find (order.begin(), order.end(), d);
    if (it == order.end()) return;
    const auto pos = (long) std::distance (order.begin(), it);
    const auto to = pos + direction;
    if (to < 0 || to >= (long) order.size()) return;
    std::swap (order[(size_t) pos], order[(size_t) to]);
    ++rackVersion;
}

std::vector<sp::Device*> SuperPatternProcessor::getDevices() const
{
    const juce::ScopedLock sl (rackLock);
    return order;
}

void SuperPatternProcessor::timerCallback()
{
    const juce::ScopedLock sl (rackLock);
    const auto now = juce::Time::getMillisecondCounterHiRes();
    graveyard.erase (std::remove_if (graveyard.begin(), graveyard.end(), [&] (const Dead& dead)
    {
        return blockCounter.load() >= dead.block + 2 || now - dead.timeMs > 2000.0;
    }), graveyard.end());
}

void SuperPatternProcessor::previewNote (int channel, int note, int velocity)
{
    channel  = juce::jlimit (1, 16, channel);
    note     = juce::jlimit (0, 127, note);
    velocity = juce::jlimit (1, 127, velocity);

    auto send = [this] (const juce::MidiMessage& m)
    {
        sendNowToOutputs (m);
        if (hostOutEnabled.load())
            previewFifo.write (1).forEach ([&] (int i) { previewBuffer[(size_t) i] = m; });
    };

    send (juce::MidiMessage::noteOn (channel, note, (juce::uint8) velocity));
    std::weak_ptr<int> alive = aliveToken;
    juce::Timer::callAfterDelay (300, [alive, channel, note, send]
    {
        if (! alive.expired())
            send (juce::MidiMessage::noteOff (channel, note));
    });
}

//==============================================================================
// Timeline
double SuperPatternProcessor::songLength() const
{
    const double bar = barBeats();
    double len = 0.0;
    for (auto& s : slots)
        if (auto* d = s.load())
            len = juce::jmax (len, d->trackBeats (bar));
    return len;
}

sp::timeline::Song SuperPatternProcessor::currentSong() const
{
    sp::timeline::Song song;
    song.barBeats    = barBeats();
    song.lengthBeats = songLength();
    song.loop        = timelineLoop.load();
    song.loopStart   = juce::jmax (0.0, loopStart.load());
    song.loopEnd     = loopEnd.load();
    song.loopCount   = juce::jmax (0, loopCount.load());
    song.endOn       = endEnabled.load();
    song.end         = endPosition.load();

    // Synced to a host with a loop range: as many passes as fit before the host loops back.
    const double hostEnd = hostLoopEnd.load();
    if (fitToHost.load() && hostEnd > 0.0 && song.looping())
    {
        const int n = song.passesWithin (hostEnd);
        song.loopCount = song.loopCount == 0 ? n : juce::jmin (song.loopCount, n);
    }
    return song;
}

sp::songexport::Settings SuperPatternProcessor::songExportSettings() const
{
    sp::songexport::Settings s;
    s.song  = sp::songexport::exportSong (currentSong());
    s.bpm   = currentBpm.load();
    s.tsNum = timeSigNum.load();
    s.tsDen = timeSigDen.load();
    return s;
}

void SuperPatternProcessor::seedEmptyTracks()
{
    for (auto* d : getDevices())
        if (d->numPatterns() > 0 && d->track.size() == 0)
            d->track.setClips ({ sp::timeline::Clip (d->currentPattern(), 1) });
}

void SuperPatternProcessor::renderDevice (sp::Device& d, const sp::Block& b, bool timeline, const sp::timeline::Song& song)
{
    if (timeline) d.renderTimeline (b, seqOut, song);
    else          d.render (b, seqOut);
}

void SuperPatternProcessor::stopAll()
{
    playAll = false;
    for (auto* d : getDevices())
        d->running = false;
}

//==============================================================================
// MIDI ports
void SuperPatternProcessor::sendNowToOutputs (const juce::MidiMessage& m)
{
    if (virtualOut != nullptr && virtualOutEnabled.load())
        virtualOut->sendMessageNow (m);
    const juce::SpinLock::ScopedLockType sl (outLock);
    if (deviceOut != nullptr)
        deviceOut->sendMessageNow (m);
}

void SuperPatternProcessor::setOutputDevice (const juce::String& name)
{
    std::unique_ptr<juce::MidiOutput> newOut;
    if (name.isNotEmpty())
        for (auto& d : juce::MidiOutput::getAvailableDevices())
            if (d.name == name) { newOut = juce::MidiOutput::openDevice (d.identifier); break; }

    if (newOut != nullptr)
        newOut->startBackgroundThread();

    std::unique_ptr<juce::MidiOutput> old;
    {
        const juce::SpinLock::ScopedLockType sl (outLock);
        old = std::move (deviceOut);
        deviceOut = std::move (newOut);
        deviceOutName = name;
    }
    if (old != nullptr)
    {
        for (int ch = 1; ch <= 16; ++ch)
            old->sendMessageNow (juce::MidiMessage::allNotesOff (ch));
        old->stopBackgroundThread();
    }
}

juce::String SuperPatternProcessor::getOutputDeviceName() const
{
    const juce::SpinLock::ScopedLockType sl (outLock);
    return deviceOutName;
}

void SuperPatternProcessor::setClockInput (const juce::String& name)
{
    std::unique_ptr<juce::MidiInput> newIn;
    if (name.isNotEmpty())
        for (auto& d : juce::MidiInput::getAvailableDevices())
            if (d.name == name) { newIn = juce::MidiInput::openDevice (d.identifier, this); break; }

    const juce::ScopedLock sl (clockLock);
    if (clockIn != nullptr)
        clockIn->stop();
    clockIn = std::move (newIn);
    clockInName = name;
    clkRunning = false;
    if (clockIn != nullptr)
        clockIn->start();
}

juce::String SuperPatternProcessor::getClockInputName() const
{
    const juce::ScopedLock sl (clockLock);
    return clockInName;
}

void SuperPatternProcessor::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m)
{
    // Only transport / clock messages are used; notes on this port are ignored.
    if (m.isMidiStart())
    {
        clkPpq = -1.0 / 24.0;   // the first clock after Start is beat 0
        clkStarted = true;
        clkRunning = true;
    }
    else if (m.isMidiContinue())  clkRunning = true;
    else if (m.isMidiStop())      clkRunning = false;
    else if (m.isSongPositionPointer())
    {
        clkPpq = m.getSongPositionPointerMidiBeat() / 4.0;
    }
    else if (m.isMidiClock())
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const double last = clkLastTickMs.exchange (now);
        const double dt = now - last;
        if (last > 0.0 && dt > 0.5 && dt < 200.0)
        {
            clkTickAvgMs = clkTickAvgMs <= 0.0 ? dt : clkTickAvgMs * 0.9 + dt * 0.1;
            clkBpm = juce::jlimit (20.0, 999.0, 60000.0 / (clkTickAvgMs * 24.0));
        }
        if (clkRunning.load())
            clkPpq = clkPpq.load() + 1.0 / 24.0;
    }
}

//==============================================================================
void SuperPatternProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    const int numSamples = buffer.getNumSamples();
    seqOut.clear();

    // ---- Host info ----------------------------------------------------------
    double hostBpm = 0.0, hostPpq = 0.0;
    bool reportedPlaying = false, hasPpq = false;
    int tsNum = 4, tsDen = 4;
    double hostLoopTo = -1.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm())            hostBpm = *b;
            if (auto q = pos->getPpqPosition())    { hostPpq = *q; hasPpq = true; }
            if (auto ts = pos->getTimeSignature()) { tsNum = ts->numerator; tsDen = ts->denominator; }
            reportedPlaying = pos->getIsPlaying();
            if (pos->getIsLooping())
                if (auto lp = pos->getLoopPoints())
                    if (lp->ppqEnd > lp->ppqStart + 1.0e-6)
                        hostLoopTo = lp->ppqEnd;
        }

    // Hosts that never say "playing": a moving song position also counts.
    const bool moved = hasPpq && lastHostPpqValid && std::abs (hostPpq - lastHostPpq) > 1.0e-7;
    if (moved && movingBlocks == 0) moveStartPpq = lastHostPpq;
    movingBlocks = moved ? movingBlocks + 1 : 0;
    lastHostPpq = hostPpq;
    lastHostPpqValid = hasPpq;

    const bool sync = syncEnabled.load();
    const double nowMs = juce::Time::getMillisecondCounterHiRes();
    const bool clockRunning = sync && clkRunning.load() && nowMs - clkLastTickMs.load() < 500.0;
    const bool hostPlaying  = sync && ! clockRunning && (reportedPlaying || movingBlocks >= 2);

    // ---- Tempo --------------------------------------------------------------
    double bpm = internalBpm.load();
    if (clockRunning)                bpm = clkBpm.load();
    else if (sync && hostBpm > 0.0)  bpm = hostBpm;
    bpm = juce::jlimit (20.0, 999.0, bpm);
    currentBpm = bpm;
    const double spq = sampleRate * 60.0 / bpm;
    const double blockLen = numSamples / spq;

    // ---- Transport position -------------------------------------------------
    bool transport = false;
    double tStart = 0.0, catchUp = -1.0;

    if (clockRunning)
    {
        const double tickMs = 60000.0 / (bpm * 24.0);
        const double clockNow = clkPpq.load() + juce::jlimit (0.0, 1.0, (nowMs - clkLastTickMs.load()) / tickMs) / 24.0;
        if (clkStarted.exchange (false))  transportPpq = 0.0;
        else if (! wasClockRunning)       transportPpq = juce::jmax (0.0, clockNow);
        else
        {
            const double err = clockNow - transportPpq;
            transportPpq += std::abs (err) > 0.5 ? err : err * 0.05;
        }
        transport = true;
        tStart = juce::jmax (0.0, transportPpq);
        transportPpq += blockLen;
    }
    else if (hostPlaying && hasPpq)
    {
        transport = true;
        tStart = hostPpq;
        if (! reportedPlaying && ! wasHostPlaying && moveStartPpq < hostPpq && hostPpq - moveStartPpq < 1.0)
            catchUp = moveStartPpq;
        transportPpq = hostPpq + blockLen;
    }
    else if (hostPlaying || playAll.load())
    {
        const bool startNow = (hostPlaying && ! wasHostPlaying) || (playAll.load() && ! wasPlayAll);
        if (startNow || ! wasTransportPlaying) transportPpq = 0.0;
        transport = true;
        tStart = transportPpq;
        transportPpq += blockLen;
    }

    // ---- Timeline -----------------------------------------------------------
    timeSigNum = juce::jlimit (1, 32, tsNum);
    timeSigDen = juce::jlimit (1, 32, tsDen);
    hostLoopEnd = sync && ! clockRunning ? hostLoopTo : -1.0;
    const bool timeline = timelineEnabled.load();
    sp::timeline::Song song;
    if (timeline)
        song = currentSong();
    else if (wasTimeline)
    {
        for (auto& slot : slots)
            if (auto* d = slot.load())
                d->clearAutomation();
    }
    wasTimeline = timeline;

    // Song time = transport time + songOffset. Play starts at the cue position; a jump while
    // playing keeps the position within the bar (or beat), so the grid stays on the host's.
    const bool transportJustStarted = transport && ! wasTransportPlaying;
    bool jumped = false;
    if (transport && timeline)
    {
        const double barLen = song.barBeats;
        if (transportJustStarted)
        {
            seekRequest = -1.0;
            const double cue = juce::jmax (0.0, cuePosition.load());
            songOffset = cue > 0.0 ? song.timeOf (cue) - std::floor (tStart / barLen + 1.0e-9) * barLen : 0.0;
        }
        const double target = seekRequest.exchange (-1.0);
        if (target >= 0.0 && ! transportJustStarted)
        {
            const auto now = song.place (juce::jmax (0.0, tStart + songOffset));
            const bool onBar = std::abs (target / barLen - std::round (target / barLen)) < 1.0e-6;
            const double unit = onBar ? barLen : 1.0;
            const double phase = now.ended ? 0.0 : now.pos - std::floor (now.pos / unit + 1.0e-9) * unit;
            songOffset = song.timeOf (target + phase, now.pass) - tStart;
            jumped = true;
        }
    }
    else
    {
        songOffset = 0.0;
    }
    const double songStart = tStart + songOffset;
    if (catchUp >= 0.0)
        catchUp += songOffset;

    double shownPos = -1.0;
    int pass = 0;
    bool ended = false;
    if (transport)
    {
        shownPos = juce::jmax (0.0, songStart);
        if (timeline)
        {
            const auto place = song.place (shownPos);
            shownPos = place.pos;
            pass = place.pass;
            ended = place.ended;
        }
    }
    songPosition = shownPos;
    loopPass = pass;
    songEnded = ended;

    // Not synced to anything (Play all): the song stops at the end marker.
    // Synced, the host or the clock owns play and stop: the devices stay silent until it stops.
    if (ended && playAll.load() && ! clockRunning && ! hostPlaying)
        playAll = false;

    clockDriven = clockRunning;
    hostDriven  = hostPlaying;
    wasClockRunning = clockRunning;
    wasHostPlaying = hostPlaying;
    wasPlayAll = playAll.load();
    wasTransportPlaying = transport;
    transportPlaying = transport;

    // ---- Devices ------------------------------------------------------------
    sp::Block b;
    b.samplesPerQuarter = spq;
    b.bpm = bpm;
    b.numSamples = numSamples;
    b.tsNum = tsNum;
    b.tsDen = tsDen;
    b.sampleCounter = sampleCounter;

    for (auto& slot : slots)
    {
        auto* d = slot.load();
        if (d == nullptr)
            continue;

        const bool active = ! d->bypass.load();
        bool play = false, solo = false;

        if (active && transport)
        {
            play = true;
            b.fromPpq = songStart;
            b.blockStartPpq = songStart;
            b.justStarted = transportJustStarted || ! d->wasPlaying || jumped;
            d->wasSoloRunning = false;
            if (jumped && d->wasPlaying)
                d->stopped (seqOut);   // no hanging notes from before the jump

            if (catchUp >= 0.0)
            {
                auto late = b;
                late.fromPpq = catchUp;
                late.toPpq = songStart;
                renderDevice (*d, late, timeline, song);   // late notes land at offset 0
                b.justStarted = false;
            }
        }
        else if (active && d->running.load())
        {
            if (! d->wasSoloRunning)
                d->runOrigin = freeRunPpq;   // start this device from its beginning
            play = true;
            b.fromPpq = freeRunPpq - d->runOrigin;
            b.blockStartPpq = b.fromPpq;
            b.justStarted = ! d->wasPlaying;
            d->wasSoloRunning = true;
            solo = true;
        }
        else
        {
            d->wasSoloRunning = false;
        }

        if (play)
        {
            b.toPpq = b.fromPpq + blockLen;
            // RUN on its own (transport stopped): the device's selected pattern, not its track,
            // so a pattern can be worked on without playing the song.
            if (solo && timeline)
                d->clearAutomation();
            renderDevice (*d, b, timeline && ! solo, song);
        }
        else if (d->wasPlaying)
        {
            d->stopped (seqOut);
            if (timeline)
                d->resetTimeline (seqOut);   // stopped: the device's own values again
        }

        d->processDue (sampleCounter, numSamples, seqOut);
        d->wasPlaying = play;
        d->isPlaying = play;
    }

    freeRunPpq += blockLen;
    sampleCounter += numSamples;
    ++blockCounter;

    // ---- Outputs ------------------------------------------------------------
    if (! seqOut.isEmpty())
    {
        if (virtualOut != nullptr && virtualOutEnabled.load())
            virtualOut->sendBlockOfMessages (seqOut, nowMs, sampleRate);

        const juce::SpinLock::ScopedTryLockType tl (outLock);
        if (tl.isLocked() && deviceOut != nullptr)
            deviceOut->sendBlockOfMessages (seqOut, nowMs, sampleRate);
    }

    if (hostOutEnabled.load())
    {
        midi.addEvents (seqOut, 0, numSamples, 0);
        previewFifo.read (previewFifo.getNumReady()).forEach ([&] (int i) { midi.addEvent (previewBuffer[(size_t) i], 0); });
    }
}

//==============================================================================
// State
namespace
{
    // App-wide settings shared by every SuperPattern instance (recent projects).
    // macOS:   ~/Library/Application Support/SuperPattern/SuperPattern.settings
    // Windows: %APPDATA%\SuperPattern\SuperPattern.settings
    // Linux:   ~/.config/SuperPattern/SuperPattern.settings
    // The environment variable SUPERPATTERN_SETTINGS_DIR overrides the folder (used by the tests).
    struct AppSettings
    {
        AppSettings()
        {
            juce::PropertiesFile::Options o;
            o.applicationName     = "SuperPattern";
            o.filenameSuffix      = ".settings";
            o.folderName          = "SuperPattern";
            o.osxLibrarySubFolder = "Application Support";

            auto file = o.getDefaultFile();
            const auto overrideDir = juce::SystemStats::getEnvironmentVariable ("SUPERPATTERN_SETTINGS_DIR", {});
            if (overrideDir.isNotEmpty())
                file = juce::File (overrideDir).getChildFile ("SuperPattern.settings");

            file.getParentDirectory().createDirectory();
            settings = std::make_unique<juce::PropertiesFile> (file, o);
        }
        juce::PropertiesFile& get() { return *settings; }
        std::unique_ptr<juce::PropertiesFile> settings;
        juce::CriticalSection lock;
        juce::StringArray accessRestored;   // recent projects whose bookmark was resolved this session
    };

    // Security-scoped bookmark of a recent project (macOS sandbox), stored next to the list.
    juce::String bookmarkKey (const juce::String& path) { return "bookmark:" + path; }

    constexpr int maxRecent = 20;
}

std::unique_ptr<juce::XmlElement> SuperPatternProcessor::createStateXml (bool forProjectFile) const
{
    auto root = std::make_unique<juce::XmlElement> ("SuperPattern");
    root->setAttribute ("version", 2);
    root->setAttribute ("sync", syncEnabled.load());
    root->setAttribute ("bpm", (double) internalBpm.load());
    root->setAttribute ("previewOnSelect", previewOnSelect.load());
    root->setAttribute ("previewOnNoteChange", previewOnNoteChange.load());
    root->setAttribute ("timeline", timelineEnabled.load());
    root->setAttribute ("timelineLoop", timelineLoop.load());
    root->setAttribute ("loopStart", loopStart.load());
    root->setAttribute ("loopEnd", loopEnd.load());
    root->setAttribute ("loopCount", loopCount.load());
    root->setAttribute ("timelineEnd", endEnabled.load());
    root->setAttribute ("endPosition", endPosition.load());
    root->setAttribute ("fitToHost", fitToHost.load());
    root->setAttribute ("timelineHeight", timelineHeight);
    root->setAttribute ("timelineZoom", (double) timelineZoom);

    if (! forProjectFile)
    {
        // Routing belongs to this computer / host session, not to the project file.
        root->setAttribute ("virtualOut", virtualOutEnabled.load());
        root->setAttribute ("hostOut", hostOutEnabled.load());
        root->setAttribute ("outDevice", getOutputDeviceName());
        root->setAttribute ("clockIn", getClockInputName());
        root->setAttribute ("projectFile", getProjectFile().getFullPathName());
        root->setAttribute ("editorWidth", editorWidth);
        root->setAttribute ("editorHeight", editorHeight);
    }

    const juce::ScopedLock sl (rackLock);
    for (auto* d : order)
        d->saveState (*root->createNewChildElement ("Device"));
    return root;
}

void SuperPatternProcessor::loadStateXml (const juce::XmlElement& xml, bool fromProjectFile)
{
    syncEnabled         = xml.getBoolAttribute ("sync", true);
    internalBpm         = (float) xml.getDoubleAttribute ("bpm", 120.0);
    previewOnSelect     = xml.getBoolAttribute ("previewOnSelect", true);
    previewOnNoteChange = xml.getBoolAttribute ("previewOnNoteChange", true);
    timelineEnabled     = xml.getBoolAttribute ("timeline", false);
    timelineLoop        = xml.getBoolAttribute ("timelineLoop", true);
    loopStart           = juce::jmax (0.0, xml.getDoubleAttribute ("loopStart", 0.0));
    loopEnd             = xml.getDoubleAttribute ("loopEnd", -1.0);
    loopCount           = juce::jlimit (0, 999, xml.getIntAttribute ("loopCount", 0));
    endEnabled          = xml.getBoolAttribute ("timelineEnd", false);
    endPosition         = xml.getDoubleAttribute ("endPosition", -1.0);
    fitToHost           = xml.getBoolAttribute ("fitToHost", true);
    cuePosition         = 0.0;
    timelineHeight      = juce::jlimit (120, 2000, xml.getIntAttribute ("timelineHeight", timelineHeight));
    timelineZoom        = (float) juce::jlimit (2.0, 120.0, xml.getDoubleAttribute ("timelineZoom", timelineZoom));

    if (! fromProjectFile)
    {
        virtualOutEnabled = xml.getBoolAttribute ("virtualOut", false);
        hostOutEnabled    = xml.getBoolAttribute ("hostOut", false);
        setOutputDevice (xml.getStringAttribute ("outDevice"));
        if (xml.hasAttribute ("clockIn"))
            setClockInput (xml.getStringAttribute ("clockIn"));

        editorWidth  = juce::jlimit (400, 10000, xml.getIntAttribute ("editorWidth", editorWidth));
        editorHeight = juce::jlimit (300, 10000, xml.getIntAttribute ("editorHeight", editorHeight));

        const auto path = xml.getStringAttribute ("projectFile");
        const juce::ScopedLock sl (projectLock);
        projectFile = juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
    }

    for (auto* d : getDevices())
        removeDevice (d);

    if (xml.getIntAttribute ("version", 1) < 2)
    {
        // Version 1: one drum sequencer stored on the root element.
        if (auto* d = addDevice ("drum-pattern"))
            d->loadState (xml);
        return;
    }

    for (auto* e : xml.getChildWithTagNameIterator ("Device"))
        if (auto* d = addDevice (e->getStringAttribute ("type")))
            d->loadState (*e);
}

juce::String SuperPatternProcessor::exportProjectText() const
{
    return createStateXml (true)->toString (juce::XmlElement::TextFormat().withoutHeader());
}

bool SuperPatternProcessor::importProjectText (const juce::String& text)
{
    auto xml = juce::XmlDocument::parse (text);
    if (xml == nullptr || ! xml->hasTagName ("SuperPattern"))
        return false;
    stopAll();
    loadStateXml (*xml, true);
    return true;
}

void SuperPatternProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    copyXmlToBinary (*createStateXml (false), dest);
}

void SuperPatternProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml != nullptr && xml->hasTagName ("SuperPattern"))
    {
        loadStateXml (*xml, false);
        resetHistory();
    }
}

//==============================================================================
// Project files
juce::File SuperPatternProcessor::getProjectFile() const
{
    const juce::ScopedLock sl (projectLock);
    return projectFile;
}

bool SuperPatternProcessor::saveProject (const juce::File& file)
{
    auto xml = createStateXml (true);
    if (! xml->writeTo (file))
        return false;

    {
        const juce::ScopedLock sl (projectLock);
        projectFile = file;
    }
    addRecentProject (file);
    checkpoint();
    history.markSaved();
    return true;
}

bool SuperPatternProcessor::loadProject (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName ("SuperPattern"))
        return false;

    stopAll();
    loadStateXml (*xml, true);
    {
        const juce::ScopedLock sl (projectLock);
        projectFile = file;
    }
    addRecentProject (file);
    resetHistory();
    return true;
}

void SuperPatternProcessor::newProject()
{
    stopAll();
    timelineEnabled = false;
    timelineLoop = true;
    loopStart = 0.0;
    loopEnd = -1.0;
    loopCount = 0;
    endEnabled = false;
    endPosition = -1.0;
    fitToHost = true;
    cuePosition = 0.0;
    for (auto* d : getDevices())
        removeDevice (d);
    {
        const juce::ScopedLock sl (projectLock);
        projectFile = juce::File();
    }
    resetHistory();
}

//==============================================================================
// Undo / redo
juce::int64 SuperPatternProcessor::contentKey (const juce::XmlElement& projectXml)
{
    juce::XmlElement content (projectXml);
    for (auto* view : { "timelineHeight", "timelineZoom" })
        content.removeAttribute (view);
    for (auto* d : content.getChildWithTagNameIterator ("Device"))
        for (auto* view : { "selected", "collapsed" })   // the timeline changes "selected" while playing
            d->removeAttribute (view);
    return content.toString (juce::XmlElement::TextFormat().withoutHeader().singleLine()).hashCode64();
}

void SuperPatternProcessor::resetHistory()
{
    const auto xml = createStateXml (true);
    history.reset (xml->toString (juce::XmlElement::TextFormat().withoutHeader()), contentKey (*xml));
}

bool SuperPatternProcessor::checkpoint()
{
    const auto xml = createStateXml (true);
    return history.record (xml->toString (juce::XmlElement::TextFormat().withoutHeader()), contentKey (*xml));
}

bool SuperPatternProcessor::undo()
{
    checkpoint();                       // an edit not recorded yet is the step to undo
    const auto text = history.undo();
    if (! text.has_value())
        return false;
    if (auto xml = juce::XmlDocument::parse (*text))
        loadStateXml (*xml, true);      // keeps playing: the devices are replaced like an added one
    return true;
}

bool SuperPatternProcessor::redo()
{
    checkpoint();                       // an edit after the undo drops the redo steps
    const auto text = history.redo();
    if (! text.has_value())
        return false;
    if (auto xml = juce::XmlDocument::parse (*text))
        loadStateXml (*xml, true);
    return true;
}

bool SuperPatternProcessor::hasUnsavedChanges()
{
    checkpoint();
    return history.isModified();
}

bool SuperPatternProcessor::getAppFlag (const juce::String& key, bool fallback)
{
    juce::SharedResourcePointer<AppSettings> settings;
    const juce::ScopedLock sl (settings->lock);
    return settings->get().getBoolValue (key, fallback);
}

void SuperPatternProcessor::setAppFlag (const juce::String& key, bool value)
{
    juce::SharedResourcePointer<AppSettings> settings;
    const juce::ScopedLock sl (settings->lock);
    settings->get().setValue (key, value);
    settings->get().saveIfNeeded();
}

juce::String SuperPatternProcessor::getAppText (const juce::String& key)
{
    juce::SharedResourcePointer<AppSettings> settings;
    const juce::ScopedLock sl (settings->lock);
    return settings->get().getValue (key);
}

void SuperPatternProcessor::setAppText (const juce::String& key, const juce::String& value)
{
    juce::SharedResourcePointer<AppSettings> settings;
    const juce::ScopedLock sl (settings->lock);
    settings->get().setValue (key, value);
    settings->get().saveIfNeeded();
}

juce::StringArray SuperPatternProcessor::getRecentProjects() const
{
    juce::SharedResourcePointer<AppSettings> settings;
    const juce::ScopedLock sl (settings->lock);
    juce::StringArray list;
    list.addTokens (settings->get().getValue ("recentProjects"), "\n", {});
    list.removeEmptyStrings();
    return list;
}

void SuperPatternProcessor::addRecentProject (const juce::File& file)
{
    juce::SharedResourcePointer<AppSettings> settings;
    auto list = getRecentProjects();
    const juce::ScopedLock sl (settings->lock);
    list.removeString (file.getFullPathName());
    list.insert (0, file.getFullPathName());
    while (list.size() > maxRecent)
    {
        settings->get().removeValue (bookmarkKey (list[list.size() - 1]));
        list.remove (list.size() - 1);
    }
    settings->get().setValue ("recentProjects", list.joinIntoString ("\n"));

    const auto bookmark = sp::sandbox::createBookmark (file);
    if (bookmark.isNotEmpty())
        settings->get().setValue (bookmarkKey (file.getFullPathName()), bookmark);
    settings->get().saveIfNeeded();
}

void SuperPatternProcessor::restoreRecentProjectAccess()
{
    juce::SharedResourcePointer<AppSettings> settings;
    const auto list = getRecentProjects();
    const juce::ScopedLock sl (settings->lock);
    for (const auto& path : list)
    {
        if (settings->accessRestored.contains (path))
            continue;
        const auto bookmark = settings->get().getValue (bookmarkKey (path));
        if (bookmark.isNotEmpty() && sp::sandbox::resolveBookmark (bookmark) != juce::File())
            settings->accessRestored.add (path);
    }
}

void SuperPatternProcessor::forgetRecentProject (const juce::File& file)
{
    juce::SharedResourcePointer<AppSettings> settings;
    auto list = getRecentProjects();
    const juce::ScopedLock sl (settings->lock);
    list.removeString (file.getFullPathName());
    settings->get().setValue ("recentProjects", list.joinIntoString ("\n"));
    settings->get().removeValue (bookmarkKey (file.getFullPathName()));
    settings->get().saveIfNeeded();
}

juce::AudioProcessorEditor* SuperPatternProcessor::createEditor()
{
    return new SuperPatternEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SuperPatternProcessor();
}
