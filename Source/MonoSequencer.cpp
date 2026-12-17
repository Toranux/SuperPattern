#include "MonoSequencer.h"
#include "MelodySequencer.h"   // scale tables

namespace sp
{
using namespace mono;

namespace
{
long long wrap (long long v, long long m) { return m <= 0 ? 0 : ((v % m) + m) % m; }

void fill (const Pattern& src, PatternData& d)
{
    for (int i = 0; i < kMaxSteps; ++i)
    {
        d.note[i]  = src.note[(size_t) i].load();
        d.gate[i]  = src.gate[(size_t) i].load();
        d.tie[i]   = src.tie[(size_t) i].load();
        d.curve[i] = src.curve[(size_t) i].load();
    }
    d.length     = src.length.load();
    d.resolution = src.resolution.load();
    d.direction  = src.direction.load();
    d.shuffle    = src.shuffle.load();
}

juce::String hex2 (int v) { return juce::String::toHexString (v & 0xff).paddedLeft ('0', 2); }
} // namespace

bool PatternData::isEmpty() const
{
    for (int i = 0; i < kMaxSteps; ++i)
        if (gate[i] > 0 || curve[i] >= 0)
            return false;
    return true;
}

MonoSequencer::MonoSequencer() : Device (typeID)
{
    channel = 1;
}

//==============================================================================
int MonoSequencer::stepCount (const PatternData& d)
{
    return juce::jlimit (1, kMaxSteps, d.length);
}

double MonoSequencer::stepBeats (const PatternData& d)
{
    return kResolutionBeats[juce::jlimit (0, kNumResolutions - 1, d.resolution)];
}

int MonoSequencer::cycleSteps (const PatternData& d)
{
    const int n = stepCount (d);
    return (Direction) d.direction == Direction::PingPong && n > 1 ? 2 * n - 2 : n;
}

int MonoSequencer::orderAt (const PatternData& d, long long k)
{
    const int n = stepCount (d);
    switch ((Direction) juce::jlimit (0, kNumDirections - 1, d.direction))
    {
        case Direction::Forward:  return (int) wrap (k, n);
        case Direction::Backward: return n - 1 - (int) wrap (k, n);
        case Direction::PingPong:
        {
            if (n == 1) return 0;
            const int period = 2 * n - 2;
            const int ph = (int) wrap (k, period);
            return ph < n ? ph : period - ph;
        }
        case Direction::Random:
        {
            // A fixed random order: the same count always plays the same step (exports and
            // the timeline repeat exactly).
            auto h = (juce::uint32) ((juce::uint64) k * 2654435761u + 977u);
            h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
            return (int) (h % (juce::uint32) n);
        }
    }
    return 0;
}

double MonoSequencer::stepTime (const PatternData& d, long long k, float amount)
{
    const double len = stepBeats (d);
    double t = (double) k * len;
    if (d.shuffle && (k & 1) != 0)
        t += len * 0.5 * (double) amount;   // swing: delay every second step
    return t;
}

bool MonoSequencer::linked (const PatternData& d, long long k)
{
    if (wrap (k + 1, kChain) == 0) return false;   // long runs restart now and then
    const int s = orderAt (d, k), n = orderAt (d, k + 1);
    return d.tie[s] && d.gate[s] > 0 && d.gate[n] > 0 && d.note[s] == d.note[n];
}

static MonoSequencer::Note noteFrom (const PatternData& d, long long k, float gate, float amount,
                                     int transpose, float velScale)
{
    MonoSequencer::Note note;
    const int s = MonoSequencer::orderAt (d, k);
    if (d.gate[s] <= 0) return note;

    gate = juce::jlimit (0.05f, 0.95f, gate);
    const double len = MonoSequencer::stepBeats (d);
    long long j = k;
    while (MonoSequencer::linked (d, j)) ++j;      // ends at a chain boundary at the latest

    const int last = MonoSequencer::orderAt (d, j);
    const bool nextPlays = d.gate[MonoSequencer::orderAt (d, j + 1)] > 0;
    double end;
    if (d.tie[last] && nextPlays)
    {
        end = MonoSequencer::stepTime (d, j + 1, amount);     // tie into a new pitch: legato
        note.legato = true;
    }
    else if (d.tie[last])
        end = MonoSequencer::stepTime (d, j + 1, amount) + gate * len;   // tie into silence: held longer
    else
        end = MonoSequencer::stepTime (d, j, amount) + gate * len;

    note.pitch = juce::jlimit (0, 127, d.note[s] + transpose);
    note.velocity = juce::jlimit (1, 127, juce::roundToInt ((float) d.gate[s] * velScale));
    note.lengthBeats = juce::jmax (1.0e-3, end - MonoSequencer::stepTime (d, k, amount));
    return note;
}

MonoSequencer::Note MonoSequencer::noteAt (const PatternData& d, long long k, float gate, float amount,
                                           int transpose, float velScale)
{
    if (linked (d, k - 1)) return {};   // the note of the step before is still sounding
    return noteFrom (d, k, gate, amount, transpose, velScale);
}

int MonoSequencer::curveOut (const PatternData& d, long long k, bool bipolar)
{
    const int v = d.curve[orderAt (d, k)];
    if (v < 0) return bipolar ? 64 : 0;
    return juce::jlimit (0, 127, v);
}

juce::MidiMessage MonoSequencer::curveMessage (CurveDest dest, int ch, int cc, int value, bool bipolar)
{
    value = juce::jlimit (0, 127, value);
    switch (dest)
    {
        case CurveDest::PitchBend:
        {
            // Bipolar: 64 is no bend. Unipolar: 0 is no bend, 127 is full bend up.
            const double f = bipolar ? (value - 64) / 63.0 : value / 127.0;
            return juce::MidiMessage::pitchWheel (ch, juce::jlimit (0, 16383, 8192 + juce::roundToInt (f * 8191.0)));
        }
        case CurveDest::Pressure: return juce::MidiMessage::channelPressureChange (ch, value);
        case CurveDest::CC:
        case CurveDest::Off:      break;
    }
    return juce::MidiMessage::controllerEvent (ch, juce::jlimit (0, 119, cc), value);
}

//==============================================================================
void MonoSequencer::sendCurve (int value, juce::int64 at, juce::MidiBuffer* now, int offset)
{
    const auto dest = (CurveDest) juce::jlimit (0, kNumCurveDests - 1, curveDest.load());
    const auto msg = curveMessage (dest, juce::jlimit (1, 16, channel.load()), curveCC.load(), value, bipolar.load());
    if (now != nullptr) now->addEvent (msg, offset);
    else                schedule (at, msg);
}

void MonoSequencer::generate (int patternIndex, double fromPpq, double toPpq, double originPpq,
                              const Block& b, juce::MidiBuffer& out)
{
    auto& d = renderCache;
    fill (patterns[(size_t) patternIndex], d);
    const double stepLen = stepBeats (d);
    const float amount   = automated (pShuffle, shuffleAmount.load());
    const float gateNow  = automated (pGate, gate.load());
    const float velScale = automated (pVelocity, 1.0f);
    const int   tr       = juce::roundToInt (automated (pTranspose, (float) transpose.load()));
    const bool  mute     = automated (pMute, muted.load() ? 1.0f : 0.0f) >= 0.5f;
    const int   ch       = juce::jlimit (1, 16, channel.load());
    const auto  dest     = (CurveDest) juce::jlimit (0, kNumCurveDests - 1, curveDest.load());
    const bool  bip      = bipolar.load();
    const bool  smooth   = curveSmooth.load();
    const auto  overlap  = (juce::int64) (0.002 * sampleRate);    // legato: the next note starts first
    const double from = fromPpq - originPpq, to = toPpq - originPpq;   // pattern time: step 0 at originPpq

    for (long long k = (long long) std::floor (from / stepLen) - 1;; ++k)
    {
        if ((double) k * stepLen >= to)
            break;

        const double local = stepTime (d, k, amount);
        if (local < from || local >= to)
            continue;
        const double t = originPpq + local;
        const int s = orderAt (d, k);
        currentStep = s;

        if (mute)
            continue;

        const int offset = b.offsetFor (t);
        const juce::int64 abs = b.sampleCounter + offset;

        // Note. A step tied from the one before carries on that note, as long as it really is
        // still sounding (not after a pattern switch or a jump on the timeline).
        if (d.gate[s] > 0)
        {
            const int pitch = juce::jlimit (0, 127, d.note[s] + tr);
            const bool carriesOn = linked (d, k - 1) && heldPitch == pitch && heldUntil > abs;
            if (! carriesOn)
            {
                const auto n = noteFrom (d, k, gateNow, amount, tr, velScale);
                const auto length = juce::jmax ((juce::int64) 1, (juce::int64) (n.lengthBeats * b.samplesPerQuarter))
                                  + (n.legato ? overlap : 0);
                out.addEvent (juce::MidiMessage::noteOn (ch, n.pitch, (juce::uint8) n.velocity), offset);
                schedule (abs + length, juce::MidiMessage::noteOff (ch, n.pitch));
                heldPitch = n.pitch;
                heldUntil = abs + length;
                lastNote = n.pitch;
            }
        }

        // Curve
        if (dest == CurveDest::Off)
            continue;
        const int v = curveOut (d, k, bip);
        if (v != lastCurve)
        {
            sendCurve (v, abs, &out, offset);
            lastCurve = v;
        }
        if (smooth)
        {
            const int next = curveOut (d, k + 1, bip);
            if (next != v)
            {
                const auto span = (juce::int64) ((stepTime (d, k + 1, amount) - local) * b.samplesPerQuarter);
                const int points = juce::jlimit (1, 24, std::abs (next - v));
                for (int i = 1; i < points; ++i)
                {
                    const double f = (double) i / points;
                    sendCurve (juce::roundToInt (v + (next - v) * f), abs + (juce::int64) ((double) span * f), nullptr, 0);
                }
            }
        }
    }
}

void MonoSequencer::render (const Block& b, juce::MidiBuffer& out)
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

void MonoSequencer::stopped (juce::MidiBuffer& out)
{
    Device::stopped (out);
    const auto dest = (CurveDest) juce::jlimit (0, kNumCurveDests - 1, curveDest.load());
    if (dest == CurveDest::PitchBend && lastCurve >= 0)
        out.addEvent (juce::MidiMessage::pitchWheel (juce::jlimit (1, 16, channel.load()), 8192), 0);
    lastCurve = -1;
    heldPitch = -1;
    heldUntil = 0;
    currentStep = -1;
    lastNote = -1;
    const int pp = pendingPattern.exchange (-1);
    if (pp >= 0) selectedPattern = pp;
}

//==============================================================================
// Timeline
double MonoSequencer::patternBeats (int p) const
{
    auto& pat = patterns[(size_t) juce::jlimit (0, kPatterns - 1, p)];
    return juce::jlimit (1, kMaxSteps, pat.length.load())
         * kResolutionBeats[juce::jlimit (0, kNumResolutions - 1, pat.resolution.load())];
}

void MonoSequencer::followTimeline (int p)
{
    pendingPattern = -1;
    selectedPattern = juce::jlimit (0, kPatterns - 1, p);
}

void MonoSequencer::renderPattern (int p, double fromPpq, double toPpq, double originPpq, const Block& b, juce::MidiBuffer& out)
{
    generate (juce::jlimit (0, kPatterns - 1, p), fromPpq, toPpq, originPpq, b, out);
}

const std::vector<timeline::Param>& MonoSequencer::getParams() const
{
    using timeline::Param;
    static const std::vector<Param> params {
        timeline::volumeParam(),
        Param { "gate",      "Gate",      0.05f, 0.95f, 0.01f, 100.0f, "%",   false, {} },
        Param { "velocity",  "Velocity",  0.0f,  2.0f,  0.01f, 100.0f, "%",   false, {} },
        Param { "shuffle",   "Shuffle",   0.0f,  1.0f,  0.01f, 100.0f, "%",   false, {} },
        Param { "transpose", "Transpose", -24.0f, 24.0f, 1.0f,   1.0f, " st", false, {} },
        Param { "mute",      "Mute",      0.0f,  1.0f,  1.0f,    1.0f, {},    true, {} } };
    return params;
}

//==============================================================================
// Editing
void MonoSequencer::requestPattern (int index)
{
    index = juce::jlimit (0, kPatterns - 1, index);
    if (isPlaying.load()) pendingPattern = index;
    else                  selectedPattern = index;
}

PatternData MonoSequencer::snapshot (int p) const
{
    PatternData d;
    fill (patterns[(size_t) juce::jlimit (0, kPatterns - 1, p)], d);
    return d;
}

void MonoSequencer::restore (int p, const PatternData& d)
{
    auto& dst = patterns[(size_t) juce::jlimit (0, kPatterns - 1, p)];
    for (int i = 0; i < kMaxSteps; ++i)
    {
        dst.note[(size_t) i]  = juce::jlimit (0, 127, d.note[i]);
        dst.gate[(size_t) i]  = juce::jlimit (0, 127, d.gate[i]);
        dst.tie[(size_t) i]   = d.tie[i];
        dst.curve[(size_t) i] = d.curve[i] < 0 ? kEmpty : juce::jlimit (0, 127, d.curve[i]);
    }
    dst.length     = juce::jlimit (1, kMaxSteps, d.length);
    dst.resolution = juce::jlimit (0, kNumResolutions - 1, d.resolution);
    dst.direction  = juce::jlimit (0, kNumDirections - 1, d.direction);
    dst.shuffle    = d.shuffle;
}

void MonoSequencer::clearPattern (int p)
{
    // Like a new pattern, but length, resolution, direction and shuffle stay.
    const auto old = snapshot (p);
    PatternData d;
    d.length = old.length;
    d.resolution = old.resolution;
    d.direction = old.direction;
    d.shuffle = old.shuffle;
    restore (p, d);
}

void MonoSequencer::shiftSteps (int p, int direction)
{
    const auto d = snapshot (p);
    const int n = stepCount (d);
    auto out = d;
    for (int i = 0; i < n; ++i)
    {
        const auto j = wrap (i + direction, n);
        out.note[j] = d.note[i];
        out.gate[j] = d.gate[i];
        out.tie[j] = d.tie[i];
        out.curve[j] = d.curve[i];
    }
    restore (p, out);
}

void MonoSequencer::transposePattern (int p, int semitones)
{
    auto d = snapshot (p);
    for (auto& n : d.note)
        n = juce::jlimit (0, 127, n + semitones);
    restore (p, d);
}

void MonoSequencer::reversePattern (int p)
{
    const auto d = snapshot (p);
    const int n = stepCount (d);
    auto out = d;
    for (int i = 0; i < n; ++i)
    {
        out.note[i] = d.note[n - 1 - i];
        out.gate[i] = d.gate[n - 1 - i];
        out.curve[i] = d.curve[n - 1 - i];
        // A tie joins a step to the next one: reversed, it joins the mirrored pair.
        out.tie[i] = i < n - 1 ? d.tie[n - 2 - i] : d.tie[n - 1];
    }
    restore (p, out);
}

void MonoSequencer::doublePattern (int p)
{
    auto d = snapshot (p);
    const int n = stepCount (d);
    if (n * 2 > kMaxSteps) return;
    for (int i = 0; i < n; ++i)
    {
        d.note[i + n] = d.note[i];
        d.gate[i + n] = d.gate[i];
        d.tie[i + n] = d.tie[i];
        d.curve[i + n] = d.curve[i];
    }
    d.length = n * 2;
    restore (p, d);
}

bool MonoSequencer::inScale (int note) const
{
    const int s = juce::jlimit (0, kNumScales - 1, scale.load());
    if (s == 0) return true;
    const auto pc = wrap (note - key.load(), 12);
    for (int st : melody::kModeSteps[s - 1])
        if (st == pc) return true;
    return false;
}

int MonoSequencer::snapToScale (int note) const
{
    note = juce::jlimit (0, 127, note);
    for (int dist = 0; dist < 12; ++dist)
    {
        if (note - dist >= 0 && inScale (note - dist)) return note - dist;
        if (note + dist <= 127 && inScale (note + dist)) return note + dist;
    }
    return note;
}

void MonoSequencer::randomizePattern (int p, juce::Random& rng)
{
    auto d = snapshot (p);
    const int base = kLowestC + 12 * juce::jlimit (0, kOctaves - 1, viewOctave.load());
    int c = 30 + rng.nextInt (68);
    for (int i = 0; i < kMaxSteps; ++i)
    {
        const bool on = i == 0 || rng.nextFloat() < 0.7f;
        d.gate[i] = on ? 60 + rng.nextInt (68) : 0;
        int note = base + rng.nextInt (13);
        if (rng.nextFloat() < 0.1f) note += 12;
        d.note[i] = snapToScale (note);
        d.tie[i] = on && rng.nextFloat() < 0.2f;
        c = juce::jlimit (0, 127, c + rng.nextInt (49) - 24);
        d.curve[i] = c;
    }
    restore (p, d);
}

void MonoSequencer::alterPattern (int p, juce::Random& rng)
{
    auto d = snapshot (p);
    if (d.isEmpty()) return;
    const int n = stepCount (d);

    // Notes and velocities already in the pattern: changes reuse them, so it stays recognisable.
    int used[kMaxSteps], vels[kMaxSteps], numUsed = 0;
    for (int i = 0; i < n; ++i)
        if (d.gate[i] > 0) { used[numUsed] = d.note[i]; vels[numUsed] = d.gate[i]; ++numUsed; }

    auto scaleStep = [this] (int note, int dir)
    {
        for (int k = note + dir; k >= 0 && k <= 127; k += dir)
            if (inScale (k)) return k;
        return note;
    };

    for (int i = 0; i < n; ++i)
    {
        if (d.gate[i] > 0)
        {
            const float r = rng.nextFloat();
            if (r < 0.15f)      d.note[i] = used[rng.nextInt (numUsed)];
            else if (r < 0.3f)  d.note[i] = scaleStep (d.note[i], rng.nextBool() ? 1 : -1);
            if (rng.nextFloat() < 0.25f) d.gate[i] = juce::jlimit (1, 127, d.gate[i] + rng.nextInt (61) - 30);
            if (rng.nextFloat() < 0.12f) d.tie[i] = ! d.tie[i];
            if (rng.nextFloat() < 0.08f) { d.gate[i] = 0; d.tie[i] = false; }
        }
        else if (numUsed > 0 && rng.nextFloat() < 0.15f)
        {
            const int pick = rng.nextInt (numUsed);
            d.gate[i] = vels[pick];
            d.note[i] = used[pick];
        }
        if (d.curve[i] >= 0 && rng.nextFloat() < 0.35f)
            d.curve[i] = juce::jlimit (0, 127, d.curve[i] + rng.nextInt (41) - 20);
    }
    restore (p, d);
}

juce::File MonoSequencer::writeMidiFile (int p, double bpm, const juce::File& file) const
{
    constexpr int ppq = 960;
    const auto d = snapshot (p);
    const int cycle = cycleSteps (d);
    const double total = cycle * stepBeats (d);
    const float amount = shuffleAmount.load();
    const int ch = juce::jlimit (1, 16, channel.load());
    const auto dest = (CurveDest) juce::jlimit (0, kNumCurveDests - 1, curveDest.load());
    const bool bip = bipolar.load();
    const int cc = curveCC.load();

    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / juce::jmax (1.0, bpm))), 0);
    int last = -1;
    for (int k = 0; k < cycle; ++k)
    {
        const double start = stepTime (d, k, amount);
        const auto n = noteAt (d, k, gate.load(), amount, transpose.load(), 1.0f);
        if (n.pitch >= 0)
        {
            const double end = juce::jmin (total, start + n.lengthBeats + (n.legato ? 0.01 : 0.0));
            seq.addEvent (juce::MidiMessage::noteOn (ch, n.pitch, (juce::uint8) n.velocity), start * ppq);
            seq.addEvent (juce::MidiMessage::noteOff (ch, n.pitch), end * ppq);
        }
        if (dest == CurveDest::Off) continue;
        const int v = curveOut (d, k, bip);
        if (v != last)
            seq.addEvent (curveMessage (dest, ch, cc, v, bip), start * ppq);
        last = v;
        const int next = curveOut (d, k + 1, bip);
        if (curveSmooth.load() && next != v && k + 1 < cycle)
        {
            const double span = stepTime (d, k + 1, amount) - start;
            const int points = juce::jlimit (1, 24, std::abs (next - v));
            for (int i = 1; i < points; ++i)
            {
                const double f = (double) i / points;
                seq.addEvent (curveMessage (dest, ch, cc, juce::roundToInt (v + (next - v) * f), bip), (start + span * f) * ppq);
            }
        }
    }
    seq.addEvent (juce::MidiMessage::endOfTrack(), total * ppq);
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
// State
void MonoSequencer::saveState (juce::XmlElement& e) const
{
    Device::saveState (e);
    e.setAttribute ("selected", selectedPattern.load());
    e.setAttribute ("muted", muted.load());
    e.setAttribute ("gate", (double) gate.load());
    e.setAttribute ("shuffleAmount", (double) shuffleAmount.load());
    e.setAttribute ("transpose", transpose.load());
    e.setAttribute ("key", key.load());
    e.setAttribute ("scale", scale.load());
    e.setAttribute ("viewOctave", viewOctave.load());
    e.setAttribute ("curveDest", curveDest.load());
    e.setAttribute ("curveCC", curveCC.load());
    e.setAttribute ("bipolar", bipolar.load());
    e.setAttribute ("curveSmooth", curveSmooth.load());

    for (int p = 0; p < kPatterns; ++p)
    {
        const auto d = snapshot (p);
        auto* pe = e.createNewChildElement ("Pattern");
        pe->setAttribute ("length", d.length);
        pe->setAttribute ("resolution", d.resolution);
        pe->setAttribute ("direction", d.direction);
        pe->setAttribute ("shuffle", d.shuffle);

        // Two hex digits per step; curve "ff" = empty; ties as 0/1.
        juce::String notes, gates, ties, curve;
        for (int i = 0; i < kMaxSteps; ++i)
        {
            notes << hex2 (d.note[i]);
            gates << hex2 (d.gate[i]);
            ties  << (d.tie[i] ? "1" : "0");
            curve << (d.curve[i] < 0 ? juce::String ("ff") : hex2 (d.curve[i]));
        }
        pe->setAttribute ("notes", notes);
        pe->setAttribute ("gates", gates);
        pe->setAttribute ("ties", ties);
        pe->setAttribute ("curve", curve);
    }
}

void MonoSequencer::loadState (const juce::XmlElement& e)
{
    Device::loadState (e);
    selectedPattern = juce::jlimit (0, kPatterns - 1, e.getIntAttribute ("selected", 0));
    muted         = e.getBoolAttribute ("muted", false);
    gate          = (float) juce::jlimit (0.05, 0.95, e.getDoubleAttribute ("gate", 0.5));
    shuffleAmount = (float) juce::jlimit (0.0, 1.0, e.getDoubleAttribute ("shuffleAmount", 0.5));
    transpose     = juce::jlimit (-24, 24, e.getIntAttribute ("transpose", 0));
    key           = juce::jlimit (0, 11, e.getIntAttribute ("key", 0));
    scale         = juce::jlimit (0, kNumScales - 1, e.getIntAttribute ("scale", 0));
    viewOctave    = juce::jlimit (0, kOctaves - 1, e.getIntAttribute ("viewOctave", 2));
    curveDest     = juce::jlimit (0, kNumCurveDests - 1, e.getIntAttribute ("curveDest", (int) CurveDest::CC));
    curveCC       = juce::jlimit (0, 119, e.getIntAttribute ("curveCC", 74));
    bipolar       = e.getBoolAttribute ("bipolar", false);
    curveSmooth   = e.getBoolAttribute ("curveSmooth", false);

    auto readHex = [] (const juce::String& s, int i, int fallback)
    {
        return i * 2 + 1 < s.length() ? s.substring (i * 2, i * 2 + 2).getHexValue32() : fallback;
    };

    int p = 0;
    for (auto* pe : e.getChildWithTagNameIterator ("Pattern"))
    {
        if (p >= kPatterns) break;
        PatternData d;
        d.length     = pe->getIntAttribute ("length", 16);
        d.resolution = pe->getIntAttribute ("resolution", kDefaultResolution);
        d.direction  = pe->getIntAttribute ("direction", 0);
        d.shuffle    = pe->getBoolAttribute ("shuffle", false);
        const auto notes = pe->getStringAttribute ("notes");
        const auto gates = pe->getStringAttribute ("gates");
        const auto ties  = pe->getStringAttribute ("ties");
        const auto curve = pe->getStringAttribute ("curve");
        for (int i = 0; i < kMaxSteps; ++i)
        {
            d.note[i] = readHex (notes, i, kDefaultNote);
            d.gate[i] = readHex (gates, i, 0);
            d.tie[i]  = i < ties.length() && ties[i] == '1';
            const int c = readHex (curve, i, 0xff);
            d.curve[i] = c > 127 ? kEmpty : c;
        }
        restore (p, d);
        ++p;
    }
}
} // namespace sp
