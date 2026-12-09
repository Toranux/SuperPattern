#include "MelodySequencer.h"

namespace sp
{
using namespace melody;

namespace
{
long long wrap (long long v, long long m) { return m <= 0 ? 0 : ((v % m) + m) % m; }

int stepsPerBar (const PatternData& d) { return kStepsPerBar[juce::jlimit (0, kNumResolutions - 1, d.resolution)]; }
int ringOf (const PatternData& d)      { return d.ring == 32 ? 32 : 16; }
int hitsOf (const PatternData& d)      { return juce::jlimit (0, ringOf (d), d.hits); }

/** Rhythm and loop run side by side; together they repeat every `cycle` steps. */
int cycleOf (const PatternData& d) { return juce::jmax (MelodySequencer::loopSteps (d), ringOf (d)); }

void fill (const Pattern& src, PatternData& d)
{
    d.bars       = src.bars.load();
    d.resolution = src.resolution.load();
    d.ring       = src.ring.load();
    d.hits       = src.hits.load();
    d.rotate     = src.rotate.load();
    d.ties       = src.ties.load();
    d.tieRotate  = src.tieRotate.load();
    d.arpNotes   = src.arpNotes.load();
    d.arpMode    = src.arpMode.load();
    d.harmony    = src.harmony.load();
    for (int i = 0; i < kMaxBars; ++i) d.chords[i] = src.chords[(size_t) i].load();
    for (int i = 0; i < kMaxLoop; ++i) d.contour[i] = src.contour[(size_t) i].load();
}

// Common progressions as scale degrees (they work in every mode).
const int kProgressions[][4] = {
    { 0, 4, 5, 3 }, { 5, 3, 0, 4 }, { 0, 5, 3, 4 }, { 1, 4, 0, 0 }, { 0, 3, 4, 3 },
    { 0, 6, 5, 6 }, { 0, 3, 0, 4 }, { 0, 2, 3, 4 }, { 3, 4, 0, 0 }, { 0, 3, 5, 4 } };
constexpr int kNumProgressions = (int) (sizeof (kProgressions) / sizeof (kProgressions[0]));
} // namespace

MelodySequencer::MelodySequencer() : Device (typeID)
{
    channel = 1;
    for (int p = 0; p < kPatterns; ++p)
    {
        juce::Random rng (7919 * (p + 1));
        PatternData d;
        restore (p, d);
        newHarmony (p, rng);
        newMelody (p, rng);
    }
}

Tonality MelodySequencer::tonality() const
{
    Tonality t;
    t.key  = juce::jlimit (0, 11, key.load());
    t.mode = juce::jlimit (0, kAtonal, mode.load());
    t.lowNote = juce::jlimit (0, 127 - kRangeOct * 12, (octave.load() + 2) * 12 + t.key);
    return t;
}

//==============================================================================
int MelodySequencer::loopSteps (const PatternData& d)
{
    return juce::jlimit (1, kMaxLoop, juce::jlimit (1, kMaxBars, d.bars) * stepsPerBar (d));
}

bool MelodySequencer::isHit (const PatternData& d, long long step)
{
    const int r = ringOf (d), n = hitsOf (d);
    if (n == 0) return false;
    const auto i = wrap (step - d.rotate, r);
    return (i * n) % r < n;
}

bool MelodySequencer::isTie (const PatternData& d, long long step)
{
    // Ties have their own ring, independent of the rhythm (there can be more ties than notes).
    const int r = ringOf (d);
    const int t = juce::jlimit (0, r, d.ties);
    if (t == 0) return false;
    const auto i = wrap (step - d.tieRotate, r);
    return (i * t) % r >= r - t;    // spread evenly, the first step of the ring stays free
}

bool MelodySequencer::isTieStep (const PatternData& d, long long step)
{
    return isTie (d, step) && ! isHit (d, step);    // the rhythm wins: a hit always plays a new note
}

int MelodySequencer::eventIndex (const PatternData& d, int ringStep)
{
    int count = 0;
    for (int j = 0; j < ringStep; ++j)
        if (isHit (d, j) || isTie (d, j)) ++count;
    return count;
}

// Walks back from `step` through tie steps to the rhythm note that started the sound.
// prev = pitch sounding right before `step`, base = pitch of that rhythm note.
static bool walkBack (const PatternData& d, const Tonality& t, long long step, int& prev, int& base)
{
    prev = -2;
    for (long long j = step - 1; j >= step - cycleOf (d); --j)
    {
        const bool hit = MelodySequencer::isHit (d, j);
        if (! hit && ! MelodySequencer::isTie (d, j)) continue;
        const int p = MelodySequencer::pitchAt (d, t, j);
        if (p < 0) return false;                 // a rest ended the note
        if (prev == -2) prev = p;
        if (hit) { base = p; return true; }
    }
    return false;                                // ties without any rhythm note never sound
}

int MelodySequencer::soundingBefore (const PatternData& d, const Tonality& t, long long step)
{
    int prev = -1, base = -1;
    return walkBack (d, t, step, prev, base) ? prev : -1;
}

MelodySequencer::Bend MelodySequencer::bendAt (const PatternData& d, const Tonality& t, long long step)
{
    Bend b;
    if (! isTieStep (d, step)) return b;
    const int target = pitchAt (d, t, step);
    int prev = -1, base = -1;
    if (target < 0 || ! walkBack (d, t, step, prev, base)) return b;

    const int r = ringOf (d);
    long long next = step + 1;
    while (! isHit (d, next) && ! isTie (d, next) && next - step < r) ++next;

    b.valid = true;
    b.base = base;
    b.from = prev - base;
    b.to = target - base;
    b.nextEventSteps = (int) (next - step);
    return b;
}

int MelodySequencer::bendValue (double semitones, int range)
{
    const double v = 8192.0 + semitones / juce::jmax (1, range) * 8192.0;
    return juce::jlimit (0, 16383, juce::roundToInt (v));
}

int MelodySequencer::numPositions (const Tonality& t)
{
    return t.mode >= kAtonal ? kRangeOct * 12 + 1 : kRangeOct * 7 + 1;
}

int MelodySequencer::pitchOfPosition (const Tonality& t, int pos)
{
    if (t.mode >= kAtonal)
        return juce::jlimit (0, 127, t.lowNote + pos);
    return juce::jlimit (0, 127, t.lowNote + 12 * (pos / 7) + kModeSteps[t.mode][pos % 7]);
}

bool MelodySequencer::isChordTone (const Tonality& t, int degree, int pos)
{
    if (t.mode >= kAtonal) return true;
    const auto rel = wrap (pos % 7 - degree, 7);
    return rel == 0 || rel == 2 || rel == 4;
}

int MelodySequencer::positionFor (const PatternData& d, const Tonality& t, long long step)
{
    const int len = loopSteps (d);
    const auto k = wrap (step, len);
    const float v = d.contour[k];
    if (v < 0.0f) return -1;

    const int positions = numPositions (t);
    const int raw = juce::jlimit (0, positions - 1, juce::roundToInt (v * (float) (positions - 1)));
    const int spb = stepsPerBar (d);
    const auto harmony = (Harmony) juce::jlimit (0, kNumHarmony - 1, d.harmony);
    const bool onBeat = k % juce::jmax (1, spb / 4) == 0;

    if (harmony == Harmony::Scale || (harmony == Harmony::Beats && ! onBeat))
        return raw;

    const int degree = d.chords[(k / spb) % juce::jlimit (1, kMaxBars, d.bars)];
    for (int dist = 0; dist < positions; ++dist)
    {
        if (raw - dist >= 0 && isChordTone (t, degree, raw - dist)) return raw - dist;
        if (raw + dist < positions && isChordTone (t, degree, raw + dist)) return raw + dist;
    }
    return raw;
}

int MelodySequencer::pitchAt (const PatternData& d, const Tonality& t, long long step)
{
    const int base = positionFor (d, t, step);
    if (base < 0) return -1;

    const int notes = juce::jlimit (1, kMaxArp, d.arpNotes);
    if (notes == 1)
        return pitchOfPosition (t, base);

    // Automatic arpeggio: the contour picks the lowest note, the chord of the bar adds the rest.
    const int spb = stepsPerBar (d);
    const int degree = d.chords[(wrap (step, loopSteps (d)) / spb) % juce::jlimit (1, kMaxBars, d.bars)];
    const int positions = numPositions (t);
    // Atonal has no chords: stack major thirds instead.
    auto usable = [&] (int p) { return t.mode >= kAtonal ? wrap (p - base, 4) == 0 : isChordTone (t, degree, p); };
    int stack[kMaxArp];
    int count = 0;
    for (int p = base; p < positions && count < notes; ++p)
        if (p == base || usable (p))
            stack[count++] = p;
    for (int p = base - 1; p >= 0 && count < notes; --p)      // ran out at the top: continue below
    {
        if (! usable (p)) continue;
        for (int i = count; i > 0; --i) stack[i] = stack[i - 1];
        stack[0] = p;
        ++count;
    }

    // Which note of the arpeggio: count the notes and ties since the start of the cycle,
    // so a tie bends to the next note of the arpeggio.
    const int r = ringOf (d);
    const auto kk = wrap (step, cycleOf (d));
    const auto a = (kk / r) * eventIndex (d, r) + eventIndex (d, (int) (kk % r));
    int idx = 0;
    switch ((Arp) juce::jlimit (0, kNumArp - 1, d.arpMode))
    {
        case Arp::Up:     idx = (int) (a % count); break;
        case Arp::Down:   idx = count - 1 - (int) (a % count); break;
        case Arp::UpDown:
        {
            const int period = juce::jmax (1, 2 * count - 2);
            const int ph = (int) (a % period);
            idx = ph < count ? ph : period - ph;
            break;
        }
        case Arp::Random:
        {
            auto h = (juce::uint32) (kk * 2654435761u + 12345u);
            h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
            idx = (int) (h % (juce::uint32) count);
            break;
        }
    }
    return pitchOfPosition (t, stack[juce::jlimit (0, count - 1, idx)]);
}

MelodySequencer::Note MelodySequencer::noteAt (const PatternData& d, const Tonality& t, long long step,
                                               float gate, int vel, int accent)
{
    // Only rhythm steps start notes. The note is held through the tie steps that follow
    // (they bend its pitch, see bendAt) and ends `gate` of the way to the next rhythm step.
    Note note;
    if (! isHit (d, step)) return note;
    const int pitch = pitchAt (d, t, step);
    if (pitch < 0) return note;

    gate = juce::jlimit (0.05f, 0.95f, gate);
    const int r = ringOf (d);
    const int cycle = cycleOf (d);
    double length = 0;
    long long from = step;
    while (length < cycle)
    {
        long long next = from + 1;
        while (! isHit (d, next) && ! isTie (d, next) && next - from <= r) ++next;
        const double dist = (double) (next - from);
        if (isTieStep (d, next))
        {
            length += dist;
            if (pitchAt (d, t, next) < 0) break;     // held up to a rest, then ends
            from = next;
            continue;
        }
        length += dist * gate;
        break;
    }

    const int spb = stepsPerBar (d);
    const bool onBeat = wrap (step, loopSteps (d)) % juce::jmax (1, spb / 4) == 0;
    note.pitch = pitch;
    note.velocity = juce::jlimit (1, 127, vel + (onBeat ? accent : 0));
    note.lengthSteps = juce::jmin (length, (double) cycle);
    return note;
}

juce::String MelodySequencer::chordName (const Tonality& t, int degree)
{
    if (t.mode >= kAtonal) return "-";
    const auto* s = kModeSteps[t.mode];
    degree = (int) wrap (degree, 7);
    const int third = (int) wrap (s[(degree + 2) % 7] - s[degree], 12);
    const int fifth = (int) wrap (s[(degree + 4) % 7] - s[degree], 12);
    const char* quality = third == 4 && fifth == 8 ? "+" : third == 4 ? "" : fifth == 6 ? "dim" : "m";
    return juce::MidiMessage::getMidiNoteName (t.key + s[degree], true, false, 3) + quality;
}

juce::String MelodySequencer::romanName (const Tonality& t, int degree)
{
    static const char* roman[7] = { "I", "II", "III", "IV", "V", "VI", "VII" };
    degree = (int) wrap (degree, 7);
    if (t.mode >= kAtonal) return roman[degree];
    const auto* s = kModeSteps[t.mode];
    const int third = (int) wrap (s[(degree + 2) % 7] - s[degree], 12);
    const int fifth = (int) wrap (s[(degree + 4) % 7] - s[degree], 12);
    juce::String r (roman[degree]);
    if (third == 3) r = r.toLowerCase();
    if (fifth == 6) r << juce::String::fromUTF8 ("\xc2\xb0");
    if (fifth == 8) r << "+";
    return r;
}

//==============================================================================
Tonality MelodySequencer::playingTonality() const
{
    Tonality t;
    t.key  = juce::jlimit (0, 11, juce::roundToInt (automated (pKey, (float) key.load())));
    t.mode = juce::jlimit (0, kAtonal, mode.load());
    t.lowNote = juce::jlimit (0, 127 - kRangeOct * 12,
                              (juce::roundToInt (automated (pOctave, (float) octave.load())) + 2) * 12 + t.key);
    return t;
}

void MelodySequencer::generate (int patternIndex, double fromPpq, double toPpq, double originPpq,
                                const Block& b, juce::MidiBuffer& out)
{
    auto& d = renderCache;
    fill (patterns[(size_t) patternIndex], d);
    const auto ton = playingTonality();
    const int len = loopSteps (d);
    const double stepLen = 4.0 / stepsPerBar (d);
    const float sw = automated (pSwing, swing.load());
    const float gateNow = automated (pGate, gate.load());
    const int velNow = juce::jlimit (1, 127, juce::roundToInt (automated (pVelocity, (float) velocity.load())));
    const int accentNow = juce::jlimit (0, 127, juce::roundToInt (automated (pAccent, (float) accent.load())));
    const float glideNow = automated (pGlide, glide.load());
    const bool mute = automated (pMute, muted.load() ? 1.0f : 0.0f) >= 0.5f;
    const int ch = juce::jlimit (1, 16, channel.load());
    const double from = fromPpq - originPpq, to = toPpq - originPpq;   // pattern time: step 0 at originPpq

    for (long long k = (long long) std::floor (from / stepLen) - 1;; ++k)
    {
        if ((double) k * stepLen >= to)
            break;

        double local = (double) k * stepLen;
        if ((k & 1) != 0) local += stepLen * 0.5 * (double) sw;
        if (local < from || local >= to)
            continue;
        const double t = originPpq + local;

        currentStep = (int) wrap (k, len);
        currentRing = (int) wrap (k, ringOf (d));
        if (mute)
            continue;

        const int offset = b.offsetFor (t);
        const auto n = noteAt (d, ton, k, gateNow, velNow, accentNow);
        if (n.pitch >= 0)
        {
            if (bendActive)
            {
                out.addEvent (juce::MidiMessage::pitchWheel (ch, 8192), offset);   // back to normal pitch
                bendActive = false;
            }
            const auto lengthSamples = juce::jmax ((juce::int64) 1, (juce::int64) (n.lengthSteps * stepLen * b.samplesPerQuarter));
            out.addEvent (juce::MidiMessage::noteOn (ch, n.pitch, (juce::uint8) n.velocity), offset);
            schedule (b.sampleCounter + offset + lengthSamples, juce::MidiMessage::noteOff (ch, n.pitch));
            lastNote = n.pitch;
            continue;
        }

        // Tie: slide the held note to the new pitch with pitch bend.
        const auto bend = bendAt (d, ton, k);
        if (! bend.valid || bend.from == bend.to)
            continue;
        const int range = juce::jlimit (1, 48, bendRange.load());
        const double glideSteps = juce::jmin ((double) glideNow, bend.nextEventSteps * 0.9);
        const auto glideSamples = (juce::int64) (glideSteps * stepLen * b.samplesPerQuarter);
        const int points = glideSamples <= 0 ? 1 : juce::jlimit (1, 32, (int) ((double) glideSamples / (sampleRate * 0.005)) + 1);
        const auto start = b.sampleCounter + offset;
        for (int i = 1; i <= points; ++i)
        {
            const double f = (double) i / points;
            const double semis = bend.from + (bend.to - bend.from) * f;
            schedule (start + (juce::int64) ((double) glideSamples * f),
                      juce::MidiMessage::pitchWheel (ch, bendValue (semis, range)));
        }
        bendActive = true;
        lastNote = bend.base + bend.to;
    }
}

void MelodySequencer::render (const Block& b, juce::MidiBuffer& out)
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
double MelodySequencer::patternBeats (int p) const
{
    auto& pat = patterns[(size_t) juce::jlimit (0, kPatterns - 1, p)];
    return 4.0 * juce::jlimit (1, kMaxBars, pat.bars.load());   // a bar is always four beats here
}

void MelodySequencer::followTimeline (int p)
{
    pendingPattern = -1;
    selectedPattern = juce::jlimit (0, kPatterns - 1, p);
}

void MelodySequencer::renderPattern (int p, double fromPpq, double toPpq, double originPpq, const Block& b, juce::MidiBuffer& out)
{
    generate (juce::jlimit (0, kPatterns - 1, p), fromPpq, toPpq, originPpq, b, out);
}

const std::vector<timeline::Param>& MelodySequencer::getParams() const
{
    using timeline::Param;
    static const std::vector<Param> params {
        timeline::volumeParam(),
        Param { "gate",     "Gate",     0.05f, 0.95f, 0.01f, 100.0f, "%", false, {} },
        Param { "velocity", "Velocity", 1.0f, 127.0f, 1.0f,    1.0f, {},  false, {} },
        Param { "accent",   "Accent",   0.0f,  60.0f, 1.0f,    1.0f, {},  false, {} },
        Param { "swing",    "Swing",    0.0f,   1.0f, 0.01f, 100.0f, "%", false, {} },
        Param { "glide",    "Glide",    0.0f,   2.0f, 0.05f, 100.0f, "%", false, {} },
        Param { "key",      "Key",      0.0f,  11.0f, 1.0f,    1.0f, {},  false,
                juce::StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" } },
        Param { "octave",   "Octave",  -1.0f,   5.0f, 1.0f,    1.0f, {},  false, {} },
        Param { "mute",     "Mute",     0.0f,   1.0f, 1.0f,    1.0f, {},  true, {} } };
    return params;
}

void MelodySequencer::stopped (juce::MidiBuffer& out)
{
    Device::stopped (out);
    if (bendActive)
        out.addEvent (juce::MidiMessage::pitchWheel (juce::jlimit (1, 16, channel.load()), 8192), 0);
    bendActive = false;
    currentStep = -1;
    currentRing = -1;
    lastNote = -1;
    const int pp = pendingPattern.exchange (-1);
    if (pp >= 0) selectedPattern = pp;
}

//==============================================================================
void MelodySequencer::requestPattern (int index)
{
    index = juce::jlimit (0, kPatterns - 1, index);
    if (isPlaying.load()) pendingPattern = index;
    else                  selectedPattern = index;
}

PatternData MelodySequencer::snapshot (int p) const
{
    PatternData d;
    fill (patterns[(size_t) p], d);
    return d;
}

void MelodySequencer::restore (int p, const PatternData& d)
{
    auto& dst = patterns[(size_t) p];
    int bars = 1;
    for (int b : kBarChoices) if (d.bars >= b) bars = b;    // 1, 2, 4 or 8
    dst.bars       = bars;
    dst.resolution = juce::jlimit (0, kNumResolutions - 1, d.resolution);
    dst.ring       = d.ring == 32 ? 32 : 16;
    dst.hits       = juce::jlimit (0, 32, d.hits);
    dst.rotate     = juce::jlimit (0, 31, d.rotate);
    dst.ties       = juce::jlimit (0, 32, d.ties);
    dst.tieRotate  = juce::jlimit (0, 31, d.tieRotate);
    dst.arpNotes   = juce::jlimit (1, kMaxArp, d.arpNotes);
    dst.arpMode    = juce::jlimit (0, kNumArp - 1, d.arpMode);
    dst.harmony    = juce::jlimit (0, kNumHarmony - 1, d.harmony);
    for (int i = 0; i < kMaxBars; ++i) dst.chords[(size_t) i] = juce::jlimit (0, 6, d.chords[i]);
    for (int i = 0; i < kMaxLoop; ++i) dst.contour[(size_t) i] = d.contour[i] < 0.0f ? kRest : juce::jlimit (0.0f, 1.0f, d.contour[i]);
}

void MelodySequencer::makeProgression (int* chords, int bars, juce::Random& rng)
{
    const auto* a = kProgressions[rng.nextInt (kNumProgressions)];
    const auto* b = kProgressions[rng.nextInt (kNumProgressions)];
    for (int i = 0; i < kMaxBars; ++i)
        chords[i] = i < 4 ? a[i] : b[i - 4];
    if (bars == 2)                        // two bars: a short call and answer
        chords[1] = rng.nextBool() ? 4 : 3;
    chords[7] = 4;                        // the eighth bar leads back to the start
}

void MelodySequencer::newHarmony (int p, juce::Random& rng)
{
    auto d = snapshot (p);
    makeProgression (d.chords, d.bars, rng);
    restore (p, d);
}

void MelodySequencer::newMelody (int p, juce::Random& rng)
{
    // A motif of up to two bars, repeated with small changes over the loop.
    auto d = snapshot (p);
    const int len = loopSteps (d);
    const int motif = juce::jmin (len, 2 * stepsPerBar (d));
    const int unit = juce::jmax (1, stepsPerBar (d) / 16);    // holds scale with the resolution
    static const int holds[] = { 1, 2, 2, 3, 4, 4, 6, 8 };

    float v = 0.3f + rng.nextFloat() * 0.35f;
    for (int i = 0; i < motif;)
    {
        const int hold = holds[rng.nextInt (8)] * unit;
        const bool rest = i > 0 && rng.nextFloat() < 0.07f;
        for (int k = 0; k < hold && i < motif; ++k, ++i)
            d.contour[i] = rest ? kRest : v;
        v = juce::jlimit (0.08f, 0.92f, v + (rng.nextFloat() - 0.5f) * 0.36f);
    }
    for (int i = motif; i < kMaxLoop; ++i)
    {
        const float src = d.contour[i % motif];
        const bool vary = (i / motif) % 2 == 1 && (i % motif) >= motif / 2;   // answer phrase
        d.contour[i] = src < 0.0f ? kRest : vary ? juce::jlimit (0.0f, 1.0f, src + 0.12f) : src;
    }
    restore (p, d);
}

void MelodySequencer::clearMelody (int p)
{
    auto d = snapshot (p);
    for (auto& c : d.contour) c = kRest;
    restore (p, d);
}

void MelodySequencer::shiftPattern (int p, int direction)
{
    auto d = snapshot (p);
    const int len = loopSteps (d);
    PatternData out = d;
    for (int i = 0; i < len; ++i)
        out.contour[wrap (i + direction, len)] = d.contour[i];
    out.rotate = (int) wrap (d.rotate + direction, ringOf (d));
    restore (p, out);
}

juce::File MelodySequencer::writeMidiFile (int p, double bpm, const juce::File& file) const
{
    constexpr int ppq = 960;
    const auto d = snapshot (p);
    const auto ton = tonality();
    const double stepLen = 4.0 / stepsPerBar (d);
    const int cycle = cycleOf (d);
    const int ch = channel.load();
    const float sw = swing.load();

    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / bpm)), 0);
    const int range = juce::jlimit (1, 48, bendRange.load());
    bool bent = false;
    for (int k = 0; k < cycle; ++k)
    {
        const double start = k * stepLen + ((k & 1) != 0 ? stepLen * 0.5 * sw : 0.0);
        const auto n = noteAt (d, ton, k, gate.load(), velocity.load(), accent.load());
        if (n.pitch >= 0)
        {
            if (bent) seq.addEvent (juce::MidiMessage::pitchWheel (ch, 8192), start * ppq);
            bent = false;
            seq.addEvent (juce::MidiMessage::noteOn (ch, n.pitch, (juce::uint8) n.velocity), start * ppq);
            seq.addEvent (juce::MidiMessage::noteOff (ch, n.pitch), (start + n.lengthSteps * stepLen) * ppq);
            continue;
        }
        const auto bend = bendAt (d, ton, k);
        if (! bend.valid || bend.from == bend.to) continue;
        const double glideBeats = juce::jmin ((double) glide.load(), bend.nextEventSteps * 0.9) * stepLen;
        const int points = glideBeats <= 0 ? 1 : 16;
        for (int i = 1; i <= points; ++i)
        {
            const double f = (double) i / points;
            seq.addEvent (juce::MidiMessage::pitchWheel (ch, bendValue (bend.from + (bend.to - bend.from) * f, range)),
                          (start + glideBeats * f) * ppq);
        }
        bent = true;
    }
    if (bent) seq.addEvent (juce::MidiMessage::pitchWheel (ch, 8192), cycle * stepLen * ppq - 1);
    seq.addEvent (juce::MidiMessage::endOfTrack(), cycle * stepLen * ppq);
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
void MelodySequencer::saveState (juce::XmlElement& e) const
{
    Device::saveState (e);
    e.setAttribute ("selected", selectedPattern.load());
    e.setAttribute ("muted", muted.load());
    e.setAttribute ("key", key.load());
    e.setAttribute ("mode", mode.load());
    e.setAttribute ("octave", octave.load());
    e.setAttribute ("gate", (double) gate.load());
    e.setAttribute ("velocity", velocity.load());
    e.setAttribute ("accent", accent.load());
    e.setAttribute ("swing", (double) swing.load());
    e.setAttribute ("bendRange", bendRange.load());
    e.setAttribute ("glide", (double) glide.load());

    for (int p = 0; p < kPatterns; ++p)
    {
        const auto d = snapshot (p);
        auto* pe = e.createNewChildElement ("Pattern");
        pe->setAttribute ("bars", d.bars);
        pe->setAttribute ("resolution", d.resolution);
        pe->setAttribute ("ring", d.ring);
        pe->setAttribute ("hits", d.hits);
        pe->setAttribute ("rotate", d.rotate);
        pe->setAttribute ("ties", d.ties);
        pe->setAttribute ("tieRotate", d.tieRotate);
        pe->setAttribute ("arpNotes", d.arpNotes);
        pe->setAttribute ("arpMode", d.arpMode);
        pe->setAttribute ("harmony", d.harmony);

        juce::String chords, contour;
        for (int i = 0; i < kMaxBars; ++i)
            chords << juce::String (d.chords[i]);
        for (int i = 0; i < kMaxLoop; ++i)   // two hex digits per step: 00-fa, "ff" = rest
            contour << (d.contour[i] < 0.0f ? juce::String ("ff")
                                            : juce::String::toHexString (juce::roundToInt (d.contour[i] * 250.0f)).paddedLeft ('0', 2));
        pe->setAttribute ("chords", chords);
        pe->setAttribute ("contour", contour);
    }
}

void MelodySequencer::loadState (const juce::XmlElement& e)
{
    Device::loadState (e);
    selectedPattern = juce::jlimit (0, kPatterns - 1, e.getIntAttribute ("selected", 0));
    muted    = e.getBoolAttribute ("muted", false);
    key      = juce::jlimit (0, 11, e.getIntAttribute ("key", 0));
    mode     = juce::jlimit (0, kAtonal, e.getIntAttribute ("mode", 0));
    octave   = juce::jlimit (-1, 6, e.getIntAttribute ("octave", 2));
    gate     = (float) e.getDoubleAttribute ("gate", 0.8);
    velocity = juce::jlimit (1, 127, e.getIntAttribute ("velocity", 100));
    accent   = juce::jlimit (0, 127, e.getIntAttribute ("accent", 20));
    swing    = (float) e.getDoubleAttribute ("swing", 0.0);
    bendRange = juce::jlimit (1, 48, e.getIntAttribute ("bendRange", 12));
    glide    = (float) juce::jlimit (0.0, 4.0, e.getDoubleAttribute ("glide", 0.5));

    int p = 0;
    for (auto* pe : e.getChildWithTagNameIterator ("Pattern"))
    {
        if (p >= kPatterns) break;
        PatternData d = snapshot (p);
        d.bars       = pe->getIntAttribute ("bars", d.bars);
        d.resolution = pe->getIntAttribute ("resolution", d.resolution);
        d.ring       = pe->getIntAttribute ("ring", d.ring);
        d.hits       = pe->getIntAttribute ("hits", d.hits);
        d.rotate     = pe->getIntAttribute ("rotate", d.rotate);
        d.ties       = pe->getIntAttribute ("ties", d.ties);
        d.tieRotate  = pe->getIntAttribute ("tieRotate", d.tieRotate);
        d.arpNotes   = pe->getIntAttribute ("arpNotes", d.arpNotes);
        d.arpMode    = pe->getIntAttribute ("arpMode", d.arpMode);
        d.harmony    = pe->getIntAttribute ("harmony", d.harmony);

        const auto chords = pe->getStringAttribute ("chords");
        for (int i = 0; i < kMaxBars && i < chords.length(); ++i)
            d.chords[i] = juce::jlimit (0, 6, (int) (chords[i] - '0'));
        const auto contour = pe->getStringAttribute ("contour");
        for (int i = 0; i < kMaxLoop && i * 2 + 1 < contour.length(); ++i)
        {
            const int v = contour.substring (i * 2, i * 2 + 2).getHexValue32();
            d.contour[i] = v > 250 ? kRest : (float) v / 250.0f;
        }
        restore (p, d);
        ++p;
    }
}
} // namespace sp
