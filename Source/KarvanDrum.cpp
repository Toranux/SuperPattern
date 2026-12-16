#include "KarvanDrum.h"

namespace sp
{
using namespace karvan;

namespace
{
bool isSmall (char c) { return c >= 'a' && c <= 'z'; }
char upper (char c)   { return (char) juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) c); }
bool isHit (char c)   { return c != '.' && c != '-'; }
bool isDum (char c)   { const char u = upper (c); return u == 'D' || u == 'B' || u == 'H'; }

// Loudness of each sound against a dum.
constexpr float kArticulationGain[kArticulations] = { 1.0f, 0.9f, 0.75f, 0.95f, 0.85f, 0.7f };

void fill (const Pattern& src, PatternData& d)
{
    d.readFrom (src);
    for (int r = 0; r < kParts; ++r)
    {
        d.instruments[r] = src.instruments[(size_t) r].load();
        d.on[r] = src.on[(size_t) r].load();
        for (int i = 0; i < kMaxSteps; ++i)
            d.strokes[r][i] = (char) src.strokes[(size_t) r][(size_t) i].load();
    }
}

//==============================================================================
/** Writes the parts of a pattern by the rules of the style's tradition. */
class Generator
{
public:
    explicit Generator (PatternData& data)
        : d (data),
          st (kStyles[juce::jlimit (0, kNumStyles - 1, data.style)]),
          sc (kRegions[st.region].school),
          rng ((juce::int64) data.seed * 7919 + data.style * 131 + 17)
    {
        len = juce::jlimit (1, kMaxSteps, d.length);
        cycles = 1;
        for (int c : kCycleChoices)
            if (c <= d.cycles && c * len <= kMaxSteps) cycles = c;
        d.cycles = cycles;
        pulse = d.pulse();
        int pos = 0;
        for (int g = 0; g < d.numGroups && pos < len; ++g)
        {
            start[pos] = true;
            pos += juce::jmax (1, d.groups[g]);
        }
        start[0] = true;
        const int n = (int) std::strlen (st.skeleton);
        for (int i = 0; i < len; ++i)
            skeleton[i] = i < n ? st.skeleton[i] : '.';
    }

    void run()
    {
        for (auto& part : d.strokes)
            for (auto& s : part) s = '.';

        const auto section = (Section) juce::jlimit (0, kNumSections - 1, d.section);
        for (int c = 0; c < cycles; ++c)
        {
            const bool last = c == cycles - 1;
            float cx = juce::jlimit (0.0f, 1.0f, d.complexity);
            const bool varied = cx > 0.0f && (section == Section::Variation || (c % 2) == 1);
            if (section == Section::Variation) cx = juce::jmin (1.0f, cx + 0.25f);
            if (section == Section::Intro || section == Section::Break) cx *= 0.5f;

            Cycle cy;
            groove (cy, cx, varied);

            switch (section)
            {
                case Section::Groove: case Section::Variation: break;
                case Section::Fill:
                    if (last) fill (cy, fillStart (cx > 0.55f ? 0.5f : 0.25f), cx, sc.fill);
                    break;
                case Section::Break:
                    breakdown (cy, last, cx);
                    break;
                case Section::Intro:
                    // Percussion first; drums come in for the last cycle (the second half of a single one).
                    silence (cy, { 0, 1 }, 0, cycles == 1 ? fillStart (0.5f) : (last ? 0 : len));
                    if (last) fill (cy, fillStart (0.2f), cx, sc.fill == 2 ? 0 : sc.fill);
                    break;
                case Section::Ending:
                    if (cycles == 1)
                    {
                        const int end = lastGroupStart();
                        fill (cy, previousGroupStart (end), cx, sc.fill == 2 ? 0 : sc.fill, end);
                        finalHit (cy, end);
                    }
                    else if (c == cycles - 2)
                        fill (cy, fillStart (0.25f), cx, sc.fill == 2 ? 0 : sc.fill);
                    else if (last)
                        finalHit (cy, 0);
                    break;
            }

            for (int r = 0; r < kParts; ++r)
                for (int i = 0; i < len; ++i)
                    d.strokes[r][c * len + i] = d.instruments[r] >= 0 ? cy.p[r][i] : '.';
        }
    }

private:
    struct Cycle { char p[kParts][kMaxSteps]; };

    PatternData& d;
    const Style& st;
    const School& sc;
    juce::Random rng;
    int len = 16, cycles = 1, pulse = 2;
    bool start[kMaxSteps] {};
    char skeleton[kMaxSteps] {};

    bool chance (float p) { return rng.nextFloat() < p; }
    bool onPulse (int i) const { return i % pulse == 0; }
    int  mode (int role) const { return d.instruments[role] >= 0 ? kInstruments[d.instruments[role]].mode : 0; }
    bool has (int role, int articulation) const
    {
        return d.instruments[role] >= 0 && soundName (d.instruments[role], articulation).isNotEmpty();
    }

    int groupEnd (int i) const
    {
        int j = i + 1;
        while (j < len && ! start[j]) ++j;
        return j;
    }

    int lastGroupStart() const
    {
        int s = 0;
        for (int i = 0; i < len; ++i) if (start[i]) s = i;
        return s;
    }

    int previousGroupStart (int before) const
    {
        int s = 0;
        for (int i = 0; i < before; ++i) if (start[i]) s = i;
        return s;
    }

    /** The latest beat group from which at least `fraction` of the cycle is left. */
    int fillStart (float fraction) const
    {
        int s = 0;
        for (int i = 0; i < len; ++i)
            if (start[i] && (float) (len - i) >= (float) len * fraction - 1.0e-3f)
                s = i;
        return s;
    }

    //==========================================================================
    /** The written cycle. At complexity 0 exactly as written; above it the tradition's ornaments grow
        around it (the cycle's own strokes never move). */
    void groove (Cycle& cy, float cx, bool varied)
    {
        for (int r = 0; r < kParts; ++r)
        {
            auto* p = cy.p[r];
            for (int i = 0; i < len; ++i) p[i] = '.';
            if (st.parts[r] != nullptr)
            {
                const int n = (int) std::strlen (st.parts[r]);
                for (int i = 0; i < len; ++i) p[i] = i < n ? st.parts[r][i] : '.';
                continue;
            }
            switch ((Role) r)
            {
                case Role::Drum:  drum (p); break;
                case Role::Bass:  bass (p, cx); break;
                case Role::Frame: frame (p, cx); break;
                case Role::Metal: metal (p); break;
                case Role::Hands: hands (p); break;
            }
        }
        if (cx <= 0.0f)
            return;
        if (sc.ornament == 1)
            fillPulses (cy.p[0], cx);
        ornament (cy.p[0], cx);
        if (varied)
            vary (cy, cx);
    }

    void drum (char* p) const
    {
        for (int i = 0; i < len; ++i) p[i] = skeleton[i];
    }

    void bass (char* p, float cx)
    {
        // The mallet on the dums, the stick on the teks; with complexity the stick runs on.
        for (int i = 0; i < len; ++i)
        {
            const char c = skeleton[i], u = upper (c);
            p[i] = isDum (c) ? (isSmall (c) ? 'd' : 'D')
                 : (u == 'T' || u == 'P' || u == 'S') ? (isSmall (c) ? 't' : 'T')
                 : u == 'K' ? 'k' : '.';
        }
        for (int i = 0; i < len; ++i)
            if (cx > 0.0f && p[i] == '.' && onPulse (i) && chance (sc.stick * (0.5f + 0.5f * cx)))
                p[i] = 't';
    }

    void frame (char* p, float cx)
    {
        for (int i = 0; i < len; ++i)
        {
            const char c = skeleton[i], u = upper (c);
            p[i] = isDum (c) ? (isSmall (c) ? 'd' : 'D')
                 : (u == 'T' || u == 'P' || u == 'S') ? (isSmall (c) ? 't' : 'T')
                 : u == 'K' ? 'k' : '.';
        }
        if (cx > 0.0f && mode (2) == 1 && has (2, 5))   // jingles shimmer between the strokes
            for (int i = 0; i < len; ++i)
                if (p[i] == '.' && onPulse (i) && chance (0.45f + 0.4f * cx))
                    p[i] = 'j';
    }

    void metal (char* p) const
    {
        switch (mode (3))
        {
            case 1:   // gallop: three quick strokes at each beat group
                for (int g = 0; g < len; ++g)
                    if (start[g])
                    {
                        const int e = groupEnd (g);
                        const char gallop[] = { 'T', 'k', 'T' };
                        for (int j = 0; j < 3 && g + j < e; ++j) p[g + j] = gallop[j];
                    }
                break;
            case 2:   // every pulse: open on the beat groups, closed in between
                for (int i = 0; i < len; ++i)
                    if (onPulse (i)) p[i] = start[i] ? 'D' : 't';
                break;
            case 3:   // a clash on the beat groups, jingles on the pulses
                for (int i = 0; i < len; ++i)
                    if (onPulse (i)) p[i] = start[i] ? 'D' : 'j';
                break;
            default:  // a ring at each beat group, open on the first
                for (int i = 0; i < len; ++i)
                    if (start[i]) p[i] = i == 0 ? 'D' : 'T';
                break;
        }
    }

    void hands (char* p) const
    {
        switch (mode (4))
        {
            case 1:   // snaps on the off-beat of each group
                for (int g = 0; g < len; ++g)
                    if (start[g])
                    {
                        const int e = groupEnd (g);
                        int mid = g + (e - g) / 2;
                        while (mid < e && ! onPulse (mid)) ++mid;
                        if (mid < e && mid > g) p[mid] = 'T';
                    }
                break;
            case 2:   // running: spoons and sticks
                for (int i = 0; i < len; ++i)
                    if (onPulse (i)) p[i] = start[i] ? 'T' : 'k';
                break;
            default:  // claps on the teks of the cycle; in the Gulf a second group answers in between
                for (int i = 0; i < len; ++i)
                {
                    const char u = skeleton[i];
                    if (u == 'T' || u == 'P' || u == 'S') p[i] = 'D';
                }
                if (sc.interlock)
                    for (int i = 0; i < len; ++i)
                        if (p[i] == '.' && onPulse (i) && ! isHit (skeleton[i]) && (i / pulse) % 2 == 1)
                            p[i] = 'T';
                break;
        }
    }

    /** Persian: no beat is left empty. An empty pulse right after a written dum gets a tom, the others
        a bak; from complexity 50 % every pulse is played. */
    void fillPulses (char* p, float cx)
    {
        if (d.instruments[0] < 0) return;
        const float amount = juce::jmin (1.0f, cx * 2.0f);
        bool afterDum = false;
        for (int i = 0; i < len; ++i)
        {
            if (! onPulse (i)) continue;
            if (p[i] != '.')
            {
                afterDum = isDum (p[i]) && ! isSmall (p[i]);
                continue;
            }
            if (chance (amount))
                p[i] = afterDum ? 'D' : 'T';
            afterDum = false;
        }
    }

    /** Ornaments between the strokes: tek-ka, the ka before a dum; Persian bak, the other hand and
        pelengs on every step; Indian te-ka after the bols. The cycle itself never moves. */
    void ornament (char* p, float cx)
    {
        if (d.instruments[0] < 0) return;
        for (int i = 0; i < len; ++i)
        {
            if (p[i] != '.') continue;
            const char next = skeleton[(i + 1) % len];

            if (sc.ornament == 2)
            {
                if (i > 0 && isHit (p[i - 1]) && ! isSmall (p[i - 1]) && chance (sc.density * cx))
                    p[i] = rng.nextBool() ? 's' : 'k';
                continue;
            }
            if (isDum (next) && ! isSmall (next) && chance (sc.pickup * (0.4f + cx)))
            {
                p[i] = 'k';                         // ka-DUM (the eshare)
                continue;
            }
            const bool persian = sc.ornament == 1;  // Persian: the in-between steps are as busy as the beats
            if (! chance (sc.density * cx * (onPulse (i) || persian ? 1.0f : 0.55f)))
                continue;
            if (persian)
            {
                const float r = rng.nextFloat();
                p[i] = r < 0.55f ? 't' : r < 0.82f ? 'k' : 'p';
            }
            else
            {
                p[i] = (i % 2) == 0 ? 't' : 'k';     // tek-ka: right hand on the even steps
            }
        }
    }

    /** Every second cycle: a few slaps, a short roll into a beat group, the daf's riz. */
    void vary (Cycle& cy, float cx)
    {
        auto* p = cy.p[0];
        for (int i = 1; i < len; ++i)
            if (p[i] == 'T' && ! start[i] && chance (sc.slap * (0.5f + cx)))
                p[i] = 'S';
        for (int g = 1; g <= len; ++g)
            if ((g == len || start[g]) && (p[g - 1] == '.' || isSmall (p[g - 1])) && chance (sc.roll * (0.3f + cx)))
                p[g - 1] = 'R';
        if (sc.ornament == 1 && cy.p[2][len - 1] == '.' && chance (sc.roll * cx))
            cy.p[2][len - 1] = 'R';
    }

    //==========================================================================
    /** A fill from step `from` to `to` (exclusive), the way the tradition does it. */
    void fill (Cycle& cy, int from, float cx, int kind, int to = -1)
    {
        if (to < 0) to = len;
        if (from >= to) return;

        if (kind == 2 && tihai (cy, from, cx))
            return;

        auto& drumP = cy.p[0];
        auto& bassP = cy.p[1];
        auto& frameP = cy.p[2];
        auto& metalP = cy.p[3];
        auto& handsP = cy.p[4];

        for (int i = from; i < to; ++i)
        {
            const bool beat = start[i] || i == from;
            const int n = (i - from) / juce::jmax (1, pulse);
            if (kind == 1)
            {
                // Riz: a dum, then a roll that grows into the next downbeat.
                drumP[i] = i == from ? 'D' : i == from + pulse ? 'R' : i == to - 1 ? 'T' : (i > from + pulse ? '-' : '.');
                frameP[i] = i == from ? 'D' : (has (2, 1) && i == from + pulse) ? 'R' : (i > from + pulse && i < to - 1 ? '-' : (i == to - 1 ? 'T' : '.'));
            }
            else
            {
                // Tek-ka stream, a dum on each beat group.
                drumP[i] = beat ? 'D' : onPulse (i - from) ? (n % 2 == 0 ? 'T' : 'K')
                                      : (cx > 0.6f ? (n % 2 == 0 ? 'k' : 't') : '.');
                frameP[i] = beat ? 'D' : onPulse (i - from) ? 'T' : '.';
            }
            bassP[i] = beat ? 'D' : (kind == 3 && onPulse (i)) ? 't' : '.';
            metalP[i] = beat ? 'D' : '.';
            handsP[i] = (beat && kind != 1) ? 'D' : '.';
        }
        if (kind == 3)
        {
            // Mallet and switch: the last beat group is a roll on the big drum.
            int lg = from;
            for (int i = from; i < to; ++i) if (start[i]) lg = i;
            if (lg < to - 1)
            {
                bassP[lg] = 'R';
                for (int i = lg + 1; i < to; ++i) bassP[i] = '-';
            }
        }
        drumP[to - 1] = drumP[to - 1] == '-' ? 'T' : drumP[to - 1];
    }

    /** A phrase played three times that lands on sam (the first step of the next cycle). */
    bool tihai (Cycle& cy, int from, float cx)
    {
        const int room = len - from;
        for (int k : { 4, 3, 2 })
            for (int gap : { pulse, 0 })
            {
                const int phrase = k * pulse + 1;
                const int span = 3 * phrase + 2 * gap - 1;       // the last stroke is the next sam
                if (span > room || (cx < 0.5f && k == 4)) continue;
                const int s = len - span;
                for (int r = 0; r < kParts; ++r)
                    for (int i = s; i < len; ++i) cy.p[r][i] = '.';
                for (int rep = 0; rep < 3; ++rep)
                    for (int j = 0; j < phrase; ++j)
                    {
                        const int i = s + rep * (phrase + gap) + j;
                        if (i >= len) break;
                        char c = '.';
                        if (j == 0 || j == phrase - 1) c = 'B';
                        else if (j % pulse == 0) c = ((j / pulse) % 2) == 1 ? 'T' : 'K';
                        else if (cx > 0.6f) c = 'k';
                        cy.p[0][i] = c;
                    }
                cy.p[3][s] = cy.p[3][s] == '.' && d.instruments[3] >= 0 ? 'D' : cy.p[3][s];
                return true;
            }
        return false;
    }

    /** The drum keeps the bare cycle, the others stop; a short pickup leads back in. */
    void breakdown (Cycle& cy, bool last, float cx)
    {
        for (int i = 0; i < len; ++i)
        {
            const char c = skeleton[i];
            cy.p[0][i] = isHit (c) && ! isSmall (c) ? c : '.';
            for (int r = 1; r < kParts; ++r)
                cy.p[r][i] = i == 0 ? 'D' : '.';
        }
        if (last)
            fill (cy, lastGroupStart() > 0 ? lastGroupStart() : fillStart (0.25f), cx, 0);
    }

    /** Everyone together on one stroke, then silence. */
    void finalHit (Cycle& cy, int at)
    {
        for (int r = 0; r < kParts; ++r)
            for (int i = at; i < len; ++i)
                cy.p[r][i] = i == at ? 'D' : '.';
    }

    void silence (Cycle& cy, std::initializer_list<int> roles, int from, int to)
    {
        for (int r : roles)
            for (int i = from; i < juce::jmin (to, len); ++i)
                cy.p[r][i] = '.';
    }
};
} // namespace

//==============================================================================
bool PatternData::isEmpty() const
{
    for (int r = 0; r < kParts; ++r)
        if (instruments[r] >= 0)
            for (int i = 0; i < totalSteps(); ++i)
                if (isHit (strokes[r][i]))
                    return false;
    return true;
}

KarvanDrum::KarvanDrum() : KarvanDevice (typeID)
{
    channel = 10;
    for (auto& l : levels) l = 1.0f;
    resetNotes();

    for (int p = 0; p < kPatterns; ++p)
    {
        PatternData d;
        d.seed = p + 1;
        applyStyle (d, juce::jmax (0, findStyle (kStartStyles[p])));
        generate (d);
        restore (p, d);
    }
}

void KarvanDrum::resetNotes()
{
    for (int i = 0; i < (int) notes.size(); ++i)
        for (int a = 0; a < kArticulations; ++a)
            for (int k = 0; k < kAlternates; ++k)
                notes[(size_t) i][(size_t) a][(size_t) k] = k == 0 ? defaultNote (i, a) : -1;
}

KitNotes KarvanDrum::kit() const
{
    KitNotes k {};
    for (size_t i = 0; i < notes.size(); ++i)
        for (size_t a = 0; a < (size_t) kArticulations; ++a)
            for (size_t x = 0; x < (size_t) kAlternates; ++x)
                k[i][a][x] = juce::jlimit (-1, 127, notes[i][a][x].load());
    return k;
}

void KarvanDrum::setKit (const KitNotes& k)
{
    for (size_t i = 0; i < notes.size(); ++i)
        for (size_t a = 0; a < (size_t) kArticulations; ++a)
            for (size_t x = 0; x < (size_t) kAlternates; ++x)
                notes[i][a][x] = juce::jlimit (-1, 127, k[i][a][x]);
}

std::vector<int> KarvanDrum::soundNotes (int instrument, int articulation) const
{
    std::vector<int> v;
    if (instrument < 0 || instrument >= (int) notes.size() || articulation < 0 || articulation >= kArticulations) return v;
    for (auto& n : notes[(size_t) instrument][(size_t) articulation])
        if (n.load() >= 0) v.push_back (n.load());
    return v;
}

void KarvanDrum::setSoundNotes (int instrument, int articulation, const std::vector<int>& v)
{
    if (instrument < 0 || instrument >= (int) notes.size() || articulation < 0 || articulation >= kArticulations) return;
    for (size_t x = 0; x < (size_t) kAlternates; ++x)
        notes[(size_t) instrument][(size_t) articulation][x] = x < v.size() ? juce::jlimit (0, 127, v[x]) : -1;
}

Setup KarvanDrum::setup() const
{
    Setup s;
    s.velocity  = juce::jlimit (1, 127, velocity.load());
    s.accent    = juce::jlimit (0.0f, 1.0f, accent.load());
    s.ornaments = juce::jlimit (0.0f, 1.0f, ornaments.load());
    s.humanize  = juce::jlimit (0.0f, 1.0f, humanize.load());
    s.roll      = juce::jlimit (4, 16, roll.load());
    for (int r = 0; r < kParts; ++r)
        s.levels[r] = juce::jlimit (0.0f, 1.0f, levels[(size_t) r].load());
    s.notes = kit();
    return s;
}

Setup KarvanDrum::playingSetup (const PatternData& d) const
{
    auto s = setup();
    s.velocity  = juce::jlimit (1, 127, juce::roundToInt (automated (pVelocity, (float) s.velocity)));
    s.accent    = juce::jlimit (0.0f, 1.0f, automated (pAccent, s.accent));
    s.ornaments = juce::jlimit (0.0f, 1.0f, automated (pOrnaments, s.ornaments));
    s.swing     = juce::jlimit (0.0f, 1.0f, automated (pSwing, d.swing));
    s.humanize  = juce::jlimit (0.0f, 1.0f, automated (pHumanize, s.humanize));
    s.roll      = juce::jlimit (4, 16, juce::roundToInt (automated (pRoll, (float) s.roll)));
    return s;
}

//==============================================================================
char KarvanDrum::strokeAt (const PatternData& d, int part, long long step)
{
    const char c = d.strokes[juce::jlimit (0, kParts - 1, part)][wrap (step, d.totalSteps())];
    return isStroke ((juce::juce_wchar) c) ? c : '.';
}

int KarvanDrum::articulationFor (int instrument, char letter)
{
    if (instrument < 0 || instrument >= kNumInstruments) return -1;
    auto ok = [instrument] (int a) { return soundName (instrument, a).isNotEmpty(); };
    const char* found = std::strchr (kArticulationLetters, upper (letter));
    if (found == nullptr || *found == 0) return -1;
    const int a = (int) (found - kArticulationLetters);
    if (ok (a)) return a;
    // Missing sounds fall back to the closest one; a missing shake or extra sound stays silent.
    if (a == 5 || a >= kRoll) return -1;
    if (a == 2 || a == 3 || a == 4) return ok (1) ? 1 : 0;
    return 0;
}

Stroke KarvanDrum::strokeNotes (const PatternData& d, const Setup& s, int part, long long step, double beatsPerMs)
{
    Stroke st;
    part = juce::jlimit (0, kParts - 1, part);
    const int inst = d.instruments[part];
    if (! d.on[part] || inst < 0 || inst >= kNumInstruments) return st;

    const char c = strokeAt (d, part, step);
    if (! isHit (c)) return st;
    const bool ghost = isSmall (c);
    if (ghost && noise (step, 300 + part) >= s.ornaments) return st;   // Ornaments thins the ghost notes out
    const char u = upper (c);

    const int total = d.totalSteps();
    const int inCycle = (int) (wrap (step, total) % juce::jmax (1, d.length));
    float vel = (float) s.velocity * s.levels[part] * (ghost ? 0.45f : 1.0f);
    if (inCycle == 0)                      vel *= 1.0f + 0.25f * s.accent;
    else if (d.isGroupStart (inCycle))    vel *= 1.0f + 0.12f * s.accent;
    else                                   vel *= 1.0f - 0.15f * s.accent;

    const double stepLen = d.stepBeats();
    const float jitter = s.humanize * noise (step, 11 + part) * 12.0f;          // ms, always late (never before the step)
    const double shift = (double) jitter * beatsPerMs;

    // A sound with several notes (tom1, tom2 ...) takes one of them, the same on every pass.
    auto noteFor = [&] (int a)
    {
        if (a < 0) return -1;
        const auto& alts = s.notes[(size_t) inst][(size_t) a];
        int count = 0;
        for (int x : alts) count += x >= 0 ? 1 : 0;
        if (count == 0) return -1;
        int pick = juce::jmin (count - 1, (int) (noise (step, 700 + part * 17 + a) * (float) count));
        for (int x : alts)
            if (x >= 0 && pick-- == 0) return x;
        return -1;
    };

    // A sound the kit has no note for plays the closest one it has (eshare, peleng, slap -> bak -> tom),
    // so a kit with only a few sounds still plays every stroke.
    auto playable = [&] (int a)
    {
        int note = noteFor (a);
        if (note < 0 && (a == 2 || a == 3 || a == 4)) note = noteFor (1);
        if (note < 0 && a >= 1 && a <= 4)             note = noteFor (a == 1 ? 2 : 0);
        return note;
    };

    auto add = [&] (char letter, double start, float v, double length)
    {
        const int a = articulationFor (inst, letter);
        const int note = playable (a);
        if (note < 0 || st.count >= kMaxHits) return;
        auto& h = st.hits[(size_t) st.count++];
        const float vary = (noise (step, 97 + part * 13 + st.count) - 0.5f) * 36.0f * s.humanize;
        h.part = part;
        h.pitch = juce::jlimit (0, 127, note);
        h.velocity = juce::jlimit (1, 127, juce::roundToInt (v * kArticulationGain[a] + vary));
        h.start = start + shift;
        h.length = juce::jmax (0.01, juce::jmin (0.2, length * 0.9));
    };

    switch (u)
    {
        case 'B': add ('D', 0, vel, stepLen); add ('T', 0, vel, stepLen); break;
        case 'H': add ('D', 0, vel, stepLen); add ('P', 0, vel, stepLen); break;
        case 'F':
        {
            if (noteFor (kFlam) >= 0) { add ('F', 0, vel, stepLen); break; }    // the kit has a recorded flam (the tombak's rip)
            const double flam = juce::jmin (18.0 * beatsPerMs, stepLen * 0.4);
            add ('K', 0, vel * 0.5f, flam);
            add ('T', flam, vel, stepLen - flam);
            break;
        }
        case 'R':
        {
            // A roll lasts its step and every '-' after it, and grows a little louder.
            long long n = 1;
            while (n < total && strokeAt (d, part, step + n) == '-') ++n;
            const double span = d.stepTime (step + n, s.swing) - d.stepTime (step, s.swing);
            if (noteFor (kRoll) >= 0)
            {
                // The kit has a recorded roll (the tombak's riz): one note that lasts the roll.
                add ('R', 0, vel, span);
                if (st.count > 0) st.hits[(size_t) st.count - 1].length = juce::jmax (0.01, span * 0.95);
                break;
            }
            const double every = 1.0 / (double) s.roll;
            const int count = juce::jlimit (1, kMaxHits, (int) std::floor (span / every + 1.0e-6));
            const bool twoHands = articulationFor (inst, 'K') == 2;
            for (int i = 0; i < count; ++i)
            {
                const float grow = 0.55f + 0.4f * (float) i / (float) juce::jmax (1, count - 1);
                add (twoHands && (i % 2) == 1 ? 'K' : 'T', i * every, vel * grow, every);
            }
            break;
        }
        default: add (u, 0, vel, stepLen); break;
    }
    return st;
}

void KarvanDrum::applyStyle (PatternData& d, int styleIndex)
{
    styleIndex = juce::jlimit (0, kNumStyles - 1, styleIndex);
    const auto& st = kStyles[styleIndex];
    d.style = styleIndex;
    d.setFromStyle (styleIndex);
    for (int r = 0; r < kParts; ++r)
    {
        d.instruments[r] = st.instruments[r][0] != 0 ? findInstrument (st.instruments[r]) : -1;
        d.on[r] = true;
    }
}

void KarvanDrum::generate (PatternData& d)
{
    Generator (d).run();
}

//==============================================================================
void KarvanDrum::play (int patternIndex, double fromPpq, double toPpq, double originPpq,
                            const Block& b, juce::MidiBuffer& out)
{
    auto& d = renderCache;
    fill (patterns[(size_t) patternIndex], d);
    const auto s = playingSetup (d);
    const bool mute = automated (pMute, muted.load() ? 1.0f : 0.0f) >= 0.5f;
    const int ch = juce::jlimit (1, 16, channel.load());
    const bool split = splitChannels.load();
    const double stepLen = d.stepBeats();
    const double beatsPerMs = b.bpm / 60000.0;
    const double from = fromPpq - originPpq, to = toPpq - originPpq;

    for (long long k = (long long) std::floor (from / stepLen) - 1;; ++k)
    {
        if ((double) k * stepLen >= to)
            break;
        const double local = d.stepTime (k, s.swing);
        if (local < from || local >= to)
            continue;
        currentStep = (int) wrap (k, d.totalSteps());
        if (mute)
            continue;

        const int offset = b.offsetFor (originPpq + local);
        const auto at = b.sampleCounter + offset;
        for (int part = 0; part < kParts; ++part)
        {
            const auto st = strokeNotes (d, s, part, k, beatsPerMs);
            const int pc = split ? (ch - 1 + part) % 16 + 1 : ch;
            for (int i = 0; i < st.count; ++i)
            {
                const auto& h = st.hits[(size_t) i];
                const auto on = at + (juce::int64) (h.start * b.samplesPerQuarter);
                const auto off = juce::jmax (on + 1, at + (juce::int64) ((h.start + h.length) * b.samplesPerQuarter));
                const auto msg = juce::MidiMessage::noteOn (pc, h.pitch, (juce::uint8) h.velocity);
                if (on == at) out.addEvent (msg, offset);
                else          schedule (on, msg);
                schedule (off, juce::MidiMessage::noteOff (pc, h.pitch));
            }
        }
    }
}

//==============================================================================
// Timeline
double KarvanDrum::patternBeats (int p) const
{
    auto& pat = patterns[(size_t) juce::jlimit (0, kPatterns - 1, p)];
    const int total = juce::jlimit (1, kMaxSteps, pat.length.load() * juce::jmax (1, pat.cycles.load()));
    return total * kResolutionBeats[juce::jlimit (0, kNumResolutions - 1, pat.resolution.load())];
}

const std::vector<timeline::Param>& KarvanDrum::getParams() const
{
    using timeline::Param;
    static const std::vector<Param> params {
        timeline::volumeParam(),
        Param { "velocity",  "Velocity",  1.0f, 127.0f, 1.0f,    1.0f, {},  false, {} },
        Param { "accent",    "Accent",    0.0f,   1.0f, 0.01f, 100.0f, "%", false, {} },
        Param { "ornaments", "Ornaments", 0.0f,   1.0f, 0.01f, 100.0f, "%", false, {} },
        Param { "swing",     "Swing",     0.0f,   1.0f, 0.01f, 100.0f, "%", false, {} },
        Param { "humanize",  "Humanize",  0.0f,   1.0f, 0.01f, 100.0f, "%", false, {} },
        Param { "roll",      "Roll",      4.0f,  16.0f, 1.0f,    1.0f, "/beat", false, {} },
        Param { "mute",      "Mute",      0.0f,   1.0f, 1.0f,    1.0f, {},  true, {} } };
    return params;
}

//==============================================================================
// Editing
PatternData KarvanDrum::snapshot (int p) const
{
    PatternData d;
    fill (patterns[(size_t) juce::jlimit (0, kPatterns - 1, p)], d);
    return d;
}

void KarvanDrum::restore (int p, const PatternData& d)
{
    auto& dst = patterns[(size_t) juce::jlimit (0, kPatterns - 1, p)];
    d.writeTo (dst);
    for (int r = 0; r < kParts; ++r)
    {
        dst.instruments[(size_t) r] = juce::jlimit (-1, kNumInstruments - 1, d.instruments[r]);
        dst.on[(size_t) r] = d.on[r];
        for (int i = 0; i < kMaxSteps; ++i)
            dst.strokes[(size_t) r][(size_t) i] = isStroke ((juce::juce_wchar) d.strokes[r][i]) ? d.strokes[r][i] : '.';
    }
}

void KarvanDrum::applyStyle (int p, int style)
{
    auto d = snapshot (p);
    applyStyle (d, style);
    generate (d);
    restore (p, d);
}

void KarvanDrum::regenerate (int p)
{
    auto d = snapshot (p);
    generate (d);
    restore (p, d);
}

void KarvanDrum::generateNew (int p, juce::Random& rng)
{
    patterns[(size_t) juce::jlimit (0, kPatterns - 1, p)].seed = 1 + rng.nextInt (999999);
    regenerate (p);
}

void KarvanDrum::vary (int p, juce::Random& rng)
{
    auto d = snapshot (p);
    if (d.isEmpty()) return;
    const auto& st = kStyles[d.style];
    const int skelLen = (int) std::strlen (st.skeleton);
    for (int r : { 0, 2 })
        for (int i = 0; i < d.totalSteps(); ++i)
        {
            const int inCycle = i % juce::jmax (1, d.length);
            if (inCycle < skelLen && isHit (st.skeleton[inCycle]) && ! isSmall (st.skeleton[inCycle]))
                continue;                                     // the cycle itself stays
            auto& c = d.strokes[r][i];
            const float x = rng.nextFloat();
            if (c == '.' && x < 0.12f)          c = rng.nextBool() ? 't' : 'k';
            else if (isSmall (c) && x < 0.2f)   c = '.';
            else if (c == 'T' && x < 0.1f)      c = 'S';
            else if (c == '.' && x < 0.16f && d.isGroupStart ((inCycle + 1) % juce::jmax (1, d.length))) c = 'R';
        }
    restore (p, d);
}

void KarvanDrum::clearPattern (int p)
{
    auto d = snapshot (p);
    for (auto& part : d.strokes)
        for (auto& c : part) c = '.';
    restore (p, d);
}

void KarvanDrum::shiftPattern (int p, int direction)
{
    const auto d = snapshot (p);
    auto out = d;
    const int n = d.totalSteps();
    for (int r = 0; r < kParts; ++r)
        for (int i = 0; i < n; ++i)
            out.strokes[r][wrap (i + direction, n)] = d.strokes[r][i];
    restore (p, out);
}

void KarvanDrum::setEnsemble (int p, const juce::String& preset)
{
    auto& pat = patterns[(size_t) juce::jlimit (0, kPatterns - 1, p)];
    const auto s = preset.trim().toLowerCase();
    for (int r = 0; r < kParts; ++r)
    {
        bool on = s == "full";
        if (s == "drums")      on = r == 0 || r == 1;
        if (s == "percussion") on = r >= 2;
        if (s == kRoleIds[r])  on = true;
        pat.on[(size_t) r] = on;
    }
}

juce::File KarvanDrum::writeMidiFile (int p, double bpm, const juce::File& file) const
{
    constexpr int ppq = 960;
    const auto d = snapshot (p);
    auto s = setup();
    s.swing = d.swing;
    const int total = d.totalSteps();
    const double length = total * d.stepBeats();
    const int ch = juce::jlimit (1, 16, channel.load());
    bpm = juce::jmax (1.0, bpm);

    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / bpm)), 0);
    for (int k = 0; k < total; ++k)
    {
        const double t = d.stepTime (k, s.swing);
        for (int part = 0; part < kParts; ++part)
        {
            const auto st = strokeNotes (d, s, part, k, bpm / 60000.0);
            const int pc = splitChannels.load() ? (ch - 1 + part) % 16 + 1 : ch;
            for (int i = 0; i < st.count; ++i)
            {
                const auto& h = st.hits[(size_t) i];
                const double on = t + h.start;
                if (on >= length) continue;
                seq.addEvent (juce::MidiMessage::noteOn (pc, h.pitch, (juce::uint8) h.velocity), on * ppq);
                seq.addEvent (juce::MidiMessage::noteOff (pc, h.pitch), juce::jmin (length, on + h.length) * ppq);
            }
        }
    }
    seq.addEvent (juce::MidiMessage::endOfTrack(), length * ppq);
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
void KarvanDrum::saveState (juce::XmlElement& e) const
{
    Device::saveState (e);
    e.setAttribute ("selected", selectedPattern.load());
    e.setAttribute ("muted", muted.load());
    e.setAttribute ("velocity", velocity.load());
    e.setAttribute ("accent", (double) accent.load());
    e.setAttribute ("ornaments", (double) ornaments.load());
    e.setAttribute ("humanize", (double) humanize.load());
    e.setAttribute ("roll", roll.load());
    e.setAttribute ("split", splitChannels.load());
    juce::StringArray lv;
    for (auto& l : levels) lv.add (juce::String (l.load(), 3));
    e.setAttribute ("levels", lv.joinIntoString (","));

    // Only the instruments whose notes were changed: per sound its notes joined by '/', -1 = none.
    for (int i = 0; i < kNumInstruments; ++i)
    {
        juce::StringArray n;
        bool changed = false;
        for (int a = 0; a < kArticulations; ++a)
        {
            const auto v = soundNotes (i, a);
            changed = changed || v.size() != (defaultNote (i, a) >= 0 ? 1u : 0u) || (! v.empty() && v[0] != defaultNote (i, a));
            juce::StringArray alts;
            for (int x : v) alts.add (juce::String (x));
            n.add (alts.isEmpty() ? juce::String ("-1") : alts.joinIntoString ("/"));
        }
        if (changed)
        {
            auto* ne = e.createNewChildElement ("Notes");
            ne->setAttribute ("instrument", kInstruments[i].id);
            ne->setAttribute ("notes", n.joinIntoString (","));
        }
    }

    for (int p = 0; p < kPatterns; ++p)
    {
        const auto d = snapshot (p);
        auto* pe = e.createNewChildElement ("Pattern");
        d.saveTo (*pe);
        juce::StringArray inst;
        juce::String on;
        for (int r = 0; r < kParts; ++r)
        {
            inst.add (d.instruments[r] >= 0 ? juce::String (kInstruments[d.instruments[r]].id) : juce::String());
            on << (d.on[r] ? "1" : "0");
            pe->setAttribute ("part" + juce::String (r), juce::String (d.strokes[r], (size_t) d.totalSteps()));
        }
        pe->setAttribute ("instruments", inst.joinIntoString (","));
        pe->setAttribute ("on", on);
    }
}

void KarvanDrum::loadState (const juce::XmlElement& e)
{
    Device::loadState (e);
    selectedPattern = juce::jlimit (0, kPatterns - 1, e.getIntAttribute ("selected", 0));
    muted         = e.getBoolAttribute ("muted", false);
    velocity      = juce::jlimit (1, 127, e.getIntAttribute ("velocity", 110));
    accent        = (float) juce::jlimit (0.0, 1.0, e.getDoubleAttribute ("accent", 0.0));
    ornaments     = (float) juce::jlimit (0.0, 1.0, e.getDoubleAttribute ("ornaments", 1.0));
    humanize      = (float) juce::jlimit (0.0, 1.0, e.getDoubleAttribute ("humanize", 0.0));
    roll          = juce::jlimit (4, 16, e.getIntAttribute ("roll", 8));
    splitChannels = e.getBoolAttribute ("split", false);
    const auto lv = juce::StringArray::fromTokens (e.getStringAttribute ("levels", "1,1,1,1,1"), ",", {});
    for (int r = 0; r < kParts; ++r)
        levels[(size_t) r] = (float) juce::jlimit (0.0, 1.0, r < lv.size() ? lv[r].getDoubleValue() : 1.0);

    resetNotes();
    for (auto* ne : e.getChildWithTagNameIterator ("Notes"))
    {
        const int i = findInstrument (ne->getStringAttribute ("instrument"));
        const auto n = juce::StringArray::fromTokens (ne->getStringAttribute ("notes"), ",", {});
        if (i >= 0)
            for (int a = 0; a < kArticulations && a < n.size(); ++a)
            {
                std::vector<int> v;
                for (auto& x : juce::StringArray::fromTokens (n[a], "/", {}))
                    if (x.getIntValue() >= 0 && x.trim().isNotEmpty()) v.push_back (x.getIntValue());
                setSoundNotes (i, a, v);
            }
    }

    int p = 0;
    for (auto* pe : e.getChildWithTagNameIterator ("Pattern"))
    {
        if (p >= kPatterns) break;
        PatternData d;
        d.loadFrom (*pe);
        applyStyle (d, d.style);          // the style's instruments, unless the pattern names its own
        d.loadFrom (*pe);
        const auto inst = juce::StringArray::fromTokens (pe->getStringAttribute ("instruments"), ",", {});
        const auto on = pe->getStringAttribute ("on", "11111");
        for (int r = 0; r < kParts; ++r)
        {
            if (pe->hasAttribute ("instruments"))
                d.instruments[r] = r < inst.size() ? findInstrument (inst[r]) : -1;
            d.on[r] = r >= on.length() || on[r] != '0';
            const auto s = pe->getStringAttribute ("part" + juce::String (r));
            for (int i = 0; i < kMaxSteps; ++i)
                d.strokes[r][i] = i < s.length() ? (char) s[i] : '.';
        }
        restore (p, d);
        ++p;
    }
}
} // namespace sp
