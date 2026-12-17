#include "DrumSequencer.h"

namespace sp
{
using namespace drum;

DrumSequencer::DrumSequencer() : Device (typeID)
{
    for (int l = 0; l < kLanes; ++l)
        notes[(size_t) l] = kDefaultNotes[l];
}

int DrumSequencer::velocityFor (uint8_t level) const
{
    switch (level)
    {
        case Soft:   return velSoft.load();
        case Medium: return velMed.load();
        case Hard:   return velHard.load();
        default:     return 0;
    }
}

int DrumSequencer::tiesAfter (const Pattern& p, int lane, int s, int length)
{
    int n = 0;
    for (int j = s + 1; j < length; ++j)
    {
        auto& st = p.steps[(size_t) lane][(size_t) j];
        if (! st.tie.load() || st.level.load() != Off) break;
        ++n;
    }
    return n;
}

int DrumSequencer::tiesAfter (const PatternData& d, int lane, int s, int length)
{
    int n = 0;
    for (int j = s + 1; j < length && d.tie[lane][j] && d.level[lane][j] == Off; ++j)
        ++n;
    return n;
}

double DrumSequencer::stepTime (long long k, double stepLen, bool shuffle, float amount)
{
    double t = (double) k * stepLen;
    if (shuffle && (k & 1) != 0)
        t += stepLen * 0.5 * (double) amount;   // swing: delay every 2nd step
    return t;
}

//==============================================================================
void DrumSequencer::generate (int patternIndex, double fromPpq, double toPpq, double originPpq,
                              const Block& b, juce::MidiBuffer& out)
{
    auto& p = patterns[(size_t) patternIndex];
    const int length     = juce::jlimit (1, kMaxSteps, p.length.load());
    const double stepLen = kResolutionBeats[juce::jlimit (0, kNumResolutions - 1, p.resolution.load())];
    const bool shuffle   = p.shuffle.load();
    const float amount   = automated (pShuffle, shuffleAmount.load());
    const float gateNow  = automated (pGate, gate.load());
    const float velScale = automated (pVelocity, 1.0f);
    const bool  mute     = automated (pMute, muted.load() ? 1.0f : 0.0f) >= 0.5f;
    const int ch         = juce::jlimit (1, 16, channel.load());
    const auto flamSamples = (juce::int64) (automated (pFlam, flamMs.load()) * 0.001 * sampleRate);
    const auto stepGateSamples = juce::jmax ((juce::int64) 1, (juce::int64) (stepLen * b.samplesPerQuarter * gateNow));
    const double from = fromPpq - originPpq, to = toPpq - originPpq;   // pattern time: step 0 at originPpq

    for (long long k = (long long) std::floor (from / stepLen) - 1;; ++k)
    {
        if ((double) k * stepLen >= to)
            break;

        const double local = stepTime (k, stepLen, shuffle, amount);
        if (local < from || local >= to)
            continue;
        const double t = originPpq + local;

        const int stepIdx = (int) (((k % length) + length) % length);
        currentStep = stepIdx;

        if (mute)
            continue;

        const int offset = b.offsetFor (t);
        const juce::int64 abs = b.sampleCounter + offset;

        for (int l = 0; l < kLanes; ++l)
        {
            auto& s = p.steps[(size_t) l][(size_t) stepIdx];
            const uint8_t lvl = s.level.load();
            if (lvl == Off)
                continue;

            const int note = juce::jlimit (0, 127, notes[(size_t) l].load());
            const int vel  = juce::jlimit (1, 127, juce::roundToInt ((float) velocityFor (lvl) * velScale));
            const int ties = tiesAfter (p, l, stepIdx, length);
            const auto gateSamples = ties == 0 ? stepGateSamples
                                               : (juce::int64) (((double) ties + gateNow) * stepLen * b.samplesPerQuarter);

            if (s.flam.load() && flamSamples > 0)
            {
                const int grace = juce::jlimit (1, 127, (int) (vel * 0.7f));
                out.addEvent (juce::MidiMessage::noteOn (ch, note, (juce::uint8) grace), offset);
                schedule (abs + juce::jmin (flamSamples - 1, gateSamples), juce::MidiMessage::noteOff (ch, note));
                schedule (abs + flamSamples, juce::MidiMessage::noteOn (ch, note, (juce::uint8) vel));
                schedule (abs + flamSamples + gateSamples, juce::MidiMessage::noteOff (ch, note));
            }
            else
            {
                out.addEvent (juce::MidiMessage::noteOn (ch, note, (juce::uint8) vel), offset);
                schedule (abs + gateSamples, juce::MidiMessage::noteOff (ch, note));
            }
        }
    }
}

void DrumSequencer::render (const Block& b, juce::MidiBuffer& out)
{
    const int pp = pendingPattern.load();

    if (pp >= 0 && b.justStarted)
    {
        selectedPattern = pp;
        pendingPattern = -1;
    }
    else if (pp >= 0)
    {
        // Switch pattern on the next downbeat (bar line).
        const double barLen = b.tsNum * 4.0 / juce::jmax (1, b.tsDen);
        const double nextBar = std::ceil (b.fromPpq / barLen - 1.0e-9) * barLen;
        if (nextBar < b.toPpq)
        {
            generate (selectedPattern, b.fromPpq, nextBar, 0.0, b, out);
            selectedPattern = pp;
            pendingPattern = -1;
            generate (pp, nextBar, b.toPpq, 0.0, b, out);
            return;
        }
    }
    generate (selectedPattern, b.fromPpq, b.toPpq, 0.0, b, out);
}

//==============================================================================
// Timeline
double DrumSequencer::patternBeats (int p) const
{
    auto& pat = patterns[(size_t) juce::jlimit (0, kPatterns - 1, p)];
    return juce::jlimit (1, kMaxSteps, pat.length.load())
         * kResolutionBeats[juce::jlimit (0, kNumResolutions - 1, pat.resolution.load())];
}

void DrumSequencer::followTimeline (int p)
{
    pendingPattern = -1;
    selectedPattern = juce::jlimit (0, kPatterns - 1, p);
}

void DrumSequencer::renderPattern (int p, double fromPpq, double toPpq, double originPpq, const Block& b, juce::MidiBuffer& out)
{
    generate (juce::jlimit (0, kPatterns - 1, p), fromPpq, toPpq, originPpq, b, out);
}

const std::vector<timeline::Param>& DrumSequencer::getParams() const
{
    using timeline::Param;
    static const std::vector<Param> params {
        timeline::volumeParam(),
        Param { "gate",     "Gate",        0.05f, 1.0f, 0.01f, 100.0f, "%",   false, {} },
        Param { "velocity", "Velocity",    0.0f,  2.0f, 0.01f, 100.0f, "%",   false, {} },
        Param { "shuffle",  "Shuffle",     0.0f,  1.0f, 0.01f, 100.0f, "%",   false, {} },
        Param { "flam",     "Flam time",   1.0f, 80.0f, 1.0f,    1.0f, " ms", false, {} },
        Param { "mute",     "Mute",        0.0f,  1.0f, 1.0f,    1.0f, {},    true, {} } };
    return params;
}

void DrumSequencer::stopped (juce::MidiBuffer& out)
{
    Device::stopped (out);
    currentStep = -1;
    const int pp = pendingPattern.exchange (-1);
    if (pp >= 0) selectedPattern = pp;
}

//==============================================================================
void DrumSequencer::requestPattern (int index)
{
    index = juce::jlimit (0, kPatterns - 1, index);
    if (isPlaying.load()) pendingPattern = index;
    else                  selectedPattern = index;
}

PatternData DrumSequencer::snapshot (int p) const
{
    PatternData d;
    auto& src = patterns[(size_t) p];
    for (int l = 0; l < kLanes; ++l)
        for (int s = 0; s < kMaxSteps; ++s)
        {
            d.level[l][s] = src.steps[(size_t) l][(size_t) s].level.load();
            d.flam [l][s] = src.steps[(size_t) l][(size_t) s].flam.load();
            d.tie  [l][s] = src.steps[(size_t) l][(size_t) s].tie.load();
        }
    d.length = src.length.load();
    d.resolution = src.resolution.load();
    d.shuffle = src.shuffle.load();
    return d;
}

void DrumSequencer::restore (int p, const PatternData& d)
{
    auto& dst = patterns[(size_t) p];
    for (int l = 0; l < kLanes; ++l)
        for (int s = 0; s < kMaxSteps; ++s)
        {
            dst.steps[(size_t) l][(size_t) s].level = d.level[l][s];
            dst.steps[(size_t) l][(size_t) s].flam  = d.flam[l][s];
            dst.steps[(size_t) l][(size_t) s].tie   = d.tie[l][s];
        }
    dst.length = juce::jlimit (1, kMaxSteps, d.length);
    dst.resolution = juce::jlimit (0, kNumResolutions - 1, d.resolution);
    dst.shuffle = d.shuffle;
}

void DrumSequencer::clearPattern (int p)
{
    PatternData d;
    d.length = patterns[(size_t) p].length.load();
    d.resolution = patterns[(size_t) p].resolution.load();
    restore (p, d);
}

void DrumSequencer::shiftPattern (int p, int direction, int lane)
{
    auto d = snapshot (p);
    auto out = d;
    const int len = juce::jlimit (1, kMaxSteps, d.length);
    for (int l = 0; l < kLanes; ++l)
    {
        if (lane >= 0 && l != lane) continue;
        for (int s = 0; s < len; ++s)
        {
            const int to = ((s + direction) % len + len) % len;
            out.level[l][to] = d.level[l][s];
            out.flam [l][to] = d.flam [l][s];
            out.tie  [l][to] = d.tie  [l][s];
        }
    }
    restore (p, out);
}

void DrumSequencer::randomize (int p, int lane)
{
    auto d = snapshot (p);
    auto& rng = juce::Random::getSystemRandom();
    const int len = juce::jlimit (1, kMaxSteps, d.length);
    for (int l = 0; l < kLanes; ++l)
    {
        if (lane >= 0 && l != lane) continue;
        const float density = 0.15f + rng.nextFloat() * 0.3f;
        for (int s = 0; s < len; ++s)
        {
            d.level[l][s] = rng.nextFloat() < density ? (uint8_t) (1 + rng.nextInt (3)) : (uint8_t) Off;
            d.flam [l][s] = d.level[l][s] != Off && rng.nextFloat() < 0.05f;
            d.tie  [l][s] = false;
        }
    }
    restore (p, d);
}

void DrumSequencer::alter (int p, int lane)
{
    // Moves the existing notes to new places. Long (tied) notes stay in one piece.
    auto d = snapshot (p);
    auto& rng = juce::Random::getSystemRandom();
    const int len = juce::jlimit (1, kMaxSteps, d.length);
    for (int l = 0; l < kLanes; ++l)
    {
        if (lane >= 0 && l != lane) continue;

        struct Note { uint8_t level; bool flam; int ties; };
        std::vector<Note> notesInLane;
        for (int s = 0; s < len; ++s)
            if (d.level[l][s] != Off)
                notesInLane.push_back ({ d.level[l][s], d.flam[l][s], tiesAfter (d, l, s, len) });

        for (int s = 0; s < kMaxSteps; ++s) { d.level[l][s] = Off; d.flam[l][s] = false; d.tie[l][s] = false; }

        for (auto& n : notesInLane)
        {
            for (int attempt = 0; attempt < 32; ++attempt)
            {
                const int start = rng.nextInt (len);
                if (start + n.ties >= len) continue;
                bool free = true;
                for (int k = start; k <= start + n.ties; ++k)
                    free = free && d.level[l][k] == Off && ! d.tie[l][k];
                if (! free) continue;
                d.level[l][start] = n.level;
                d.flam [l][start] = n.flam;
                for (int k = 1; k <= n.ties; ++k) d.tie[l][start + k] = true;
                break;
            }
        }
    }
    restore (p, d);
}

juce::File DrumSequencer::writeMidiFile (int p, double bpm, const juce::File& file) const
{
    constexpr int ppq = 960;
    const auto d = snapshot (p);
    const double stepLen = kResolutionBeats[juce::jlimit (0, kNumResolutions - 1, d.resolution)];
    const double flamQ = flamMs.load() * 0.001 * bpm / 60.0;
    const int ch = channel.load();

    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / bpm)), 0);

    for (int s = 0; s < d.length; ++s)
    {
        const double t = stepTime (s, stepLen, d.shuffle, shuffleAmount.load());
        for (int l = 0; l < kLanes; ++l)
        {
            if (d.level[l][s] == Off) continue;
            const int note = notes[(size_t) l].load();
            const int vel  = juce::jlimit (1, 127, velocityFor (d.level[l][s]));
            const int ties = tiesAfter (d, l, s, d.length);
            const double len = (ties + gate.load()) * stepLen;
            double start = t;
            if (d.flam[l][s])
            {
                seq.addEvent (juce::MidiMessage::noteOn (ch, note, (juce::uint8) juce::jlimit (1, 127, (int) (vel * 0.7f))), start * ppq);
                seq.addEvent (juce::MidiMessage::noteOff (ch, note), (start + juce::jmin (flamQ * 0.9, len)) * ppq);
                start += flamQ;
            }
            seq.addEvent (juce::MidiMessage::noteOn (ch, note, (juce::uint8) vel), start * ppq);
            seq.addEvent (juce::MidiMessage::noteOff (ch, note), (start + len) * ppq);
        }
    }
    seq.addEvent (juce::MidiMessage::endOfTrack(), d.length * stepLen * ppq);
    seq.sort();
    seq.updateMatchedPairs();

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (ppq);
    mf.addTrack (seq);
    file.deleteFile();
    juce::FileOutputStream os (file);
    if (os.openedOk())
        mf.writeTo (os);
    return file;
}

//==============================================================================
void DrumSequencer::saveState (juce::XmlElement& e) const
{
    Device::saveState (e);
    e.setAttribute ("selected", selectedPattern.load());
    e.setAttribute ("muted", muted.load());
    e.setAttribute ("shuffleAmount", (double) shuffleAmount.load());
    e.setAttribute ("flamMs", (double) flamMs.load());
    e.setAttribute ("gate", (double) gate.load());
    e.setAttribute ("velSoft", velSoft.load());
    e.setAttribute ("velMed", velMed.load());
    e.setAttribute ("velHard", velHard.load());

    for (int l = 0; l < kLanes; ++l)
        e.createNewChildElement ("Lane")->setAttribute ("note", notes[(size_t) l].load());

    for (int p = 0; p < kPatterns; ++p)
    {
        const auto d = snapshot (p);
        auto* pe = e.createNewChildElement ("Pattern");
        pe->setAttribute ("length", d.length);
        pe->setAttribute ("resolution", d.resolution);
        pe->setAttribute ("shuffle", d.shuffle);
        for (int l = 0; l < kLanes; ++l)
        {
            juce::String lv, fl, tl;
            for (int s = 0; s < kMaxSteps; ++s)
            {
                lv << juce::String::charToString ((juce::juce_wchar) ('0' + d.level[l][s]));
                fl << (d.flam[l][s] ? "1" : "0");
                tl << (d.tie[l][s] ? "1" : "0");
            }
            pe->setAttribute ("l" + juce::String (l), lv);
            pe->setAttribute ("f" + juce::String (l), fl);
            pe->setAttribute ("t" + juce::String (l), tl);
        }
    }
}

void DrumSequencer::loadState (const juce::XmlElement& e)
{
    Device::loadState (e);
    if (e.hasAttribute ("enabled"))   // version 1 projects
        bypass = ! e.getBoolAttribute ("enabled", true);

    selectedPattern = juce::jlimit (0, kPatterns - 1, e.getIntAttribute ("selected", 0));
    muted           = e.getBoolAttribute ("muted", false);
    shuffleAmount   = (float) e.getDoubleAttribute ("shuffleAmount", 0.5);
    flamMs          = (float) e.getDoubleAttribute ("flamMs", 20.0);
    gate            = (float) e.getDoubleAttribute ("gate", 0.5);
    velSoft         = e.getIntAttribute ("velSoft", 45);
    velMed          = e.getIntAttribute ("velMed", 90);
    velHard         = e.getIntAttribute ("velHard", 127);

    int l = 0;
    for (auto* le : e.getChildWithTagNameIterator ("Lane"))
    {
        if (l >= kLanes) break;
        notes[(size_t) l] = juce::jlimit (0, 127, le->getIntAttribute ("note", kDefaultNotes[l]));
        if (l == 0 && ! e.hasAttribute ("channel") && le->hasAttribute ("channel"))
            channel = juce::jlimit (1, 16, le->getIntAttribute ("channel", 10));   // version 1
        ++l;
    }

    int p = 0;
    for (auto* pe : e.getChildWithTagNameIterator ("Pattern"))
    {
        if (p >= kPatterns) break;
        PatternData d;
        d.length     = pe->getIntAttribute ("length", 16);
        d.resolution = pe->getIntAttribute ("resolution", kDefaultResolution);
        d.shuffle    = pe->getBoolAttribute ("shuffle", false);
        for (int ln = 0; ln < kLanes; ++ln)
        {
            const auto lv = pe->getStringAttribute ("l" + juce::String (ln));
            const auto fl = pe->getStringAttribute ("f" + juce::String (ln));
            const auto tl = pe->getStringAttribute ("t" + juce::String (ln));
            for (int s = 0; s < kMaxSteps; ++s)
            {
                if (s < lv.length()) d.level[ln][s] = (uint8_t) juce::jlimit (0, 3, (int) (lv[s] - '0'));
                if (s < fl.length()) d.flam [ln][s] = fl[s] == '1';
                if (s < tl.length()) d.tie  [ln][s] = tl[s] == '1';
            }
        }
        restore (p, d);
        ++p;
    }
}
} // namespace sp
