#include "KarvanMelody.h"
#include "KarvanPhrases.h"

namespace sp
{
using namespace karvan;
using namespace karvan::mel;

namespace
{
bool isUpper (char c) { return c >= 'A' && c <= 'Z'; }
bool isHit (char c)   { return c != '.' && c != '-' && c != 0; }

int floorDiv (int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

/** The nearest key, half-way rounded up: a koron (half-flat) is the natural note lowered. */
int nearest (double semitones) { return (int) std::floor (semitones + 0.5); }

const Mode& modeOf (const PatternData& d) { return kModes[juce::jlimit (0, kNumModes - 1, d.mode)]; }

/** The degree closest to a fifth above the tonic (a fourth if the mode has no fifth). */
int fifthOf (const Mode& m)
{
    for (int i = 0; i < m.count; ++i)
        if (std::abs (m.cents[i] - 700.0f) < 60.0f) return i;
    return juce::jmin (3, m.count - 1);
}

/** A moving degree (Mode::moving) sounds higher going up than coming down: the semitones to add to
    its written pitch, by the part's next different note (none: coming down). */
double movingShift (const PatternData& d, int part, int at, int degree)
{
    const auto& m = modeOf (d);
    const int count = juce::jmax (1, m.count);
    const int idx = degree - floorDiv (degree, count) * count;
    if (m.moving < 0 || idx != m.moving) return 0.0;
    const int total = d.totalSteps();
    for (int i = 1; i < total; ++i)
    {
        const int k = (at + i) % total;
        if (isOnset (d.events[part][k]) && d.degrees[part][k] != degree)
            return ((d.degrees[part][k] > degree ? m.up : m.down) - m.cents[idx]) / 100.0;
    }
    return (m.down - m.cents[idx]) / 100.0;
}

void fill (const karvan::mel::Pattern& src, PatternData& d)
{
    d.readFrom (src);
    d.mode = src.mode.load();
    for (int r = 0; r < kParts; ++r)
    {
        d.instruments[r] = src.instruments[(size_t) r].load();
        d.on[r] = src.on[(size_t) r].load();
        for (int i = 0; i < kMaxSteps; ++i)
        {
            d.events[r][i]    = (char) src.events[(size_t) r][(size_t) i].load();
            d.degrees[r][i]   = src.degrees[(size_t) r][(size_t) i].load();
            d.ornaments[r][i] = (char) src.ornaments[(size_t) r][(size_t) i].load();
        }
    }
}

//==============================================================================
/** Writes the four parts by the melodic rules of the style's tradition. */
class Generator
{
public:
    explicit Generator (PatternData& data)
        : d (data),
          st (kStyles[juce::jlimit (0, kNumStyles - 1, data.style)]),
          mode (modeOf (data)),
          sc (schoolFor (st.region)),
          rng ((juce::int64) data.seed * 6151 + data.style * 97 + data.mode * 31 + 5)
    {
        len = juce::jlimit (1, kMaxSteps, d.length);
        cycles = 1;
        for (int c : kCycleChoices)
            if (c <= d.cycles && c * len <= kMaxSteps) cycles = c;
        d.cycles = cycles;
        pulse = d.pulse();
        n = juce::jmax (1, mode.count);
        lo = -2;
        hi = n + 4;
        fifth = fifthOf (mode);
        int pos = 0;
        for (int g = 0; g < d.numGroups && pos < len; ++g)
        {
            start[pos] = true;
            pos += juce::jmax (1, d.groups[g]);
        }
        start[0] = true;
        const int sl = (int) std::strlen (st.skeleton);
        for (int i = 0; i < len; ++i)
            skeleton[i] = i < sl ? st.skeleton[i] : '.';
    }

    void run()
    {
        for (int r = 0; r < kParts; ++r)
            for (int i = 0; i < kMaxSteps; ++i)
            {
                d.events[r][i] = '.';
                d.degrees[r][i] = 0;
                d.ornaments[r][i] = '.';
            }

        const auto section = (Section) juce::jlimit (0, kNumSections - 1, d.section);
        float cx = juce::jlimit (0.0f, 1.0f, d.complexity);
        if (section == Section::Variation) cx = juce::jmin (1.0f, cx + 0.25f);

        // The lead: learned phrases where MelodyLab has a model of the mode (the Persian dastgahs),
        // else phrases that ask (end away from home) and answer (end on the stop note).
        // Dance and song styles (the song kind) play motifs from the songs instead.
        int cur = startDegree (section == Section::Variation);
        const bool songLead = learned != nullptr && song != nullptr && songMelody (*learned, *song);
        if (learned != nullptr && ! songLead)
            learnedLead (*learned);
        for (int c = 0; c < cycles && learned == nullptr; ++c)
        {
            const int off = c * len;
            if (cycles == 1)
            {
                const int half = halfway();
                cur = phrase (off, 0, half, questionTarget(), cx, cur);
                cur = phrase (off, half, len, answerTarget(), cx, cur);
            }
            else
            {
                const bool answer = (c % 2) == 1 || c == cycles - 1;
                cur = phrase (off, 0, len, answer ? answerTarget() : questionTarget(), cx, cur);
            }
        }
        ornamentAll (0, cx);

        // The section shapes the lead.
        const int last = (cycles - 1) * len;
        switch (section)
        {
            case Section::Groove: case Section::Variation: break;
            case Section::Fill:   runTo (0, last + fillStart (cx > 0.55f ? 0.5f : 0.25f), last + len, cx); break;
            case Section::Break:  breakdown (cx); break;
            case Section::Intro:  intro(); break;
            case Section::Ending: ending (cx); break;
        }

        second (cx);
        accompaniment (cx);
        bass (cx);

        // The others follow the section.
        if (section == Section::Break)
            for (int r = 1; r < kParts; ++r)
                keepOnlyCycleStarts (r);
        if (section == Section::Ending)
            finalChord();
        if (section == Section::Intro)
            silence (1, 0, introEntry());

        for (int r = 0; r < kParts; ++r)
            if (d.instruments[r] < 0)
                silence (r, 0, kMaxSteps);
    }

private:
    PatternData& d;
    const Style& st;
    const Mode& mode;
    const PhraseModel* learned = phraseModel (mode.id);   // the phrases learned for this mode, if any
    const SongModel* song = songModel (st.id);            // the songs learned for this style (song kind), if any
    const karvan::mel::School& sc;
    juce::Random rng;
    int len = 16, cycles = 1, pulse = 2, n = 7, lo = -2, hi = 11, fifth = 4;
    bool start[kMaxSteps] {};
    char skeleton[kMaxSteps] {};

    bool chance (float p) { return rng.nextFloat() < p; }
    bool onPulse (int i) const { return i % pulse == 0; }
    int  total() const { return cycles * len; }
    const Instrument* instrument (int role) const { return d.instruments[role] >= 0 ? &kInstruments[d.instruments[role]] : nullptr; }

    int halfway() const
    {
        int best = len / 2, dist = len;
        for (int i = 1; i < len; ++i)
            if (start[i] && std::abs (i - len / 2) < dist) { best = i; dist = std::abs (i - len / 2); }
        return best;
    }

    int fillStart (float fraction) const
    {
        int s = 0;
        for (int i = 0; i < len; ++i)
            if (start[i] && (float) (len - i) >= (float) len * fraction - 1.0e-3f)
                s = i;
        return s;
    }

    int startDegree (bool high) const
    {
        const int base = mode.seyir == 0 ? 0 : mode.seyir == 1 ? juce::jmax (mode.shahed, fifth) + 2 : mode.shahed;
        return juce::jlimit (lo, hi, base + (high ? 2 : 0));
    }

    /** Where the music comes home: the learned model's final, else the mode's stop note. */
    int home() const { return learned != nullptr ? degreeOf (learned->home) : mode.ist; }
    int answerTarget() const { return home(); }
    int questionTarget() const
    {
        if (mode.shahed != mode.ist) return mode.shahed;
        return mode.seyir == 0 ? fifth : juce::jmin (2, n - 1);
    }

    bool skipped (int degree, int dir) const
    {
        const int idx = degree - floorDiv (degree, n) * n;
        const unsigned mask = dir > 0 ? mode.skipUp : mode.skipDown;
        return (mask >> idx & 1u) != 0;
    }

    /** The next note: a step or a leap, pulled toward the phrase's goal as the phrase goes on. */
    int nextDegree (int cur, int target, float progress)
    {
        int next;
        if (chance (0.25f + 0.6f * progress) && cur != target)
        {
            next = cur + (target > cur ? 1 : -1);
        }
        else
        {
            const int dir = rng.nextBool() ? 1 : -1;
            const int size = chance (sc.step) ? 1 : 2 + rng.nextInt (juce::jmax (1, sc.leap - 1));
            next = cur + dir * size;
            if (next > hi) next = cur - size;
            if (next < lo) next = cur + size;
        }
        const int dir = next >= cur ? 1 : -1;
        for (int guard = 0; guard < 3 && skipped (next, dir); ++guard)
            next += dir;                                      // a raga leaves this degree out
        if (next == cur && chance (0.6f))
            next += rng.nextBool() ? 1 : -1;
        return juce::jlimit (lo, hi, next);
    }

    void put (int role, int at, char ev, int degree, char ornament = '.')
    {
        if (at < 0 || at >= kMaxSteps) return;
        d.events[role][at] = ev;
        d.degrees[role][at] = degree;
        d.ornaments[role][at] = ornament;
    }

    void hold (int role, int from, int to)
    {
        for (int i = from; i < to && i < kMaxSteps; ++i)
        {
            d.events[role][i] = '-';
            d.degrees[role][i] = 0;
            d.ornaments[role][i] = '.';
        }
    }

    //==========================================================================
    // The learned lead (KarvanPhrases.h).

    /** The phrases of the pattern in steps [a, b): one per cycle, or per 2 or 4 short cycles; a long
        single cycle asks and answers in two halves. */
    std::vector<std::pair<int, int>> phraseSpans() const
    {
        const int eighths = len / juce::jmax (1, pulse);
        if (cycles == 1)
        {
            const int h = halfway();
            if (eighths >= 16 && h > 0) return { { 0, h }, { h, len } };
            return { { 0, len } };
        }
        int per = cycles;
        for (int c : kCycleChoices)
            if (c <= cycles && cycles % c == 0 && c * eighths >= 10) { per = c; break; }
        std::vector<std::pair<int, int>> spans;
        for (int c = 0; c < cycles; c += per)
            spans.push_back ({ c * len, (c + per) * len });
        return spans;
    }

    /** Where a phrase's last note falls: the last beat group of the span (it is held to the end). */
    int goalOf (int a, int b) const
    {
        int goal = a;
        for (int i = a + 1; i < b; ++i) if (start[i % len]) goal = i;
        if (goal == a) goal = juce::jmax (a + 1, b - juce::jmax (pulse, (b - a) / 3));
        return juce::jmin (goal, b - 1);
    }

    /** The learned bar rhythms that fit the pattern: the style's own (Reng, Zarbi 2/4), else the
        6/8 songs' for a 6/8 style; nullptr if none (the length chain plays). */
    const BarRhythm* barRhythmFor (const PhraseModel& model) const
    {
        auto fits = [&] (const BarRhythm& r)
        {
            if (r.empty()) return false;
            const int bar = r.eighths * pulse, cellLength = r.cells.items.front().first.length();
            return bar > 0 && len % bar == 0 && cellLength > 0 && bar % cellLength == 0;
        };
        if (const auto* style = styleModel (st.id); style != nullptr && fits (style->rhythm))
            return &style->rhythm;
        if (juce::String (st.meter).startsWith ("6/8") && fits (model.sixEight))
            return &model.sixEight;
        return nullptr;
    }

    /** Onsets from learned bars; the phrase's last bar from their phrase endings. */
    std::vector<int> barOnsets (PhraseWriter& writer, const BarRhythm& rhythm, int a, int b) const
    {
        std::vector<int> out;
        const int bar = rhythm.eighths * pulse, bars = (b - a) / bar;
        for (int k = 0; k < bars; ++k)
        {
            const auto cell = writer.cell (rhythm, bars > 1 && k == bars - 1);
            const int every = cell.isEmpty() ? bar : bar / cell.length();
            for (int e = 0; e < cell.length(); ++e)
                if (cell[e] == 'x') out.push_back (a + k * bar + e * every);
        }
        if (out.empty() || out.front() != a) out.insert (out.begin(), a);   // the phrase starts with the span
        return out;
    }

    /** Onsets from the radif's note lengths (each given the one before); one median note is an
        eighth (a quarter at low complexity). The radif's long holds are cut to a half note (in a
        loop they sound empty). The last note falls on the goal. */
    std::vector<int> chainOnsets (PhraseWriter& writer, int a, int b, float cx) const
    {
        const int goal = goalOf (a, b);
        const double unit = pulse * (cx < 0.3f ? 2.0 : 1.0);
        std::vector<int> out { a };
        float length = -1.0f;
        for (int at = a;;)
        {
            length = writer.length (length);
            at += juce::jlimit (1, 4 * pulse, juce::roundToInt (length * unit));
            if (at >= goal) break;
            out.push_back (at);
        }
        if (goal > out.back()) out.push_back (goal);
        return out;
    }

    /** Makes the notes and the onsets the same count: a long note is split, or a note before the
        cadence is left out; extra onsets are joined to the note before. */
    void fitPhrase (std::vector<int>& line, std::vector<int>& onsets) const
    {
        while (line.size() > onsets.size())
        {
            int longest = -1, size = 1;
            for (size_t i = 0; i + 1 < onsets.size(); ++i)
                if (onsets[i + 1] - onsets[i] > size) { longest = (int) i; size = onsets[i + 1] - onsets[i]; }
            if (longest >= 0)
                onsets.insert (onsets.begin() + longest + 1, onsets[(size_t) longest] + size / 2);
            else if (line.size() > 4)
                line.erase (line.end() - 4);
            else
                line.erase (line.begin());
        }
        while (onsets.size() > line.size())
        {
            if (onsets.size() <= 2) { onsets.pop_back(); continue; }
            size_t shortest = 1;
            for (size_t i = 2; i + 1 < onsets.size(); ++i)
                if (onsets[i + 1] - onsets[i] < onsets[shortest + 1] - onsets[shortest]) shortest = i;
            onsets.erase (onsets.begin() + (std::ptrdiff_t) shortest);
        }
    }

    /** The mode degree of a pitch in cents above the tonic. */
    int degreeOf (int cents) const
    {
        const int oct = floorDiv (cents, 1200), pc = cents - oct * 1200;
        int best = 0;
        for (int i = 1; i < n; ++i)
            if (std::abs (mode.cents[i] - (float) pc) < std::abs (mode.cents[best] - (float) pc)) best = i;
        if (std::abs (1200.0f - (float) pc) < std::abs (mode.cents[best] - (float) pc)) return (oct + 1) * n;
        return oct * n + best;
    }

    /** The lead from the phrases learned from the radif: each phrase is drawn from the model and
        laid on its rhythm; the last one ends on the mode's home. */
    void learnedLead (const PhraseModel& model)
    {
        const float cx = juce::jlimit (0.0f, 1.0f, d.complexity);
        PhraseWriter writer (model, rng);
        std::vector<int> previous;
        int near = model.home, late = 0;
        const auto spans = phraseSpans();
        const auto* bars = barRhythmFor (model);
        const int unit = pulse * (cx < 0.3f ? 2 : 1);   // steps per median note (as chainOnsets)
        for (size_t p = 0; p < spans.size(); ++p)
        {
            const int a = spans[p].first + late, b = spans[p].second;
            auto onsets = bars != nullptr ? barOnsets (writer, *bars, a, b) : chainOnsets (writer, a, b, cx);
            auto line = writer.phrase ((int) onsets.size(), near, previous, p + 1 == spans.size());
            if (line.empty()) line.push_back (model.home);
            fitPhrase (line, onsets);
            for (size_t k = 0; k < line.size(); ++k)
            {
                const int at = onsets[k], until = k + 1 < onsets.size() ? onsets[k + 1] : b;
                put (0, at, onPulse (at) ? 'N' : 'n', degreeOf (line[k]));
                hold (0, at + 1, until);
            }
            previous = line;
            near = line.back();
            if (p + 1 < spans.size())
                late = restAfter (writer.rest() * (float) unit, onsets.back(), b, spans[p + 1], bars != nullptr ? bars->eighths * pulse : 0);
        }
    }

    /** The measured silence after a phrase (`steps`): first taken from the end of its last note (at
        `last`, held to `end`; it keeps one step); the rest delays the next phrase (`next`), by whole
        bars of `bar` steps on a bar rhythm (0: by steps). The next phrase keeps half its span at least.
        Returns the delay. */
    int restAfter (float steps, int last, int end, std::pair<int, int> next, int bar)
    {
        const int rest = juce::roundToInt (steps);
        const int cut = juce::jlimit (0, juce::jmax (0, end - last - 1), rest);
        for (int i = end - cut; i < end; ++i) put (0, i, '.', 0);
        int late = rest - cut;
        const int room = (next.second - next.first) / 2;
        if (bar > 0) late = juce::jmin ((late + bar - 1) / bar, room / bar) * bar;
        return juce::jlimit (0, juce::jmax (0, room), late);
    }

    /** The lead of a song style: one motif per bar, in 4-bar blocks (SongWriter). A beat is a dotted
        quarter in 6/8 groups (grid 6), else a quarter; a bar longer than the pattern is cut to fit.
        The last bar ends on a measured block end (Ending adds its cadence later). False if no
        measured bar fits the pattern (the radif's phrases play). */
    bool songMelody (const PhraseModel& model, const SongModel& s)
    {
        const auto* style = styleModel (st.id);
        const int beat = (s.grid == 6 ? 3 : 2) * pulse;
        int beats = style != nullptr ? style->barBeats : 4;
        while (beats > 1 && total() < beats * beat) beats /= 2;
        const int bar = beats * beat, count = total() / bar;
        if (count < 1) return false;
        SongWriter writer (model, s, beats, rng);
        if (! writer.usable()) return false;

        struct Note { int at, degree; char ornament; };
        std::vector<Note> notes;
        const auto bars = writer.bars (count, false);
        for (int b = 0; b < (int) bars.size(); ++b)
        {
            const auto& [onsets, pitches, chromatic] = bars[(size_t) b];
            for (size_t k = 0; k < juce::jmin (onsets.size(), pitches.size()); ++k)
            {
                const int at = b * bar + juce::roundToInt ((double) onsets[k] * beat / s.grid);
                if (! notes.empty() && at <= notes.back().at) continue;   // a coarser grid than the cell's
                // A chromatic lower neighbour: a semitone under the degree above ('l').
                notes.push_back (chromatic[k] ? Note { at, degreeOf (pitches[k] + 100) - 1, 'l' }
                                              : Note { at, degreeOf (pitches[k]), '.' });
            }
        }
        for (size_t k = 0; k < notes.size(); ++k)
        {
            const int until = k + 1 < notes.size() ? notes[k + 1].at : total();
            put (0, notes[k].at, onPulse (notes[k].at) ? 'N' : 'n', notes[k].degree, notes[k].ornament);
            hold (0, notes[k].at + 1, until);
        }
        return ! notes.empty();
    }

    //==========================================================================
    /** One phrase of the lead in [a, b) of the cycle at `off`; ends held on `target`. Returns the last note. */
    int phrase (int off, int a, int b, int target, float cx, int cur)
    {
        // The goal sits on the last beat group of the phrase and is held to its end.
        int goal = a;
        for (int i = a + 1; i < b; ++i) if (start[i]) goal = i;
        if (goal == a) goal = juce::jmax (a + 1, b - juce::jmax (pulse, (b - a) / 3));
        goal = juce::jmin (goal, b - 1);

        // The first beat group may come back as a sequence, a degree higher or lower.
        int firstEnd = a + 1;
        while (firstEnd < goal && ! start[firstEnd]) ++firstEnd;
        const bool sequence = firstEnd < goal && chance (sc.sequence * (0.5f + 0.5f * cx));
        const int shift = rng.nextBool() ? 1 : -1;

        for (int i = a; i < goal; ++i)
        {
            if (sequence && i >= firstEnd)
            {
                // The same rhythm and shape as the first group, moved by a degree per group.
                int g = 0, groupStart = a;
                for (int j = firstEnd; j <= i; ++j) if (start[j]) { ++g; groupStart = j; }
                const int src = a + (i - groupStart);
                if (src < firstEnd)
                {
                    const char ev = d.events[0][off + src];
                    if (isHit (ev))
                    {
                        cur = juce::jlimit (lo, hi, d.degrees[0][off + src] + g * shift);
                        put (0, off + i, ev, cur);
                    }
                    else if (ev == '-')
                        hold (0, off + i, off + i + 1);
                    continue;
                }
            }

            const char k = skeleton[i];
            const bool strong = isHit (k) && isUpper (k);
            const bool note = i == a
                           || (strong && chance (0.9f))
                           || (! strong && onPulse (i) && chance (sc.density * (0.35f + 0.6f * cx)))
                           || (! onPulse (i) && chance (sc.density * cx * 0.35f));
            if (! note)
            {
                // Between notes the one before rings on.
                if (i > a && d.events[0][off + i - 1] != '.') hold (0, off + i, off + i + 1);
                continue;
            }
            const float progress = (float) (i - a) / (float) juce::jmax (1, goal - a);
            int next = i == a && a == 0 && off == 0 ? cur : nextDegree (cur, target, progress);
            if (start[i] && std::abs (next - mode.shahed) <= 2 && chance (0.35f))
                next = mode.shahed;                           // lean on the shahed on the beat
            cur = next;
            put (0, off + i, onPulse (i) ? 'N' : 'n', cur);
        }
        // Land on the goal, approached by a step if the line is far away.
        if (std::abs (cur - target) > 2 && goal - 1 > a && onPulse (goal - 1) == false)
            put (0, off + goal - 1, 'n', target + (cur > target ? 1 : -1));
        put (0, off + goal, 'N', target);
        hold (0, off + goal + 1, off + b);
        return target;
    }

    void ornamentAll (int role, float cx)
    {
        const auto* in = instrument (role);
        const juce::String kinds (sc.ornaments);
        for (int i = 0; i < total(); ++i)
        {
            if (! isHit (d.events[role][i]) || d.ornaments[role][i] == 'l') continue;   // a chromatic neighbour stays
            int length = 1;
            while (i + length < total() && d.events[role][i + length] == '-') ++length;
            const bool longNote = length >= 2;
            char o = '.';
            if (longNote && in != nullptr && in->tremolo && kinds.containsChar ('r') && chance (0.45f))
                o = 'r';
            else if (chance (sc.ornament * (0.3f + 0.7f * cx)))
            {
                juce::String options;
                for (auto c : kinds)
                {
                    if (c == 'r' && (in == nullptr || ! in->tremolo || ! longNote)) continue;
                    if (c == 't' && ! longNote) continue;
                    options << juce::String::charToString (c);
                }
                if (options.isNotEmpty())
                    o = (char) options[rng.nextInt (options.length())];
            }
            d.ornaments[role][i] = o;
        }
    }

    /** A fast stepwise run that lands home: up to the octave or down to the tonic. */
    void runTo (int role, int from, int to, float cx)
    {
        if (from >= to) return;
        int cur = 0;
        for (int i = from; i >= 0; --i)
            if (isHit (d.events[role][i])) { cur = d.degrees[role][i]; break; }
        const int home = cur > n / 2 ? n : 0;
        const int every = cx > 0.6f || pulse == 1 ? 1 : pulse;
        const int notes = juce::jmax (1, (to - from + every - 1) / every);
        for (int k = 0, i = from; i < to; ++i)
        {
            if ((i - from) % every != 0) { hold (role, i, i + 1); continue; }
            const int left = notes - 1 - k++;
            const int degree = home + (cur > home ? 1 : -1) * juce::jmin (left, std::abs (cur - home));
            put (role, i, (i - from) == 0 || start[i % len] ? 'N' : 'n', degree);
        }
    }

    void breakdown (float cx)
    {
        for (int c = 0; c < cycles; ++c)
        {
            const int off = c * len;
            const int keep = d.degrees[0][off];
            silence (0, off, off + len);
            int g = 1;
            while (g < len && ! start[g]) ++g;
            put (0, off, 'N', c == 0 ? keep : questionTarget());
            hold (0, off + 1, off + g);
        }
        const int last = (cycles - 1) * len;
        int lg = 0;
        for (int i = 0; i < len; ++i) if (start[i]) lg = i;
        if (lg > 0) runTo (0, last + lg, last + len, cx);
    }

    int introEntry() const
    {
        return cycles == 1 ? halfway() : (cycles - 1) * len;
    }

    /** The lead comes in late, with long notes that slide into each other (like a taqsim or an alap). */
    void intro()
    {
        const int entry = introEntry();
        silence (0, 0, entry);
        int cur = startDegree (false);
        for (int i = entry; i < total(); ++i)
        {
            if (! start[i % len]) { hold (0, i, i + 1); continue; }
            cur = nextDegree (cur, answerTarget(), (float) (i - entry) / (float) juce::jmax (1, total() - entry));
            put (0, i, 'N', cur, i == entry ? '.' : 's');
        }
    }

    void ending (float cx)
    {
        int at;
        if (cycles == 1)
        {
            at = 0;
            for (int i = 0; i < len; ++i) if (start[i]) at = i;
            int before = 0;
            for (int i = 0; i < at; ++i) if (start[i]) before = i;
            if (before < at) runTo (0, before, at, cx);
        }
        else
        {
            at = (cycles - 1) * len;
            runTo (0, at - len + fillStart (0.25f), at, cx);
        }
        silence (0, at, total());
        int g = at + 1;
        while (g < total() && ! start[g % len]) ++g;
        put (0, at, 'N', home());
        hold (0, at + 1, g);
    }

    int endingAt() const
    {
        for (int i = 0; i < total(); ++i)
            if (isHit (d.events[0][i]))
            {
                bool after = false;
                for (int j = i + 1; j < total(); ++j) after = after || isHit (d.events[0][j]);
                if (! after) return i;
            }
        return 0;
    }

    void finalChord()
    {
        const int at = endingAt();
        int g = at + 1;
        while (g < total() && ! start[g % len]) ++g;
        for (int r = 1; r < kParts; ++r)
        {
            silence (r, at, total());
            if (instrument (r) == nullptr) continue;
            put (r, at, r == 2 ? 'C' : 'N', r == 3 ? 0 : home());
            hold (r, at + 1, g);
        }
    }

    /** The second voice plays the lead's melody its own way: other ornaments, fewer notes. */
    void second (float cx)
    {
        const bool answers = sc.sequence >= 0.4f;            // dance traditions answer instead of doubling
        for (int i = 0; i < total(); ++i)
        {
            char ev = d.events[0][i];
            char o = d.ornaments[0][i];
            if (isHit (ev))
            {
                if (i % len != 0 && ! start[i % len] && chance (0.25f * (1.0f - cx)) && i > 0 && d.events[1][i - 1] != '.')
                {
                    hold (1, i, i + 1);
                    continue;
                }
                if (chance (0.35f))
                    o = chance (0.5f) ? '.' : sc.ornaments[rng.nextInt ((int) std::strlen (sc.ornaments))];
                if (o == 'r' && (instrument (1) == nullptr || ! instrument (1)->tremolo)) o = 't';
            }
            put (1, i, ev, d.degrees[0][i], o);
        }
        if (answers)
            silence (1, 0, cycles == 1 ? halfway() : len);
    }

    /** The phrase's root: home in answers, the shahed while it asks. */
    int rootAt (int i) const
    {
        const bool asking = cycles == 1 ? (i % len) < halfway() : ((i / len) % 2) == 0 && i / len != cycles - 1;
        return asking && mode.shahed != mode.ist ? mode.shahed % n : 0;
    }

    void accompaniment (float cx)
    {
        const auto* in = instrument (2);
        if (in == nullptr) return;
        for (int i = 0; i < total(); ++i)
        {
            const int s = i % len;
            const char k = skeleton[s];
            const int root = rootAt (i);
            switch (sc.accomp)
            {
                case 1:   // a sustained echo: the lead's note at each beat group
                    if (start[s])
                    {
                        int degree = root;
                        for (int j = i; j >= 0; --j) if (isHit (d.events[0][j])) { degree = d.degrees[0][j]; break; }
                        put (2, i, 'n', degree);
                    }
                    else hold (2, i, i + 1);
                    break;
                case 2:   // chords on the off-beats (the bass plays the beats)
                    if (isHit (k) && upperOf (k) != 'D' && upperOf (k) != 'B' && upperOf (k) != 'H')
                        put (2, i, 'C', root);
                    else if (! isHit (k) && onPulse (s) && (s / pulse) % 2 == 1 && chance (0.5f + 0.4f * cx))
                        put (2, i, 'c', root);
                    break;
                default:  // an ostinato on the cycle: root on the dums, fifth on the teks
                    if (isHit (k))
                    {
                        const char u = upperOf (k);
                        const bool dum = u == 'D' || u == 'B' || u == 'H';
                        put (2, i, dum ? 'N' : 'n', dum ? root : (u == 'K' ? root + n : root + fifth),
                             dum && in->tremolo && st.region == 0 ? 'r' : '.');
                        if (dum && in->tremolo && st.region == 0)
                            for (int j = i + 1; j < total() && ! isHit (skeleton[j % len]); ++j) hold (2, j, j + 1);
                    }
                    else if (onPulse (s) && chance (0.25f * cx))
                        put (2, i, 'n', root + (rng.nextBool() ? fifth : n));
                    break;
            }
        }
    }

    static char upperOf (char c) { return (char) juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) c); }

    void bass (float cx)
    {
        const auto* in = instrument (3);
        if (in == nullptr) return;
        if (in->drone)
        {
            // A drone: Pa (the fifth) below, then Sa, held through each beat group.
            int g = 0;
            for (int i = 0; i < total(); ++i)
            {
                if (! start[i % len]) { hold (3, i, i + 1); continue; }
                if (i % len == 0) g = 0;
                put (3, i, g == 0 ? 'N' : 'n', g == 0 ? fifth - n : (g % 2 == 1 ? 0 : n));
                ++g;
            }
            return;
        }
        for (int i = 0; i < total(); ++i)
        {
            const char u = upperOf (skeleton[i % len]);
            const int root = rootAt (i);
            if (u == 'D' || u == 'B' || u == 'H')
                put (3, i, 'N', root);
            else if ((u == 'T' || u == 'P') && (cx > 0.4f || sc.accomp == 2))
                put (3, i, 'n', root + fifth - (root + fifth >= n ? n : 0));
            else if (d.events[3][juce::jmax (0, i - 1)] != '.' && i > 0)
                hold (3, i, i + 1);
        }
    }

    void keepOnlyCycleStarts (int role)
    {
        for (int i = 0; i < total(); ++i)
            if (i % len != 0) { d.events[role][i] = '.'; d.ornaments[role][i] = '.'; }
    }

    void silence (int role, int from, int to)
    {
        for (int i = juce::jmax (0, from); i < juce::jmin (to, kMaxSteps); ++i)
        {
            d.events[role][i] = '.';
            d.degrees[role][i] = 0;
            d.ornaments[role][i] = '.';
        }
    }
};
} // namespace

//==============================================================================
bool karvan::mel::PatternData::isEmpty() const
{
    for (int r = 0; r < kParts; ++r)
        if (instruments[r] >= 0)
            for (int i = 0; i < totalSteps(); ++i)
                if (isOnset (events[r][i]))
                    return false;
    return true;
}

KarvanMelody::KarvanMelody() : KarvanDevice (typeID)
{
    channel = 1;
    for (auto& l : levels) l = 1.0f;
    for (auto& o : octaves) o = 0;
    for (int p = 0; p < kPatterns; ++p)
    {
        PatternData d;
        d.seed = p + 1;
        applyStyle (d, juce::jmax (0, findStyle (kStartStyles[p])), true);
        generate (d);
        restore (p, d);
    }
}

Setup KarvanMelody::setup() const
{
    Setup s;
    s.velocity   = juce::jlimit (1, 127, velocity.load());
    s.ornaments  = juce::jlimit (0.0f, 1.0f, ornaments.load());
    s.humanize   = juce::jlimit (0.0f, 1.0f, humanize.load());
    s.gate       = juce::jlimit (0.1f, 1.0f, gate.load());
    s.speed      = juce::jlimit (4, 24, speed.load());
    s.key        = juce::jlimit (0, 11, key.load());
    s.octave     = juce::jlimit (-2, 2, octave.load());
    s.microtones = microtones.load();
    s.bendRange  = juce::jlimit (1, 24, bendRange.load());
    for (int r = 0; r < kParts; ++r)
    {
        s.levels[r] = juce::jlimit (0.0f, 1.0f, levels[(size_t) r].load());
        s.octaves[r] = juce::jlimit (-2, 2, octaves[(size_t) r].load());
    }
    return s;
}

Setup KarvanMelody::playingSetup (const PatternData& d) const
{
    auto s = setup();
    s.velocity  = juce::jlimit (1, 127, juce::roundToInt (automated (pVelocity, (float) s.velocity)));
    s.ornaments = juce::jlimit (0.0f, 1.0f, automated (pOrnaments, s.ornaments));
    s.swing     = juce::jlimit (0.0f, 1.0f, automated (pSwing, d.swing));
    s.humanize  = juce::jlimit (0.0f, 1.0f, automated (pHumanize, s.humanize));
    s.gate      = juce::jlimit (0.1f, 1.0f, automated (pGate, s.gate));
    s.key       = juce::jlimit (0, 11, juce::roundToInt (automated (pKey, (float) s.key)));
    s.octave    = juce::jlimit (-2, 2, juce::roundToInt (automated (pOctave, (float) s.octave)));
    return s;
}

//==============================================================================
double KarvanMelody::pitchOf (const PatternData& d, const Setup& s, int part, int degree)
{
    const auto& m = modeOf (d);
    const int count = juce::jmax (1, m.count);
    const int oct = floorDiv (degree, count);
    const int idx = degree - oct * count;
    const int inst = d.instruments[juce::jlimit (0, kParts - 1, part)];
    const int tonic = inst >= 0 ? kInstruments[inst].tonic : 60;
    return tonic + s.key + 12 * (s.octave + s.octaves[juce::jlimit (0, kParts - 1, part)] + oct) + m.cents[idx] / 100.0;
}

juce::String KarvanMelody::pitchName (double semitones)
{
    const int note = nearest (semitones);
    const int cents = juce::roundToInt ((semitones - note) * 100.0);
    auto name = control::noteName (juce::jlimit (0, 127, note));
    if (std::abs (cents) >= 20)
        name << (cents > 0 ? "+" : "") << juce::String (cents);
    return name;
}

Notes KarvanMelody::stepNotes (const PatternData& d, const Setup& s, int part, long long step, double beatsPerMs)
{
    Notes out;
    part = juce::jlimit (0, kParts - 1, part);
    if (! d.on[part] || d.instruments[part] < 0) return out;
    const int total = d.totalSteps();
    const auto k = (int) wrap (step, total);
    const char ev = d.events[part][k];
    if (! isOnset (ev)) return out;

    const int degree = d.degrees[part][k];
    char orn = d.ornaments[part][k];
    if (orn != '.' && noise (step, 500 + part) >= s.ornaments) orn = '.';   // Ornaments thins them out

    long long held = 1;
    while (held < total && d.events[part][wrap (step + held, total)] == '-') ++held;
    const double length = (d.stepTime (step + held, s.swing) - d.stepTime (step, s.swing)) * s.gate;

    const int inCycle = k % juce::jmax (1, d.length);
    float vel = (float) s.velocity * s.levels[part] * ((ev == 'n' || ev == 'c') ? 0.62f : 1.0f);
    if (inCycle == 0)                vel *= 1.08f;
    else if (d.isGroupStart (inCycle)) vel *= 1.04f;
    const double shift = (double) (s.humanize * noise (step, 31 + part) * 10.0f) * beatsPerMs;

    auto add = [&] (double semis, double start, double len, float v, double rootCents = 0.0, bool withBend = true)
    {
        if (out.count >= kMaxHits - 1) return;
        const int note = juce::jlimit (0, 127, nearest (semis - rootCents / 100.0));
        if (s.microtones && withBend)
        {
            const double cents = (semis - note) * 100.0;
            auto& b = out.hits[(size_t) out.count++];
            b.part = part;
            b.pitch = -1;
            b.bend = juce::jlimit (0, 16383, 8192 + juce::roundToInt (cents / (s.bendRange * 100.0) * 8192.0));
            b.start = start + shift;
        }
        auto& h = out.hits[(size_t) out.count++];
        const float vary = (noise (step, 97 + part * 7 + out.count) - 0.5f) * 30.0f * s.humanize;
        h.part = part;
        h.pitch = note;
        h.velocity = juce::jlimit (1, 127, juce::roundToInt (v + vary));
        h.start = start + shift;
        h.length = juce::jmax (0.01, len);
    };

    const double main = pitchOf (d, s, part, degree) + movingShift (d, part, k, degree);
    const double every = 1.0 / (double) s.speed;
    switch (orn)
    {
        case 'g':
        {
            const double g = juce::jmin (45.0 * beatsPerMs, length * 0.25);
            add (pitchOf (d, s, part, degree + 1), 0, g, vel * 0.7f);
            add (main, g, length - g, vel);
            break;
        }
        case 't':
        {
            const int count = juce::jmax (2, (int) (length * 0.6 / every));
            const double upper = pitchOf (d, s, part, degree + 1);
            for (int i = 0; i < count; ++i)
                add ((i % 2) == 0 ? main : upper, i * every, every, vel * (i == 0 ? 1.0f : 0.8f));
            add (main, count * every, juce::jmax (0.01, length - count * every), vel * 0.85f);
            break;
        }
        case 'm':
        {
            const double e = juce::jmin (every, length / 4.0);
            add (main, 0, e, vel);
            add (pitchOf (d, s, part, degree - 1), e, e, vel * 0.75f);
            add (main, 2 * e, length - 2 * e, vel * 0.9f);
            break;
        }
        case 's':
        {
            const double from = pitchOf (d, s, part, degree - 1);
            if (! s.microtones)
            {
                const double g = juce::jmin (45.0 * beatsPerMs, length * 0.25);
                add (from, 0, g, vel * 0.7f);
                add (main, g, length - g, vel);
                break;
            }
            // A glide: the note starts on the degree below and bends up into place.
            const int note = juce::jlimit (0, 127, nearest (main));
            auto bendAt = [&] (double semis, double at)
            {
                if (out.count >= kMaxHits) return;
                auto& b = out.hits[(size_t) out.count++];
                b.part = part;
                b.pitch = -1;
                b.bend = juce::jlimit (0, 16383, 8192 + juce::roundToInt ((semis - note) * 100.0 / (s.bendRange * 100.0) * 8192.0));
                b.start = shift + at;
            };
            constexpr int steps = 6;
            const double glide = length * 0.3;
            bendAt (from, 0.0);
            add (main, 0, length, vel, 0.0, false);
            for (int i = 1; i <= steps; ++i)
                bendAt (from + (main - from) * (double) i / steps, glide * (double) i / steps);
            break;
        }
        case 'l':
            // A chromatic lower neighbour: a semitone under the degree above (Baba Karam's G# under A).
            add (pitchOf (d, s, part, degree + 1) - 1.0, 0, length, vel);
            break;
        case 'r':
        {
            const int count = juce::jmax (1, (int) (length / every));
            for (int i = 0; i < count; ++i)
                add (main, i * every, every * 0.9, vel * (0.75f + 0.25f * (float) ((i % 2) == 0)), 0.0, i == 0);
            break;
        }
        default:
            add (main, 0, length, vel);
            break;
    }

    // A chord adds the mode's third and fifth above (they share the root's pitch bend).
    if (ev == 'C' || ev == 'c')
    {
        const double rootCents = (main - nearest (main)) * 100.0;
        add (pitchOf (d, s, part, degree + 2), 0, length, vel * 0.8f, rootCents, false);
        add (pitchOf (d, s, part, degree + 4), 0, length, vel * 0.8f, rootCents, false);
    }
    return out;
}

void KarvanMelody::applyStyle (PatternData& d, int styleIndex, bool withTradition)
{
    styleIndex = juce::jlimit (0, kNumStyles - 1, styleIndex);
    d.style = styleIndex;
    d.setFromStyle (styleIndex);
    if (withTradition)
    {
        const auto defaults = defaultsFor (styleIndex);
        d.mode = defaults.mode;
        for (int r = 0; r < kParts; ++r)
        {
            d.instruments[r] = defaults.instruments[r];
            d.on[r] = true;
        }
    }
}

bool KarvanMelody::sameTradition (int a, int b)
{
    const auto& x = kStyles[juce::jlimit (0, kNumStyles - 1, a)];
    const auto& y = kStyles[juce::jlimit (0, kNumStyles - 1, b)];
    // Styles with their own learned mode (Baba Karam in Homayun ...) bring it along.
    return x.region == y.region && x.group == y.group && defaultsFor (a).mode == defaultsFor (b).mode;
}

void KarvanMelody::generate (PatternData& d)
{
    Generator (d).run();
}

//==============================================================================
void KarvanMelody::play (int patternIndex, double fromPpq, double toPpq, double originPpq,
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
            const auto notes = stepNotes (d, s, part, k, beatsPerMs);
            const int pc = split ? (ch - 1 + part) % 16 + 1 : ch;
            for (int i = 0; i < notes.count; ++i)
            {
                const auto& h = notes.hits[(size_t) i];
                const auto on = at + (juce::int64) (h.start * b.samplesPerQuarter);
                if (h.pitch < 0)
                {
                    auto& sent = sentBend[(size_t) (pc - 1)];
                    if (sent == h.bend) continue;
                    sent = h.bend;
                    const auto msg = juce::MidiMessage::pitchWheel (pc, h.bend);
                    if (on == at) out.addEvent (msg, offset);
                    else          schedule (on, msg);
                    continue;
                }
                const auto off = juce::jmax (on + 1, at + (juce::int64) ((h.start + h.length) * b.samplesPerQuarter));
                const auto msg = juce::MidiMessage::noteOn (pc, h.pitch, (juce::uint8) h.velocity);
                if (on == at) out.addEvent (msg, offset);
                else          schedule (on, msg);
                schedule (off, juce::MidiMessage::noteOff (pc, h.pitch));
            }
        }
    }
}

void KarvanMelody::stoppedPlaying (juce::MidiBuffer& out)
{
    // Leave every synth in tune.
    for (int c = 0; c < 16; ++c)
        if (sentBend[(size_t) c] != 0 && sentBend[(size_t) c] != 8192)
            out.addEvent (juce::MidiMessage::pitchWheel (c + 1, 8192), 0);
    sentBend.fill (0);
}

//==============================================================================
// Timeline
double KarvanMelody::patternBeats (int p) const
{
    auto& pat = patterns[(size_t) juce::jlimit (0, kPatterns - 1, p)];
    const int total = juce::jlimit (1, kMaxSteps, pat.length.load() * juce::jmax (1, pat.cycles.load()));
    return total * kResolutionBeats[juce::jlimit (0, kNumResolutions - 1, pat.resolution.load())];
}

const std::vector<timeline::Param>& KarvanMelody::getParams() const
{
    using timeline::Param;
    static const std::vector<Param> params {
        timeline::volumeParam(),
        Param { "velocity",  "Velocity",  1.0f, 127.0f, 1.0f,    1.0f, {},  false, {} },
        Param { "ornaments", "Ornaments", 0.0f,   1.0f, 0.01f, 100.0f, "%", false, {} },
        Param { "swing",     "Swing",     0.0f,   1.0f, 0.01f, 100.0f, "%", false, {} },
        Param { "humanize",  "Humanize",  0.0f,   1.0f, 0.01f, 100.0f, "%", false, {} },
        Param { "gate",      "Gate",      0.1f,   1.0f, 0.01f, 100.0f, "%", false, {} },
        Param { "key",       "Key",       0.0f,  11.0f, 1.0f,    1.0f, {},  false,
                juce::StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" } },
        Param { "octave",    "Octave",   -2.0f,   2.0f, 1.0f,    1.0f, {},  false, {} },
        Param { "mute",      "Mute",      0.0f,   1.0f, 1.0f,    1.0f, {},  true, {} } };
    return params;
}

//==============================================================================
// Editing
PatternData KarvanMelody::snapshot (int p) const
{
    PatternData d;
    fill (patterns[(size_t) juce::jlimit (0, kPatterns - 1, p)], d);
    return d;
}

void KarvanMelody::restore (int p, const PatternData& d)
{
    auto& dst = patterns[(size_t) juce::jlimit (0, kPatterns - 1, p)];
    d.writeTo (dst);
    dst.mode = juce::jlimit (0, kNumModes - 1, d.mode);
    for (int r = 0; r < kParts; ++r)
    {
        dst.instruments[(size_t) r] = juce::jlimit (-1, kNumInstruments - 1, d.instruments[r]);
        dst.on[(size_t) r] = d.on[r];
        for (int i = 0; i < kMaxSteps; ++i)
        {
            dst.events[(size_t) r][(size_t) i]    = isEvent (d.events[r][i]) ? d.events[r][i] : '.';
            dst.degrees[(size_t) r][(size_t) i]   = juce::jlimit (-21, 35, d.degrees[r][i]);
            dst.ornaments[(size_t) r][(size_t) i] = isOrnament (d.ornaments[r][i]) ? d.ornaments[r][i] : '.';
        }
    }
}

void KarvanMelody::applyStyle (int p, int style)
{
    auto d = snapshot (p);
    // Within the same tradition (region and group) the chosen mode and instruments stay.
    applyStyle (d, style, ! sameTradition (d.style, style));
    generate (d);
    restore (p, d);
}

void KarvanMelody::regenerate (int p)
{
    auto d = snapshot (p);
    generate (d);
    restore (p, d);
}

void KarvanMelody::generateNew (int p, juce::Random& rng)
{
    patterns[(size_t) juce::jlimit (0, kPatterns - 1, p)].seed = 1 + rng.nextInt (999999);
    regenerate (p);
}

void KarvanMelody::vary (int p, juce::Random& rng)
{
    auto d = snapshot (p);
    if (d.isEmpty()) return;
    const int total = d.totalSteps();
    const auto& school = schoolFor (kStyles[d.style].region);
    for (int r : { 0, 1 })
        for (int i = 0; i < total; ++i)
        {
            const char ev = d.events[r][i];
            const bool phraseEnd = isOnset (ev) && i + 1 < total && d.events[r][i + 1] == '-';
            const float x = rng.nextFloat();
            if (isOnset (ev) && ! phraseEnd)
            {
                if (x < 0.15f)      d.ornaments[r][i] = school.ornaments[rng.nextInt ((int) std::strlen (school.ornaments))];
                else if (x < 0.25f) d.degrees[r][i] += rng.nextBool() ? 1 : -1;
                else if (x < 0.32f && ev == 'n') d.events[r][i] = '-';
            }
            else if (ev == '-' && x < 0.08f && i > 0)
            {
                int j = i - 1;
                while (j > 0 && ! isOnset (d.events[r][j])) --j;
                d.events[r][i] = 'n';
                d.degrees[r][i] = d.degrees[r][j] + (rng.nextBool() ? 1 : -1);
                d.ornaments[r][i] = '.';
            }
        }
    restore (p, d);
}

void KarvanMelody::clearPattern (int p)
{
    auto d = snapshot (p);
    for (int r = 0; r < kParts; ++r)
        for (int i = 0; i < kMaxSteps; ++i)
        {
            d.events[r][i] = '.';
            d.ornaments[r][i] = '.';
        }
    restore (p, d);
}

void KarvanMelody::shiftPattern (int p, int direction)
{
    const auto d = snapshot (p);
    auto out = d;
    const int n = d.totalSteps();
    for (int r = 0; r < kParts; ++r)
        for (int i = 0; i < n; ++i)
        {
            const auto j = (size_t) wrap (i + direction, n);
            out.events[r][j] = d.events[r][i];
            out.degrees[r][j] = d.degrees[r][i];
            out.ornaments[r][j] = d.ornaments[r][i];
        }
    restore (p, out);
}

void KarvanMelody::transpose (int p, int degrees)
{
    auto d = snapshot (p);
    for (int r = 0; r < kParts; ++r)
        for (int i = 0; i < kMaxSteps; ++i)
            if (isOnset (d.events[r][i]))
                d.degrees[r][i] += degrees;
    restore (p, d);
}

juce::File KarvanMelody::writeMidiFile (int p, double bpm, const juce::File& file) const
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
            const auto notes = stepNotes (d, s, part, k, bpm / 60000.0);
            const int pc = splitChannels.load() ? (ch - 1 + part) % 16 + 1 : ch;
            for (int i = 0; i < notes.count; ++i)
            {
                const auto& h = notes.hits[(size_t) i];
                const double on = t + h.start;
                if (on >= length) continue;
                if (h.pitch < 0)
                {
                    seq.addEvent (juce::MidiMessage::pitchWheel (pc, h.bend), on * ppq);
                    continue;
                }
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
void KarvanMelody::saveState (juce::XmlElement& e) const
{
    Device::saveState (e);
    e.setAttribute ("selected", selectedPattern.load());
    e.setAttribute ("muted", muted.load());
    e.setAttribute ("velocity", velocity.load());
    e.setAttribute ("ornaments", (double) ornaments.load());
    e.setAttribute ("humanize", (double) humanize.load());
    e.setAttribute ("gate", (double) gate.load());
    e.setAttribute ("speed", speed.load());
    e.setAttribute ("key", key.load());
    e.setAttribute ("octave", octave.load());
    e.setAttribute ("microtones", microtones.load());
    e.setAttribute ("bendRange", bendRange.load());
    e.setAttribute ("split", splitChannels.load());
    juce::StringArray lv, oc;
    for (int r = 0; r < kParts; ++r)
    {
        lv.add (juce::String (levels[(size_t) r].load(), 3));
        oc.add (juce::String (octaves[(size_t) r].load()));
    }
    e.setAttribute ("levels", lv.joinIntoString (","));
    e.setAttribute ("octaves", oc.joinIntoString (","));

    for (int p = 0; p < kPatterns; ++p)
    {
        const auto d = snapshot (p);
        auto* pe = e.createNewChildElement ("Pattern");
        d.saveTo (*pe);
        pe->setAttribute ("mode", kModes[d.mode].id);
        juce::StringArray inst;
        juce::String on;
        for (int r = 0; r < kParts; ++r)
        {
            inst.add (d.instruments[r] >= 0 ? juce::String (kInstruments[d.instruments[r]].id) : juce::String());
            on << (d.on[r] ? "1" : "0");
            juce::StringArray degrees;
            for (int i = 0; i < d.totalSteps(); ++i) degrees.add (juce::String (d.degrees[r][i]));
            pe->setAttribute ("events" + juce::String (r), juce::String (d.events[r], (size_t) d.totalSteps()));
            pe->setAttribute ("degrees" + juce::String (r), degrees.joinIntoString (","));
            pe->setAttribute ("ornaments" + juce::String (r), juce::String (d.ornaments[r], (size_t) d.totalSteps()));
        }
        pe->setAttribute ("instruments", inst.joinIntoString (","));
        pe->setAttribute ("on", on);
    }
}

void KarvanMelody::loadState (const juce::XmlElement& e)
{
    Device::loadState (e);
    selectedPattern = juce::jlimit (0, kPatterns - 1, e.getIntAttribute ("selected", 0));
    muted         = e.getBoolAttribute ("muted", false);
    velocity      = juce::jlimit (1, 127, e.getIntAttribute ("velocity", 100));
    ornaments     = (float) juce::jlimit (0.0, 1.0, e.getDoubleAttribute ("ornaments", 1.0));
    humanize      = (float) juce::jlimit (0.0, 1.0, e.getDoubleAttribute ("humanize", 0.15));
    gate          = (float) juce::jlimit (0.1, 1.0, e.getDoubleAttribute ("gate", 0.95));
    speed         = juce::jlimit (4, 24, e.getIntAttribute ("speed", 12));
    key           = juce::jlimit (0, 11, e.getIntAttribute ("key", 7));
    octave        = juce::jlimit (-2, 2, e.getIntAttribute ("octave", 0));
    microtones    = e.getBoolAttribute ("microtones", true);
    bendRange     = juce::jlimit (1, 24, e.getIntAttribute ("bendRange", 2));
    splitChannels = e.getBoolAttribute ("split", true);
    const auto lv = juce::StringArray::fromTokens (e.getStringAttribute ("levels", "1,1,1,1"), ",", {});
    const auto oc = juce::StringArray::fromTokens (e.getStringAttribute ("octaves", "0,0,0,0"), ",", {});
    for (int r = 0; r < kParts; ++r)
    {
        levels[(size_t) r] = (float) juce::jlimit (0.0, 1.0, r < lv.size() ? lv[r].getDoubleValue() : 1.0);
        octaves[(size_t) r] = juce::jlimit (-2, 2, r < oc.size() ? oc[r].getIntValue() : 0);
    }

    int p = 0;
    for (auto* pe : e.getChildWithTagNameIterator ("Pattern"))
    {
        if (p >= kPatterns) break;
        PatternData d;
        d.loadFrom (*pe);
        applyStyle (d, d.style, true);
        d.loadFrom (*pe);
        d.mode = juce::jmax (0, findMode (pe->getStringAttribute ("mode")));
        const auto inst = juce::StringArray::fromTokens (pe->getStringAttribute ("instruments"), ",", {});
        const auto on = pe->getStringAttribute ("on", "1111");
        for (int r = 0; r < kParts; ++r)
        {
            if (pe->hasAttribute ("instruments"))
                d.instruments[r] = r < inst.size() ? findInstrument (inst[r]) : -1;
            d.on[r] = r >= on.length() || on[r] != '0';
            const auto ev = pe->getStringAttribute ("events" + juce::String (r));
            const auto dg = juce::StringArray::fromTokens (pe->getStringAttribute ("degrees" + juce::String (r)), ",", {});
            const auto orn = pe->getStringAttribute ("ornaments" + juce::String (r));
            for (int i = 0; i < kMaxSteps; ++i)
            {
                d.events[r][i] = i < ev.length() ? (char) ev[i] : '.';
                d.degrees[r][i] = i < dg.size() ? dg[i].getIntValue() : 0;
                d.ornaments[r][i] = i < orn.length() ? (char) orn[i] : '.';
            }
        }
        restore (p, d);
        ++p;
    }
}
} // namespace sp
