#include "ChordSequencer.h"
#include "MelodySequencer.h"   // modes, progressions and roman numerals

namespace sp
{
using namespace chord;

//==============================================================================
// Styles. Strokes: D down strum, U up strum (top strings / right hand), X muted chuck or stab,
// M palm mute (low strings / bass), R rasgueado (four fast strums), > rolled up, < rolled down,
// B bass, F alternate bass (the fifth), O bass an octave up, T upper part only, P pinch (bass + top),
// 1-9 one note of the chord from the bottom, - hold, . rest. Small letters are soft.
const Style chord::kStyles[] = {
    // Guitar: strumming
    { "g-down",   "Downstrokes",       0, 0, "DdDdDdDd",          0, false, "Down strums on every 8th, accents on the beat (rock, punk)" },
    { "g-up",     "Upstrokes",         0, 0, ".U.U.U.U",          0, false, "Up strums on the off-beats only (reggae, ska skank)" },
    { "g-du",     "Down-up 8ths",      0, 0, "DuDuDuDu",          0, false, "Down on the beat, up in between" },
    { "g-folk",   "Folk D-DU-UDU",     0, 0, "D-Du-uDu",          0, false, "The classic campfire strum: down, down-up, up-down-up" },
    { "g-pop",    "Pop 16ths",         0, 2, "D-du-udUD-du-udu",  2, false, "A busy 16th strum with ghost strokes" },
    { "g-ballad", "Ballad",            0, 0, "D---D-Du",          0, true,  "Few strums, let ring" },
    // Guitar: arpeggios
    { "g-asc",    "Ascending",         0, 1, "123456123456",      1, true,  "Broken chord, low string to high, three notes per beat" },
    { "g-desc",   "Descending",        0, 1, "654321654321",      1, true,  "Broken chord, high string to low" },
    { "g-travis", "Travis picking",    0, 1, "B5F6B4F5",          0, true,  "Thumb alternates the bass, fingers pick in between" },
    { "g-pima",   "Fingerpicking",     0, 1, "B456F456",          0, true,  "Thumb, index, middle, ring (p-i-m-a)" },
    { "g-pinch",  "Pinch",             0, 1, "P5F4P6F4",          0, true,  "Bass and top string together, then picking" },
    // Guitar: percussive and muted
    { "g-palm",   "Palm muting",       0, 2, "MmMmMmMm",          0, false, "Short muted low strings (rock, metal chug)" },
    { "g-chuck",  "Chucking",          0, 2, "D-duX-duD-duX-du",  2, false, "Strum with a muted slap on 2 and 4" },
    { "g-rasg",   "Rasgueado",         0, 2, "R-duR-Du",          0, false, "Flamenco: four fingers fan out in a fast roll" },
    { "g-funk",   "Funk scratch",      0, 2, "DxuxXxdxDxuxXxDu",  2, false, "16th scratches with a few open chords" },
    // Guitar: pulgar (thumb)
    { "g-thumb",  "Thumb + chord",     0, 3, "B.T.F.T.",          0, false, "Thumb bass on the beat, a pinch of the chord after it" },
    { "g-pulgar", "Pulgar melody",     0, 3, "B23TF32T",          0, true,  "Thumb plays a line on the bass strings (flamenco pulgar)" },
    { "g-boom",   "Thumb + strum",     0, 3, "B-DuF-Du",          0, false, "Bass note, then a strum (country boom-chicka)" },
    // Piano: block chords
    { "p-block",  "Solid block",       1, 0, "D---D---",          0, false, "All notes at once, two chords per bar" },
    { "p-rollup", "Rolled up",         1, 0, ">--->---",          0, true,  "Harp roll from the bottom note to the top" },
    { "p-rolldn", "Rolled down",       1, 0, "<---<---",          0, true,  "Harp roll from the top note down" },
    { "p-pulse",  "Quarter pulse",     1, 0, "D-d-D-d-",          0, false, "A chord on every beat" },
    { "p-pump",   "Eighth pumping",    1, 0, "DdDdDdDd",          0, false, "Steady 8th chords (pop / rock piano)" },
    // Piano: arpeggios
    { "p-asc",    "Ascending",         1, 1, "1234123412341234",  2, true,  "Low to high, one note at a time" },
    { "p-desc",   "Descending",        1, 1, "5432543254325432",  2, true,  "High to low, one note at a time" },
    { "p-sweep",  "Cross-hand sweep",  1, 1, "1234567898765432",  2, true,  "Up and down over several octaves" },
    { "p-alberti","Alberti bass",      1, 1, "2434243424342434",  2, false, "Bottom, top, middle, top (classical)" },
    // Piano: bass + chord
    { "p-oompah", "Oom-pah / stride",  1, 2, "B.T.F.T.",          0, false, "Bass on 1 and 3, the chord on 2 and 4" },
    { "p-ballad", "Ballad split",      1, 2, "BFOTBFOT",          0, true,  "Left hand 1-5-8, right hand chord, with pedal" },
    { "p-comp",   "Syncopated comping",1, 2, "B..X..X.F.X..X..",  2, false, "Bass notes with off-beat chord stabs" },
};
const int chord::kNumStyles = (int) (sizeof (kStyles) / sizeof (kStyles[0]));

int chord::findStyle (const juce::String& id)
{
    for (int i = 0; i < kNumStyles; ++i)
        if (id == kStyles[i].id)
            return i;
    return -1;
}

namespace
{
long long wrap (long long v, long long m) { return m <= 0 ? 0 : ((v % m) + m) % m; }

constexpr double kGap = 0.004;   // beats between a note-off and the next note-on of the same pitch

void fill (const Pattern& src, PatternData& d)
{
    d.bars       = src.bars.load();
    d.resolution = src.resolution.load();
    d.length     = src.length.load();
    d.style      = src.style.load();
    d.sustain    = src.sustain.load();
    for (int i = 0; i < kMaxSteps; ++i) d.rhythm[i] = (char) src.rhythm[(size_t) i].load();
    for (int i = 0; i < kMaxBars; ++i)
    {
        d.chords[i] = src.chords[(size_t) i].load();
        d.types[i]  = src.types[(size_t) i].load();
    }
}

/** Semitones of scale degree `deg` (any degree >= 0) above the key. */
int tone (int mode, int deg)
{
    return 12 * (deg / 7) + melody::kModeSteps[juce::jlimit (0, melody::kNumModes - 1, mode)][deg % 7];
}

struct Intervals { int second, third, fourth, fifth, sixth, seventh; };

Intervals intervalsOf (const Setup& s, int degree)
{
    const int r = tone (s.mode, degree);
    return { tone (s.mode, degree + 1) - r, tone (s.mode, degree + 2) - r, tone (s.mode, degree + 3) - r,
             tone (s.mode, degree + 4) - r, tone (s.mode, degree + 5) - r, tone (s.mode, degree + 6) - r };
}

/** A fixed hash of a step and a note: humanize is the same every time (exports and the timeline repeat). */
float noise (long long step, int i)
{
    auto h = (juce::uint32) ((juce::uint64) step * 2654435761u + (juce::uint32) i * 40503u + 17u);
    h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
    return (float) (h & 0xffff) / 65535.0f;
}

bool isMuting (char c)
{
    const auto u = juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) c);
    return c == '.' || u == 'X' || u == 'M';
}
} // namespace

bool PatternData::isEmpty() const
{
    for (int i = 0; i < juce::jlimit (1, kMaxSteps, length); ++i)
        if (rhythm[i] != '.' && rhythm[i] != '-')
            return false;
    return true;
}

ChordSequencer::ChordSequencer() : Device (typeID)
{
    channel = 1;
    // Every pattern starts with another guitar style and its own progression.
    int guitar[kNumStyles], n = 0;
    for (int i = 0; i < kNumStyles; ++i)
        if (kStyles[i].instrument == 0) guitar[n++] = i;
    for (int p = 0; p < kPatterns; ++p)
    {
        juce::Random rng (6271 * (p + 1));
        applyStyle (p, guitar[p % n]);
        auto d = snapshot (p);
        MelodySequencer::makeProgression (d.chords, d.bars, rng);
        restore (p, d);
    }
}

Setup ChordSequencer::setup() const
{
    Setup s;
    s.instrument = juce::jlimit (0, kNumInstruments - 1, instrument.load());
    s.key        = juce::jlimit (0, 11, key.load());
    s.mode       = juce::jlimit (0, melody::kNumModes - 1, mode.load());
    s.octave     = juce::jlimit (-2, 2, octave.load());
    s.velocity   = juce::jlimit (1, 127, velocity.load());
    s.gate       = juce::jlimit (0.05f, 1.0f, gate.load());
    s.strumMs    = juce::jlimit (0.0f, 60.0f, strum.load());
    s.swing      = juce::jlimit (0.0f, 1.0f, swing.load());
    s.humanize   = juce::jlimit (0.0f, 1.0f, humanize.load());
    return s;
}

Setup ChordSequencer::playingSetup() const
{
    auto s = setup();
    s.gate     = juce::jlimit (0.05f, 1.0f, automated (pGate, s.gate));
    s.velocity = juce::jlimit (1, 127, juce::roundToInt (automated (pVelocity, (float) s.velocity)));
    s.strumMs  = juce::jlimit (0.0f, 60.0f, automated (pStrum, s.strumMs));
    s.swing    = juce::jlimit (0.0f, 1.0f, automated (pSwing, s.swing));
    s.humanize = juce::jlimit (0.0f, 1.0f, automated (pHumanize, s.humanize));
    s.key      = juce::jlimit (0, 11, juce::roundToInt (automated (pKey, (float) s.key)));
    s.octave   = juce::jlimit (-2, 2, juce::roundToInt (automated (pOctave, (float) s.octave)));
    return s;
}

//==============================================================================
int ChordSequencer::stepsPerBar (const PatternData& d)
{
    return kStepsPerBar[juce::jlimit (0, kNumResolutions - 1, d.resolution)];
}

int ChordSequencer::loopSteps (const PatternData& d)
{
    return juce::jlimit (1, kMaxBars, d.bars) * stepsPerBar (d);
}

double ChordSequencer::stepBeats (const PatternData& d)
{
    return 4.0 / stepsPerBar (d);
}

double ChordSequencer::stepTime (const PatternData& d, long long k, float swing)
{
    const double len = stepBeats (d);
    return (double) k * len + ((k & 1) != 0 ? len * 0.5 * (double) swing : 0.0);
}

char ChordSequencer::strokeAt (const PatternData& d, long long step)
{
    // The rhythm starts again with every pass of the loop.
    const auto k = wrap (step, loopSteps (d));
    const char c = d.rhythm[k % juce::jlimit (1, kMaxSteps, d.length)];
    return isStroke ((juce::juce_wchar) c) ? c : '.';
}

int ChordSequencer::barAt (const PatternData& d, long long step)
{
    return (int) (wrap (step, loopSteps (d)) / stepsPerBar (d)) % juce::jlimit (1, kMaxBars, d.bars);
}

Voicing ChordSequencer::voicing (const Setup& s, int degree, int type)
{
    Voicing v;
    degree = juce::jlimit (0, 6, degree);
    const auto t = (ChordType) juce::jlimit (0, kNumChordTypes - 1, type);
    const auto iv = intervalsOf (s, degree);
    const int pc = (s.key + tone (s.mode, degree)) % 12;
    auto add = [&v] (int n) { if (v.count < kMaxVoices) v.note[v.count++] = juce::jlimit (0, 127, n); };

    if (s.instrument == (int) Instrument::Guitar)
    {
        // A barre shape on six strings: root on the low string (E1 .. D#2), then 5 R 3 5 R.
        const int r = 40 + (int) wrap (pc - 4, 12) + 12 * s.octave;
        switch (t)
        {
            case ChordType::Power:   for (int n : { 0, iv.fifth, 12 }) add (r + n); break;
            case ChordType::Seventh: for (int n : { 0, iv.fifth, iv.seventh, 12 + iv.third, 12 + iv.fifth, 24 }) add (r + n); break;
            case ChordType::Sixth:   for (int n : { 0, iv.fifth, iv.sixth, 12 + iv.third, 12 + iv.fifth, 24 }) add (r + n); break;
            case ChordType::Add9:    for (int n : { 0, iv.fifth, 12, 12 + iv.second, 12 + iv.third, 12 + iv.fifth }) add (r + n); break;
            case ChordType::Sus2:    for (int n : { 0, iv.fifth, 12, 12 + iv.second, 12 + iv.fifth, 24 }) add (r + n); break;
            case ChordType::Sus4:    for (int n : { 0, iv.fifth, 12, 12 + iv.fourth, 12 + iv.fifth, 24 }) add (r + n); break;
            case ChordType::Triad:   for (int n : { 0, iv.fifth, 12, 12 + iv.third, 12 + iv.fifth, 24 }) add (r + n); break;
        }
        v.treble = juce::jmin (2, v.count - 1);
        return v;
    }

    // Piano: the root in the left hand (C1 .. B1), the chord in the right hand close to middle C,
    // in the inversion that sits nearest to it (so chord changes move as little as possible).
    add (36 + pc + 12 * s.octave);
    int tones[4], n = 0;
    auto tonesOf = [&] (std::initializer_list<int> list) { for (int x : list) tones[n++] = x; };
    switch (t)
    {
        case ChordType::Power:   tonesOf ({ 0, iv.fifth, 12 }); break;
        case ChordType::Seventh: tonesOf ({ 0, iv.third, iv.fifth, iv.seventh }); break;
        case ChordType::Sixth:   tonesOf ({ 0, iv.third, iv.fifth, iv.sixth }); break;
        case ChordType::Add9:    tonesOf ({ 0, iv.second, iv.third, iv.fifth }); break;
        case ChordType::Sus2:    tonesOf ({ 0, iv.second, iv.fifth }); break;
        case ChordType::Sus4:    tonesOf ({ 0, iv.fourth, iv.fifth }); break;
        case ChordType::Triad:   tonesOf ({ 0, iv.third, iv.fifth }); break;
    }
    const int inversions = t == ChordType::Power ? 1 : n;
    const double target = 62.0 + 12.0 * s.octave;
    int best[4] {};
    double bestDist = 1.0e9;
    for (int inv = 0; inv < inversions; ++inv)
        for (int base = 36; base <= 84; base += 12)
        {
            int notes[4];
            double sum = 0;
            for (int i = 0; i < n; ++i)
            {
                const int j = (i + inv) % n;
                notes[i] = base + pc + tones[j] + (i + inv >= n ? 12 : 0);
                sum += notes[i];
            }
            const double dist = std::abs (sum / n - target);
            if (dist < bestDist && notes[0] > v.note[0])
            {
                bestDist = dist;
                std::copy (notes, notes + n, best);
            }
        }
    for (int i = 0; i < n; ++i)
        add (best[i]);
    v.treble = 1;
    return v;
}

int ChordSequencer::strokePitches (const PatternData& d, const Setup& s, long long step, int* out)
{
    const char c = strokeAt (d, step);
    if (c == '.' || c == '-') return 0;
    const int bar = barAt (d, step);
    const auto v = voicing (s, d.chords[bar], d.types[bar]);
    const bool guitar = s.instrument == (int) Instrument::Guitar;
    int n = 0;
    auto put = [&] (int p) { if (n < kMaxVoices) out[n++] = juce::jlimit (0, 127, p); };
    auto range = [&] (int from, int to, bool down)
    {
        if (down) for (int i = to - 1; i >= from; --i) put (v.note[i]);
        else      for (int i = from; i < to; ++i) put (v.note[i]);
    };

    const auto u = juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) c);
    switch (u)
    {
        case 'D': case 'R': case '>': range (0, v.count, false); break;
        case '<': range (0, v.count, true); break;
        case 'U': range (guitar ? v.treble : 1, v.count, true); break;
        case 'T': range (v.treble, v.count, false); break;
        case 'X': range (guitar ? 0 : 1, v.count, false); break;
        case 'M': range (0, guitar ? juce::jmin (3, v.count) : 1, false); break;
        case 'B': put (v.note[0]); break;
        case 'F': put (guitar ? v.note[1] : v.note[0] + 7); break;
        case 'O': put (v.note[0] + 12); break;
        case 'P': put (v.note[0]); put (v.note[v.count - 1]); break;
        default:
        {
            // Digits: 1 = lowest. Past the top, the upper part again an octave higher, and so on.
            const int i = (int) (u - '1');
            if (i < v.count) { put (v.note[i]); break; }
            const int upper = juce::jmax (1, v.count - v.treble), j = i - v.count;
            put (v.note[v.treble + j % upper] + 12 * (1 + j / upper));
            break;
        }
    }
    return n;
}

Stroke ChordSequencer::strokeNotes (const PatternData& d, const Setup& s, long long step, double beatsPerMs)
{
    Stroke st;
    int pitches[kMaxVoices];
    const int n = strokePitches (d, s, step, pitches);
    if (n == 0) return st;

    const char c = strokeAt (d, step);
    const auto u = juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) c);
    const bool soft = c != (char) u;
    const bool guitar = s.instrument == (int) Instrument::Guitar;
    const double t0 = stepTime (d, step, s.swing);
    const int loop = loopSteps (d);

    // Time to the next stroke or rest (holds carry the note on).
    long long next = step + 1;
    while (strokeAt (d, next) == '-' && next - step < loop) ++next;
    const double span = stepTime (d, next, s.swing) - t0;

    // Let ring: until a rest, a muted stroke, a new chord, or the same string again.
    auto ringEnd = [&] (int pitch)
    {
        const int bar = barAt (d, step);
        int others[kMaxVoices];
        for (long long j = step + 1; j - step <= loop; ++j)
        {
            const char cj = strokeAt (d, j);
            const int bj = barAt (d, j);
            bool stop = isMuting (cj) || d.chords[bj] != d.chords[bar] || d.types[bj] != d.types[bar];
            const int m = stop ? 0 : strokePitches (d, s, j, others);
            for (int i = 0; i < m && ! stop; ++i)
                stop = others[i] == pitch;
            if (stop)
                return stepTime (d, j, s.swing) - t0;
        }
        return stepTime (d, step + loop, s.swing) - t0;
    };

    float vel = (float) s.velocity * (soft ? 0.6f : 1.0f);
    if (u == 'U') vel *= 0.85f;
    if (u == 'X') vel *= 0.7f;
    if (u == 'M') vel *= 0.85f;

    // Time between notes: strums use the strum speed (a piano plays its chords almost together),
    // rolls spread over half the step; never longer than half the time to the next stroke.
    double gap = 0;
    if (u == 'D' || u == 'U' || u == 'X' || u == 'M' || u == 'T' || u == 'R')
        gap = s.strumMs * beatsPerMs * (guitar ? (u == 'T' ? 0.25 : u == 'R' ? 0.5 : 1.0) : 0.12);
    else if (u == '>' || u == '<')
        gap = span * 0.5 / juce::jmax (1, n - 1);
    const int repeats = u == 'R' ? 4 : 1;
    const double slot = span / repeats;
    if (n > 1)
        gap = juce::jmin (gap, slot * 0.5 / (n - 1));

    for (int r = 0; r < repeats; ++r)
        for (int i = 0; i < n && st.count < kMaxHits; ++i)
        {
            auto& h = st.hits[(size_t) st.count++];
            const float jitter = s.humanize * noise (step, r * kMaxVoices + i);
            h.pitch = pitches[i];
            h.start = r * slot + i * gap + (double) jitter * 14.0 * beatsPerMs;
            h.start = juce::jmin (h.start, r * slot + slot * 0.6);
            const float accent = r == repeats - 1 ? 1.0f : 0.8f;     // a rasgueado grows into its last strum
            const float vary = (noise (step, 97 + r * kMaxVoices + i) - 0.5f) * 36.0f * s.humanize;
            h.velocity = juce::jlimit (1, 127, juce::roundToInt (vel * accent + vary));

            double end;
            if (u == 'X')                     end = h.start + juce::jmin (45.0 * beatsPerMs, slot * 0.5);
            else if (u == 'M')                end = r * slot + slot * 0.35;
            else if (r < repeats - 1)         end = (r + 1) * slot - kGap;
            else if (d.sustain)               end = ringEnd (h.pitch) - kGap;
            else                              end = r * slot + slot * s.gate;
            const bool rings = d.sustain && repeats == 1 && u != 'X' && u != 'M';
            if (! rings)
                end = juce::jmin (end, (r + 1) * slot - kGap);
            h.length = juce::jmax (0.01, end - h.start);
        }
    return st;
}

juce::String ChordSequencer::chordName (const Setup& s, int degree, int type)
{
    degree = juce::jlimit (0, 6, degree);
    const auto iv = intervalsOf (s, degree);
    const auto root = juce::MidiMessage::getMidiNoteName (s.key + tone (s.mode, degree), true, false, 3);
    const bool minor = iv.third == 3;
    const char* triad = iv.third == 4 && iv.fifth == 8 ? "+" : iv.fifth == 6 ? "dim" : minor ? "m" : "";

    switch ((ChordType) juce::jlimit (0, kNumChordTypes - 1, type))
    {
        case ChordType::Triad: return root + triad;
        case ChordType::Power: return root + "5";
        case ChordType::Sus2:  return root + (iv.second == 2 ? "sus2" : "sus(b2)");
        case ChordType::Sus4:  return root + (iv.fourth == 5 ? "sus4" : "sus(#4)");
        case ChordType::Add9:  return root + (minor ? "m" : "") + (iv.second == 2 ? "add9" : "(b9)");
        case ChordType::Sixth: return root + (minor ? "m" : "") + (iv.sixth == 9 ? "6" : "(b6)");
        case ChordType::Seventh:
        {
            if (iv.fifth == 6) return root + (iv.seventh == 9 ? "dim7" : "m7b5");
            if (iv.fifth == 8) return root + (iv.seventh == 11 ? "+maj7" : "+7");
            if (minor)         return root + (iv.seventh == 11 ? "m(maj7)" : "m7");
            return root + (iv.seventh == 11 ? "maj7" : "7");
        }
    }
    return root;
}

juce::String ChordSequencer::romanName (const Setup& s, int degree)
{
    melody::Tonality t;
    t.key = s.key;
    t.mode = s.mode;
    return MelodySequencer::romanName (t, degree);
}

//==============================================================================
void ChordSequencer::generate (int patternIndex, double fromPpq, double toPpq, double originPpq,
                               const Block& b, juce::MidiBuffer& out)
{
    auto& d = renderCache;
    fill (patterns[(size_t) patternIndex], d);
    const auto s = playingSetup();
    const bool mute = automated (pMute, muted.load() ? 1.0f : 0.0f) >= 0.5f;
    const int ch = juce::jlimit (1, 16, channel.load());
    const double stepLen = stepBeats (d);
    const double beatsPerMs = b.bpm / 60000.0;
    const double from = fromPpq - originPpq, to = toPpq - originPpq;   // pattern time: step 0 at originPpq

    for (long long k = (long long) std::floor (from / stepLen) - 1;; ++k)
    {
        if ((double) k * stepLen >= to)
            break;

        const double local = stepTime (d, k, s.swing);
        if (local < from || local >= to)
            continue;
        currentStep = (int) wrap (k, loopSteps (d));
        if (mute)
            continue;

        const auto st = strokeNotes (d, s, k, beatsPerMs);
        const int offset = b.offsetFor (originPpq + local);
        const auto at = b.sampleCounter + offset;
        for (int i = 0; i < st.count; ++i)
        {
            const auto& h = st.hits[(size_t) i];
            const auto on = at + (juce::int64) (h.start * b.samplesPerQuarter);
            const auto off = juce::jmax (on + 1, at + (juce::int64) ((h.start + h.length) * b.samplesPerQuarter));
            const auto msg = juce::MidiMessage::noteOn (ch, h.pitch, (juce::uint8) h.velocity);
            if (on == at) out.addEvent (msg, offset);
            else          schedule (on, msg);
            schedule (off, juce::MidiMessage::noteOff (ch, h.pitch));
            lastNote = h.pitch;
        }
    }
}

void ChordSequencer::render (const Block& b, juce::MidiBuffer& out)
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

void ChordSequencer::stopped (juce::MidiBuffer& out)
{
    Device::stopped (out);
    currentStep = -1;
    lastNote = -1;
    const int pp = pendingPattern.exchange (-1);
    if (pp >= 0) selectedPattern = pp;
}

//==============================================================================
// Timeline
double ChordSequencer::patternBeats (int p) const
{
    auto& pat = patterns[(size_t) juce::jlimit (0, kPatterns - 1, p)];
    return 4.0 * juce::jlimit (1, kMaxBars, pat.bars.load());   // a bar is always four beats here
}

void ChordSequencer::followTimeline (int p)
{
    pendingPattern = -1;
    selectedPattern = juce::jlimit (0, kPatterns - 1, p);
}

void ChordSequencer::renderPattern (int p, double fromPpq, double toPpq, double originPpq, const Block& b, juce::MidiBuffer& out)
{
    generate (juce::jlimit (0, kPatterns - 1, p), fromPpq, toPpq, originPpq, b, out);
}

const std::vector<timeline::Param>& ChordSequencer::getParams() const
{
    using timeline::Param;
    static const std::vector<Param> params {
        timeline::volumeParam(),
        Param { "gate",     "Gate",     0.05f, 1.0f,  0.01f, 100.0f, "%",   false, {} },
        Param { "velocity", "Velocity", 1.0f, 127.0f, 1.0f,    1.0f, {},    false, {} },
        Param { "strum",    "Strum",    0.0f,  60.0f, 1.0f,    1.0f, " ms", false, {} },
        Param { "swing",    "Swing",    0.0f,   1.0f, 0.01f, 100.0f, "%",   false, {} },
        Param { "humanize", "Humanize", 0.0f,   1.0f, 0.01f, 100.0f, "%",   false, {} },
        Param { "key",      "Key",      0.0f,  11.0f, 1.0f,    1.0f, {},    false,
                juce::StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" } },
        Param { "octave",   "Octave",  -2.0f,   2.0f, 1.0f,    1.0f, {},    false, {} },
        Param { "mute",     "Mute",     0.0f,   1.0f, 1.0f,    1.0f, {},    true, {} } };
    return params;
}

//==============================================================================
// Editing
void ChordSequencer::requestPattern (int index)
{
    index = juce::jlimit (0, kPatterns - 1, index);
    if (isPlaying.load()) pendingPattern = index;
    else                  selectedPattern = index;
}

PatternData ChordSequencer::snapshot (int p) const
{
    PatternData d;
    fill (patterns[(size_t) juce::jlimit (0, kPatterns - 1, p)], d);
    return d;
}

void ChordSequencer::restore (int p, const PatternData& d)
{
    auto& dst = patterns[(size_t) juce::jlimit (0, kPatterns - 1, p)];
    int bars = 1;
    for (int b : kBarChoices) if (d.bars >= b) bars = b;    // 1, 2, 4 or 8
    dst.bars       = bars;
    dst.resolution = juce::jlimit (0, kNumResolutions - 1, d.resolution);
    dst.length     = juce::jlimit (1, kMaxSteps, d.length);
    dst.style      = juce::jlimit (0, kNumStyles - 1, d.style);
    dst.sustain    = d.sustain;
    for (int i = 0; i < kMaxSteps; ++i)
        dst.rhythm[(size_t) i] = isStroke ((juce::juce_wchar) d.rhythm[i]) ? d.rhythm[i] : '.';
    for (int i = 0; i < kMaxBars; ++i)
    {
        dst.chords[(size_t) i] = juce::jlimit (0, 6, d.chords[i]);
        dst.types[(size_t) i]  = juce::jlimit (0, kNumChordTypes - 1, d.types[i]);
    }
}

void ChordSequencer::applyStyle (PatternData& d, int styleIndex)
{
    styleIndex = juce::jlimit (0, kNumStyles - 1, styleIndex);
    const auto& st = kStyles[styleIndex];
    const int len = (int) std::strlen (st.rhythm);
    for (int i = 0; i < kMaxSteps; ++i)
        d.rhythm[i] = st.rhythm[i % len];
    d.length = len;
    d.resolution = st.resolution;
    d.sustain = st.sustain;
    d.style = styleIndex;
}

void ChordSequencer::applyStyle (int p, int styleIndex)
{
    auto d = snapshot (p);
    applyStyle (d, styleIndex);
    restore (p, d);
}

void ChordSequencer::newHarmony (int p, juce::Random& rng)
{
    auto d = snapshot (p);
    MelodySequencer::makeProgression (d.chords, d.bars, rng);
    for (int i = 0; i < kMaxBars; ++i)
    {
        // Mostly plain chords; now and then a colour. The last bar often a 7th (it leads home).
        const float r = rng.nextFloat();
        d.types[i] = r < 0.62f ? (int) ChordType::Triad
                   : r < 0.80f ? (int) ChordType::Seventh
                   : r < 0.87f ? (int) ChordType::Sus4
                   : r < 0.93f ? (int) ChordType::Add9
                               : (int) ChordType::Sus2;
    }
    if (d.chords[juce::jlimit (1, kMaxBars, d.bars) - 1] == 4 && rng.nextBool())
        d.types[juce::jlimit (1, kMaxBars, d.bars) - 1] = (int) ChordType::Seventh;
    restore (p, d);
}

void ChordSequencer::newPattern (int p, juce::Random& rng)
{
    int own[kNumStyles], n = 0;
    for (int i = 0; i < kNumStyles; ++i)
        if (kStyles[i].instrument == instrument.load()) own[n++] = i;
    applyStyle (p, own[rng.nextInt (n)]);
    newHarmony (p, rng);
}

void ChordSequencer::varyRhythm (int p, juce::Random& rng)
{
    auto d = snapshot (p);
    if (d.isEmpty()) return;
    const int len = juce::jlimit (1, kMaxSteps, d.length);
    for (int i = 1; i < len; ++i)          // the first stroke stays, so the bar still starts the same
    {
        auto& c = d.rhythm[i];
        const float r = rng.nextFloat();
        if (c == '.' || c == '-')
        {
            if (r < 0.12f) c = d.rhythm[rng.nextInt (len)];          // borrow a stroke from elsewhere
        }
        else if (r < 0.15f)
        {
            const auto u = juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) c);
            c = (char) (c == (char) u ? juce::CharacterFunctions::toLowerCase (u) : u);   // accent <-> soft
        }
        else if (r < 0.22f)
        {
            c = '-';                                                  // hold the stroke before
        }
    }
    restore (p, d);
}

void ChordSequencer::clearPattern (int p)
{
    auto d = snapshot (p);
    for (auto& c : d.rhythm) c = '.';
    restore (p, d);
}

void ChordSequencer::shiftRhythm (int p, int direction)
{
    const auto d = snapshot (p);
    const int n = juce::jlimit (1, kMaxSteps, d.length);
    auto out = d;
    for (int i = 0; i < n; ++i)
        out.rhythm[wrap (i + direction, n)] = d.rhythm[i];
    restore (p, out);
}

juce::String ChordSequencer::styleName (int p) const
{
    const auto d = snapshot (p);
    const auto& st = kStyles[juce::jlimit (0, kNumStyles - 1, d.style)];
    const int len = (int) std::strlen (st.rhythm);
    if (st.instrument != instrument.load() || len != d.length || st.resolution != d.resolution)
        return {};
    for (int i = 0; i < len; ++i)
        if (d.rhythm[i] != st.rhythm[i])
            return {};
    return st.name;
}

juce::File ChordSequencer::writeMidiFile (int p, double bpm, const juce::File& file) const
{
    constexpr int ppq = 960;
    const auto d = snapshot (p);
    const auto s = setup();
    const int loop = loopSteps (d);
    const double total = 4.0 * juce::jlimit (1, kMaxBars, d.bars);
    const int ch = juce::jlimit (1, 16, channel.load());
    bpm = juce::jmax (1.0, bpm);

    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / bpm)), 0);
    for (int k = 0; k < loop; ++k)
    {
        const double t = stepTime (d, k, s.swing);
        const auto st = strokeNotes (d, s, k, bpm / 60000.0);
        for (int i = 0; i < st.count; ++i)
        {
            const auto& h = st.hits[(size_t) i];
            const double on = t + h.start;
            if (on >= total) continue;
            seq.addEvent (juce::MidiMessage::noteOn (ch, h.pitch, (juce::uint8) h.velocity), on * ppq);
            seq.addEvent (juce::MidiMessage::noteOff (ch, h.pitch), juce::jmin (total, on + h.length) * ppq);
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
void ChordSequencer::saveState (juce::XmlElement& e) const
{
    Device::saveState (e);
    e.setAttribute ("selected", selectedPattern.load());
    e.setAttribute ("muted", muted.load());
    e.setAttribute ("instrument", instrument.load());
    e.setAttribute ("key", key.load());
    e.setAttribute ("mode", mode.load());
    e.setAttribute ("octave", octave.load());
    e.setAttribute ("velocity", velocity.load());
    e.setAttribute ("gate", (double) gate.load());
    e.setAttribute ("strum", (double) strum.load());
    e.setAttribute ("swing", (double) swing.load());
    e.setAttribute ("humanize", (double) humanize.load());

    for (int p = 0; p < kPatterns; ++p)
    {
        const auto d = snapshot (p);
        auto* pe = e.createNewChildElement ("Pattern");
        pe->setAttribute ("bars", d.bars);
        pe->setAttribute ("resolution", d.resolution);
        pe->setAttribute ("length", d.length);
        pe->setAttribute ("style", kStyles[d.style].id);
        pe->setAttribute ("sustain", d.sustain);
        juce::String chords, types;
        for (int i = 0; i < kMaxBars; ++i)
        {
            chords << juce::String (d.chords[i]);
            types  << juce::String (d.types[i]);
        }
        pe->setAttribute ("rhythm", juce::String (d.rhythm, (size_t) kMaxSteps));
        pe->setAttribute ("chords", chords);
        pe->setAttribute ("types", types);
    }
}

void ChordSequencer::loadState (const juce::XmlElement& e)
{
    Device::loadState (e);
    selectedPattern = juce::jlimit (0, kPatterns - 1, e.getIntAttribute ("selected", 0));
    muted      = e.getBoolAttribute ("muted", false);
    instrument = juce::jlimit (0, kNumInstruments - 1, e.getIntAttribute ("instrument", 0));
    key        = juce::jlimit (0, 11, e.getIntAttribute ("key", 0));
    mode       = juce::jlimit (0, melody::kNumModes - 1, e.getIntAttribute ("mode", 0));
    octave     = juce::jlimit (-2, 2, e.getIntAttribute ("octave", 0));
    velocity   = juce::jlimit (1, 127, e.getIntAttribute ("velocity", 100));
    gate       = (float) juce::jlimit (0.05, 1.0, e.getDoubleAttribute ("gate", 0.9));
    strum      = (float) juce::jlimit (0.0, 60.0, e.getDoubleAttribute ("strum", 12.0));
    swing      = (float) juce::jlimit (0.0, 1.0, e.getDoubleAttribute ("swing", 0.0));
    humanize   = (float) juce::jlimit (0.0, 1.0, e.getDoubleAttribute ("humanize", 0.15));

    int p = 0;
    for (auto* pe : e.getChildWithTagNameIterator ("Pattern"))
    {
        if (p >= kPatterns) break;
        PatternData d = snapshot (p);
        d.bars       = pe->getIntAttribute ("bars", d.bars);
        d.resolution = pe->getIntAttribute ("resolution", d.resolution);
        d.length     = pe->getIntAttribute ("length", d.length);
        d.style      = juce::jmax (0, findStyle (pe->getStringAttribute ("style")));
        d.sustain    = pe->getBoolAttribute ("sustain", d.sustain);
        const auto rhythm = pe->getStringAttribute ("rhythm");
        for (int i = 0; i < kMaxSteps; ++i)
            d.rhythm[i] = i < rhythm.length() ? (char) rhythm[i] : '.';
        const auto chords = pe->getStringAttribute ("chords");
        const auto types = pe->getStringAttribute ("types");
        for (int i = 0; i < kMaxBars; ++i)
        {
            if (i < chords.length()) d.chords[i] = (int) (chords[i] - '0');
            if (i < types.length())  d.types[i]  = (int) (types[i] - '0');
        }
        restore (p, d);
        ++p;
    }
}
} // namespace sp
