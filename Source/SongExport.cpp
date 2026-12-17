#include "SongExport.h"

namespace sp::songexport
{
namespace
{
    constexpr int ticksPerQuarter = 960;
    constexpr double renderRate = 48000.0;
    constexpr int renderBlock = 256;
    constexpr double tailBeats = 8.0;   // after the end: time for the last notes to end

    struct Timed { double beats; juce::MidiMessage msg; };

    /** Note-offs before note-ons at the same time, so a repeated note isn't cut short. */
    void sortEvents (std::vector<Timed>& ev)
    {
        std::stable_sort (ev.begin(), ev.end(), [] (const Timed& a, const Timed& b)
        {
            const auto ta = (juce::int64) std::llround (a.beats * ticksPerQuarter);
            const auto tb = (juce::int64) std::llround (b.beats * ticksPerQuarter);
            if (ta != tb) return ta < tb;
            return a.msg.isNoteOff() && ! b.msg.isNoteOff();
        });
    }

    std::vector<Timed> renderEvents (const Device& src, const Settings& s)
    {
        std::vector<Timed> ev;
        const auto* type = findDeviceType (src.typeId);
        if (type == nullptr || ! type->create)
            return ev;

        // A copy of the device: the real one may be playing on the audio thread.
        auto d = type->create();
        juce::XmlElement state ("Device");
        src.saveState (state);
        d->loadState (state);
        d->bypass = false;
        d->running = false;
        d->prepare (renderRate);

        const double bpm = juce::jlimit (20.0, 999.0, s.bpm);
        const double spq = renderRate * 60.0 / bpm;
        const double total = lengthBeats (s.song);

        Block b;
        b.samplesPerQuarter = spq;
        b.bpm = bpm;
        b.numSamples = renderBlock;
        b.tsNum = s.tsNum;
        b.tsDen = s.tsDen;

        juce::MidiBuffer buf;
        juce::int64 counter = 0;
        auto collect = [&]
        {
            for (const auto m : buf)
                ev.push_back ({ (double) (counter + m.samplePosition) / spq, m.getMessage() });
            buf.clear();
        };

        for (bool first = true; (double) counter / spq < total; first = false)
        {
            b.fromPpq = (double) counter / spq;
            b.blockStartPpq = b.fromPpq;
            b.toPpq = juce::jmin (total, (double) (counter + renderBlock) / spq);
            b.sampleCounter = counter;
            b.justStarted = first;
            d->renderTimeline (b, buf, s.song);
            d->processDue (counter, renderBlock, buf);
            collect();
            counter += renderBlock;
        }

        // Let notes that are still sounding end, then cut whatever is left.
        while ((double) counter / spq < total + tailBeats)
        {
            d->processDue (counter, renderBlock, buf);
            collect();
            counter += renderBlock;
        }
        d->stopped (buf);
        collect();

        sortEvents (ev);
        return ev;
    }

    juce::MidiMessageSequence toTicks (const std::vector<Timed>& ev)
    {
        juce::MidiMessageSequence seq;
        for (const auto& e : ev)
            seq.addEvent (e.msg, (double) std::llround (e.beats * ticksPerQuarter));
        return seq;
    }

    void addHeader (juce::MidiMessageSequence& seq, const Settings& s)
    {
        seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::round (60000000.0 / juce::jlimit (20.0, 999.0, s.bpm))), 0.0);
        seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (s.tsNum, s.tsDen), 0.0);
    }

    juce::MidiMessageSequence deviceTrack (const Device& d, const Settings& s, bool withHeader)
    {
        juce::MidiMessageSequence seq;
        if (withHeader)
            addHeader (seq, s);
        seq.addEvent (juce::MidiMessage::textMetaEvent (3, d.name), 0.0);   // track name
        seq.addSequence (toTicks (renderEvents (d, s)), 0.0);
        seq.addEvent (juce::MidiMessage::endOfTrack(), juce::jmax (seq.getEndTime(), lengthBeats (s.song) * ticksPerQuarter));
        return seq;
    }

    bool write (const juce::MidiFile& mf, const juce::File& file)
    {
        file.getParentDirectory().createDirectory();
        file.deleteFile();
        juce::FileOutputStream os (file);
        return os.openedOk() && mf.writeTo (os);
    }
}

timeline::Song exportSong (timeline::Song s)
{
    const double end = s.endOn ? s.endBeats() : s.lengthBeats;
    s.endOn = true;
    s.end = end;
    if (s.looping() && s.loopCount <= 0)
        s.loopCount = 1;   // a loop that never ends: play it once
    return s;
}

double lengthBeats (const timeline::Song& s)
{
    return s.timeOf (s.endBeats());
}

juce::MidiMessageSequence renderDevice (const Device& d, const Settings& s)
{
    juce::MidiMessageSequence seq;
    for (const auto& e : renderEvents (d, s))
        seq.addEvent (e.msg, e.beats);
    return seq;
}

bool writeOneFile (const std::vector<const Device*>& devices, const Settings& s, const juce::File& file)
{
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (ticksPerQuarter);

    juce::MidiMessageSequence conductor;
    addHeader (conductor, s);
    conductor.addEvent (juce::MidiMessage::textMetaEvent (3, "SuperPattern"), 0.0);
    conductor.addEvent (juce::MidiMessage::endOfTrack(), lengthBeats (s.song) * ticksPerQuarter);
    mf.addTrack (conductor);

    for (const auto* d : devices)
        if (d != nullptr)
            mf.addTrack (deviceTrack (*d, s, false));
    return write (mf, file);
}

juce::Array<juce::File> writeSeparateFiles (const std::vector<const Device*>& devices, const Settings& s, const juce::File& folder)
{
    juce::Array<juce::File> files;
    juce::StringArray used;
    for (const auto* d : devices)
    {
        if (d == nullptr)
            continue;
        auto base = juce::File::createLegalFileName (d->name.trim());
        if (base.isEmpty())
            base = "Device";
        auto name = base;
        for (int n = 2; used.contains (name, true); ++n)
            name = base + " " + juce::String (n);
        used.add (name);

        juce::MidiFile mf;
        mf.setTicksPerQuarterNote (ticksPerQuarter);
        mf.addTrack (deviceTrack (*d, s, true));
        const auto f = folder.getChildFile (name + ".mid");
        if (write (mf, f))
            files.add (f);
    }
    return files;
}
} // namespace sp::songexport
