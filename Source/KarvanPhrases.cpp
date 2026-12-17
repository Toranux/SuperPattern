#include "KarvanPhrases.h"

namespace sp::karvan::mel
{
namespace
{
constexpr int kStep        = 250;   // cents: up to this a move is a step, above it a leap
constexpr int kCandidates  = 40;    // phrases tried; the one closest to the drawn shape wins
constexpr int kMoreMoves   = 12;    // moves added at most while looking for a cadence

int pitchClass (int cents) { return ((cents % 1200) + 1200) % 1200; }

template <typename Key, typename Parse>
Counts<Key> countsFrom (const juce::var& v, Parse parse)
{
    Counts<Key> c;
    if (auto* o = v.getDynamicObject())
        for (auto& p : o->getProperties())
            c.items.push_back ({ parse (p.name.toString()), (float) p.value });
    return c;
}

Counts<int>   intCounts (const juce::var& v)   { return countsFrom<int> (v, [] (const juce::String& s) { return s.getIntValue(); }); }
Counts<float> floatCounts (const juce::var& v) { return countsFrom<float> (v, [] (const juce::String& s) { return s.getFloatValue(); }); }
Counts<juce::String> textCounts (const juce::var& v) { return countsFrom<juce::String> (v, [] (const juce::String& s) { return s; }); }
int lengthKey (float length) { return juce::roundToInt (length * 4.0f); }

BarRhythm barRhythm (const juce::var& j)
{
    BarRhythm r;
    if (! j.isObject()) return r;
    const int num = (int) j["meter"][0], den = (int) j["meter"][1];
    r.eighths = den > 0 ? num * 8 / den : 0;
    r.cells = textCounts (j["cells"]);
    r.endCells = textCounts (j["endCells"]);
    return r;
}

PhraseModel parse (const juce::var& j)
{
    PhraseModel m;
    for (auto& d : *j["degrees"].getArray()) m.degrees.push_back ((int) d);
    m.home = (int) j["home"];
    m.rangeLo = (int) j["range"][0];
    m.rangeHi = (int) j["range"][1];
    m.cadenceLo = (int) j["cadenceRange"][0];
    m.cadenceHi = (int) j["cadenceRange"][1];
    if (auto* o = j["next"].getDynamicObject())
        for (auto& p : o->getProperties()) m.next[p.name.toString().getIntValue()] = intCounts (p.value);
    if (auto* o = j["istNext"].getDynamicObject())
        for (auto& p : o->getProperties()) m.istNext[p.name.toString().getIntValue()] = intCounts (p.value);
    if (auto* o = j["lengthNext"].getDynamicObject())
        for (auto& p : o->getProperties()) m.lengthNext[lengthKey (p.name.toString().getFloatValue())] = floatCounts (p.value);
    m.first = intCounts (j["first"]);
    m.peakPosition = intCounts (j["peakPosition"]);
    m.peakHeight = intCounts (j["peakHeight"]);
    for (auto& c : *j["cadences"].getArray())
        m.cadences.push_back ({ (int) c[0], (int) c[1], (int) c[2], (float) c[3] });
    m.openingRepeat = (float) j["openingRepeat"];
    m.motifRepeat = (float) j["motifRepeat"];
    m.turnAfterLeap = (float) j["turnAfterLeap"];
    m.lengths = floatCounts (j["lengths"]);
    m.phraseRests = floatCounts (j["phraseRests"]);
    m.sixEight = barRhythm (j["sixEight"]);
    return m;
}

//==============================================================================
// Bars of songs compared as MelodyLab's tools/measure_motifs.py does.
constexpr float kSame = 0.15f, kSmall = 0.4f;   // edit distance per note: the same bar, a small change
constexpr int   kTries = 40;                    // new-motif candidates
constexpr int   kReach = 400;                   // cents: a new motif starts this near its target register

/** Edit distance of `bar` (moved by `move`) against the best-matching stretch of `region`, per note. */
float distance (const std::vector<int>& bar, const std::vector<int>& region, int move = 0)
{
    std::vector<int> row (region.size() + 1, 0);   // a stretch may start anywhere ...
    for (size_t i = 1; i <= bar.size(); ++i)
    {
        int prev = row[0];
        row[0] = (int) i;
        for (size_t j = 1; j <= region.size(); ++j)
        {
            const int here = row[j];
            row[j] = juce::jmin (row[j] + 1, row[j - 1] + 1, prev + (bar[i - 1] + move != region[j - 1] ? 1 : 0));
            prev = here;
        }
    }
    return (float) *std::min_element (row.begin(), row.end()) / (float) juce::jmax<size_t> (1, bar.size());   // ... and end anywhere
}

/** True if `bar` measures as new against an earlier bar (`region`): not the same, moved, the same
    start or a small change. */
bool isNew (const std::vector<int>& region, const std::vector<int>& bar)
{
    if (bar.empty() || region.empty()) return true;
    if (distance (bar, region) <= kSame) return false;
    for (int y : region)
        if (const int m = y - bar.front(); m != 0 && std::abs (m) <= 700 && distance (bar, region, -m) <= kSame)   // as measure_motifs.compare
            return false;
    if (bar.size() >= 4)
    {
        const std::vector<int> half (bar.begin(), bar.begin() + (std::ptrdiff_t) (bar.size() / 2));
        if (distance (half, region) <= kSame) return false;
    }
    return distance (bar, region) > kSmall;
}

float median (std::vector<int> v)
{
    std::sort (v.begin(), v.end());
    const size_t h = v.size() / 2;
    return v.empty() ? 0.0f : (v.size() % 2 ? (float) v[h] : 0.5f * (float) (v[h - 1] + v[h]));
}

/** How far a phrase is from a shape: fifths of the phrase apart plus hundreds of cents apart. */
float shapeDistance (const std::vector<int>& line, int position, int height)
{
    const auto peak = std::max_element (line.begin(), line.end());
    const int at = (int) (peak - line.begin());
    return (float) std::abs (juce::jmin (4, 5 * at / (int) line.size()) - position)
         + (float) std::abs ((*peak - line.back()) - height) / 100.0f;
}
} // namespace

const char* const kLearnedFrom =
    "Karvan Melody's learned melodies are counts measured by MelodyLab (moves, cadences, rhythms, forms); "
    "no melody of these sources is stored.\n\n"
    "Persian radif: Radif Corpus (M. Kanani, S. O'Leary, J. McDermott; CC BY 4.0), ShourCorpus (M. Kanani; CC BY 4.0) "
    "and the IRMA dataset (Iranian Radif MIDI Audio; CC BY-NC 4.0): the radif of Mirza Abdollah and Mahmoud Karimi.\n"
    "Persian songs: the fan arrangements of iranian-midi.com.\n"
    "Turkish makam: SymbTr (M. K. Karaosmanoglu, MTG; CC BY-NC-SA 4.0) and the SymbTr phrase segmentation dataset (MTG).\n"
    "Arab-Andalusian nawba: the Arab-Andalusian music corpus (MTG, CompMusic; scores by Amin Chachoo; CC BY-NC 4.0) "
    "and its metadata (CC BY 4.0).\n"
    "Arabic maqam theory: DiArMaqAr (Music Intelligence Lab).\n"
    "Hindustani raga: Indian Art Music Raga Recognition Dataset, features (CompMusic, MTG; Gulati et al.; CC BY 4.0).";

bool PhraseModel::hasDegree (int cents) const
{
    return std::find (degrees.begin(), degrees.end(), pitchClass (cents)) != degrees.end();
}

const PhraseModel* phraseModel (const char* modeId)
{
    // Parsed once, on first use (the generator runs on the message thread, never on the audio thread).
    static const auto models = []
    {
        std::map<juce::String, PhraseModel> out;
        for (int i = 0; i < kNumPhraseModelTexts; ++i)
            out[kPhraseModelTexts[i].id] = parse (juce::JSON::parse (kPhraseModelTexts[i].json));
        return out;
    }();
    const auto it = models.find (modeId);
    return it != models.end() ? &it->second : nullptr;
}

const StyleModel* styleModel (const char* styleId)
{
    static const auto styles = []
    {
        std::map<juce::String, StyleModel> out;
        for (int i = 0; i < kNumStyleModelTexts; ++i)
        {
            const auto j = juce::JSON::parse (kStyleModelTexts[i].json);
            StyleModel m;
            m.mode = j["mode"].toString();
            m.song = j["kind"].toString() == "song";
            m.group = j["song"]["group"].toString();
            m.pitch = j["song"]["pitch"].toString();
            m.barBeats = juce::jmax (1, (int) j["song"].getProperty ("barBeats", 4));
            m.rhythm = barRhythm (j["rhythm"]);
            out[kStyleModelTexts[i].id] = m;
        }
        return out;
    }();
    const auto it = styles.find (styleId);
    return it != styles.end() ? &it->second : nullptr;
}

const SongModel* songModel (const char* styleId)
{
    // Each song style: its group's rhythm, form and range with its pitch source's moves.
    static const auto songs = []
    {
        auto table = [] (const PhraseModelText* texts, int count)
        {
            std::map<juce::String, juce::var> out;
            for (int i = 0; i < count; ++i) out[texts[i].id] = juce::JSON::parse (texts[i].json);
            return out;
        };
        const auto groups = table (kSongModelTexts, kNumSongModelTexts);
        const auto pitches = table (kSongPitchTexts, kNumSongPitchTexts);
        std::map<juce::String, SongModel> out;
        for (int i = 0; i < kNumStyleModelTexts; ++i)
        {
            const auto* style = styleModel (kStyleModelTexts[i].id);
            const auto g = groups.find (style->group);
            const auto p = pitches.find (style->pitch);
            if (! style->song || g == groups.end() || p == pitches.end()) continue;
            const auto& gj = g->second;
            const auto& pj = p->second;
            SongModel m;
            m.grid = juce::jmax (1, (int) gj["grid"]);
            m.rangeLo = juce::roundToInt ((double) gj["range"][0]);
            m.rangeHi = juce::roundToInt ((double) gj["range"][1]);
            m.barCells = textCounts (gj["barCells"]);
            m.cellRepeat = (float) gj["cellRepeat"];
            m.bars = textCounts (gj["bars"]);
            m.forms = textCounts (gj["forms"]);
            m.newRegister = textCounts (gj["newRegister"]);
            m.chromaticLower = (float) gj["chromaticLower"];
            if (auto* o = pj["steps"].getDynamicObject())
                for (auto& s : o->getProperties()) m.steps[s.name.toString().getIntValue()] = intCounts (s.value);
            m.barStart = intCounts (pj["barStart"]);
            m.blockEnd = intCounts (pj["blockEnd"]);
            out[kStyleModelTexts[i].id] = m;
        }
        return out;
    }();
    const auto it = songs.find (styleId);
    return it != songs.end() ? &it->second : nullptr;
}

//==============================================================================
template <typename Key, typename Keep>
std::optional<Key> PhraseWriter::draw (const Counts<Key>& c, Keep keep)
{
    float total = 0;
    for (auto& [k, w] : c.items) if (keep (k)) total += w;
    if (total <= 0) return std::nullopt;
    float x = rng.nextFloat() * total;
    for (auto& [k, w] : c.items)
    {
        if (! keep (k)) continue;
        if (x < w) return k;
        x -= w;
    }
    for (auto it = c.items.rbegin(); it != c.items.rend(); ++it)
        if (keep (it->first)) return it->first;
    return std::nullopt;
}

int PhraseWriter::place (int pitch, int near, bool cadence) const
{
    int best = pitch, dist = -1;
    for (int o = -2; o <= 2; ++o)
    {
        const int c = pitch + 1200 * o;
        if (! (cadence ? inCadenceRange (c) : inRange (c))) continue;
        if (dist < 0 || std::abs (c - near) < dist) { best = c; dist = std::abs (c - near); }
    }
    return best;
}

int PhraseWriter::nextMove (int cents, int lastMove)
{
    static const Counts<int> stay { { { 0, 1.0f } } };
    const auto it = model.next.find (pitchClass (cents));
    const auto& moves = it != model.next.end() ? it->second : stay;
    auto keep = [&] (int m) { return inRange (cents + m) && model.hasDegree (cents + m); };
    // After a leap the melody turns back (the measured share).
    if (std::abs (lastMove) > kStep && rng.nextFloat() < model.turnAfterLeap)
        if (auto back = draw (moves, [&] (int m) { return keep (m) && m * lastMove < 0; }))
            return *back;
    return draw (moves, keep).value_or (0);
}

std::optional<std::array<int, 3>> PhraseWriter::cadence (int last, std::optional<int> finalDegree, bool smooth)
{
    Counts<std::array<int, 3>> options;
    const auto it = model.next.find (pitchClass (last));
    for (auto& c : model.cadences)
    {
        if (finalDegree && c.degree != *finalDegree) continue;
        const int final = place (c.degree, last - c.a, true);
        float weight = c.count;
        if (smooth)
        {
            // It must join the phrase by a move the radif makes from that note.
            float join = 0;
            if (it != model.next.end())
                for (auto& [m, w] : it->second.items)
                    if (m == final + c.a - last) join = w;
            weight *= join;
        }
        const int x = final + c.a, y = final + c.b;
        if (weight > 0 && inCadenceRange (x) && inCadenceRange (y) && model.hasDegree (x) && model.hasDegree (y))
            options.items.push_back ({ { x, y, final }, weight });
    }
    return draw (options);
}

std::vector<int> PhraseWriter::line (int notes, int near, const std::vector<int>& previous, std::optional<int> ist)
{
    std::vector<int> out;
    if (! previous.empty() && rng.nextFloat() < model.openingRepeat)
        out.assign (previous.begin(), previous.begin() + (std::ptrdiff_t) juce::jmin<size_t> (4, previous.size()));
    else
        out.push_back (place (draw (model.first).value_or (model.home), near, false));

    int move = out.size() > 1 ? out.back() - out[out.size() - 2] : 0;
    while ((int) out.size() < notes - 3)
    {
        // Now and then the last 4 notes come again at once.
        if (out.size() >= 4 && (int) out.size() + 4 <= notes - 3 && rng.nextFloat() < model.motifRepeat)
        {
            const std::vector<int> motif (out.end() - 4, out.end());
            if (std::adjacent_find (motif.begin(), motif.end(), std::not_equal_to<>()) != motif.end())
            {
                out.insert (out.end(), motif.begin(), motif.end());
                move = motif[3] - motif[2];
                continue;
            }
        }
        move = nextMove (out.back(), move);
        out.push_back (out.back() + move);
    }
    auto end = cadence (out.back(), ist, true);
    for (int tries = 1; tries <= kMoreMoves && ! end; ++tries)
    {
        // No cadence joins: one more move, and try again (after a while, on any degree).
        move = nextMove (out.back(), move);
        out.push_back (out.back() + move);
        end = cadence (out.back(), tries < kMoreMoves / 2 ? ist : std::nullopt, true);
    }
    if (! end) end = cadence (out.back(), ist, false);
    if (end) out.insert (out.end(), end->begin(), end->end());
    return out;
}

std::vector<int> PhraseWriter::phrase (int notes, int near, const std::vector<int>& previous, bool last)
{
    std::optional<int> ist;
    if (last)
        ist = model.home;
    else if (! previous.empty())
    {
        const auto it = model.istNext.find (pitchClass (previous.back()));
        ist = it != model.istNext.end() ? draw (it->second, [&] (int d) { return model.hasDegree (d); }).value_or (model.home)
                                        : model.home;
    }
    const int position = draw (model.peakPosition).value_or (0);
    const int height = draw (model.peakHeight).value_or (300);
    std::vector<int> best;
    float bestDistance = 0;
    for (int i = 0; i < kCandidates; ++i)
    {
        auto candidate = line (notes, near, previous, ist);
        // Closest to the shape, and to the number of notes the rhythm has room for.
        const float distance = shapeDistance (candidate, position, height)
                             + 0.25f * (float) std::abs ((int) candidate.size() - notes);
        if (best.empty() || distance < bestDistance) { best = std::move (candidate); bestDistance = distance; }
    }
    return best;
}

float PhraseWriter::length (float before)
{
    if (before >= 0)
    {
        const auto it = model.lengthNext.find (lengthKey (before));
        if (it != model.lengthNext.end() && ! it->second.empty())
            return draw (it->second).value_or (1.0f);
    }
    return draw (model.lengths).value_or (1.0f);
}

float PhraseWriter::rest()
{
    return draw (model.phraseRests).value_or (0.0f);
}

juce::String PhraseWriter::cell (const BarRhythm& rhythm, bool phraseEnd)
{
    const auto& cells = phraseEnd && ! rhythm.endCells.empty() ? rhythm.endCells : rhythm.cells;
    return draw (cells, [] (const juce::String& c) { return c.containsChar ('x'); }).value_or (juce::String());
}

//==============================================================================
namespace
{
float weightOf (const Counts<int>& c, int key)
{
    for (auto& [k, w] : c.items) if (k == key) return w;
    return 0.0f;
}
} // namespace

SongWriter::SongWriter (const PhraseModel& m, const SongModel& s, int beats, juce::Random& r)
    : model (m), song (s), rng (r), writer (model, rng),
      barBeats (juce::jmax (1, beats)), n (juce::jmax (1, (int) m.degrees.size()))
{
    // The songs' range, not the radif's; a cadence may reach as far as either.
    model.rangeLo = song.rangeLo;
    model.rangeHi = song.rangeHi;
    model.cadenceLo = juce::jmin (song.rangeLo, m.cadenceLo);
    model.cadenceHi = juce::jmax (song.rangeHi, m.cadenceHi);

    // The group's 4-beat cells cut to this style's bar (a 4-beat cell gives two 2-beat bars);
    // cells of other lengths are left out.
    const int steps = barBeats * song.grid;
    std::map<juce::String, float> cut;
    for (auto& [cell, w] : song.barCells.items)
        if (cell.length() % steps == 0)
            for (int i = 0; i < cell.length(); i += steps)
                if (const auto part = cell.substring (i, i + steps); part.containsChar ('x'))
                    cut[part] += w;
    if (! model.degrees.empty())
        for (auto& [c, w] : cut) cells.items.push_back ({ c, w });
}

int SongWriter::cents (int d) const
{
    const int octave = d >= 0 ? d / n : -((-d + n - 1) / n);
    return octave * 1200 + model.degrees[(size_t) (d - octave * n)];
}

int SongWriter::degree (int c) const
{
    const int octave = c >= 0 ? c / 1200 : -((-c + 1199) / 1200), pc = c - octave * 1200;
    int best = 0;
    for (int i = 1; i < n; ++i)
        if (std::abs (model.degrees[(size_t) i] - pc) < std::abs (model.degrees[(size_t) best] - pc)) best = i;
    return octave * n + best;
}

int SongWriter::step (int c, int steps) const
{
    // c moved by `steps` degrees of the mode.
    const int d = degree (c), lowest = -3 * n, highest = 4 * n - 1;
    return cents (juce::jlimit (lowest, highest, d + steps));
}

std::vector<int> SongWriter::rhythm (const std::vector<int>* before)
{
    // The bar before's rhythm again at the measured share, else a measured bar cell.
    if (before != nullptr && rng.nextFloat() < song.cellRepeat) return *before;
    const auto cell = writer.draw (cells).value_or ("x");
    std::vector<int> out;
    for (int i = 0; i < cell.length(); ++i) if (cell[i] == 'x') out.push_back (i);
    return out;
}

std::vector<int> SongWriter::line (int start, int count)
{
    // Each move in scale steps drawn from the songs' moves out of that degree, inside the range.
    static const Counts<int> stay { { { 0, 1.0f } } };
    std::vector<int> ds { degree (start) };
    while ((int) ds.size() < count)
    {
        const int d = ds.back(), i = ((d % n) + n) % n;
        const auto it = song.steps.find (i);
        const auto& moves = it != song.steps.end() ? it->second : stay;
        ds.push_back (d + writer.draw (moves, [&] (int k) { return inRange (cents (d + k)); }).value_or (0));
    }
    std::vector<int> out;
    for (int d : ds) out.push_back (cents (d));
    return out;
}

int SongWriter::startNear (int target)
{
    // A degree drawn by how often bars start on it, among those within reach of the target.
    Counts<int> near;
    int nearest = cents (0), dist = -1;
    for (int d = -14; d <= 20; ++d)
    {
        const int c = cents (d);
        if (! inRange (c)) continue;
        if (dist < 0 || std::abs (c - target) < dist) { nearest = c; dist = std::abs (c - target); }
        const float w = weightOf (song.barStart, ((d % n) + n) % n);
        if (std::abs (c - target) <= kReach && w > 0) near.items.push_back ({ c, w });
    }
    return writer.draw (near).value_or (nearest);
}

SongWriter::Motif SongWriter::newMotif (const Motif* before)
{
    auto onsets = rhythm (before != nullptr ? &before->first : nullptr);
    float target = (float) (song.rangeLo + kReach);
    if (before != nullptr)
    {
        const auto where = writer.draw (song.newRegister).value_or ("same");
        target = median (before->second) + (where == "higher" ? 400.0f : where == "lower" ? -400.0f : 0.0f);
    }
    auto pitches = line (startNear (juce::roundToInt (target)), (int) onsets.size());
    return { std::move (onsets), std::move (pitches) };
}

SongWriter::Motif SongWriter::fresh (const Motif* before, const std::vector<Motif>& others)
{
    // A new motif that measures as new against the others of its block; else the farthest from them.
    Motif best;
    float far = -1.0f;
    for (int t = 0; t < kTries; ++t)
    {
        auto bar = newMotif (before);
        if (std::all_of (others.begin(), others.end(), [&] (const Motif& o) { return isNew (o.second, bar.second); }))
            return bar;
        float gap = 1.0e9f;
        for (auto& o : others) gap = juce::jmin (gap, distance (bar.second, o.second));
        if (gap > far) { best = std::move (bar); far = gap; }
    }
    return best;
}

SongWriter::Motif SongWriter::vary (const Motif& motif, const juce::String& kind)
{
    // The motif changed as a bar is measured to change from the bar before.
    auto out = motif;
    auto& p = out.second;
    if (p.empty() || kind == "exact") return out;
    if (kind == "moved")
    {
        const int by = rng.nextBool() ? 1 : -1;
        for (auto& c : p) c = step (c, by);
    }
    else if (kind == "end")
    {
        const size_t half = juce::jmax<size_t> (1, p.size() / 2);
        const auto tail = line (p[half - 1], (int) (p.size() - half) + 1);
        p.resize (half);
        p.insert (p.end(), tail.begin() + 1, tail.end());
    }
    else
    {
        // Varied: one or two notes to a neighbouring degree.
        for (int k = rng.nextBool() ? 2 : 1; k > 0; --k)
        {
            auto& c = p[(size_t) rng.nextInt ((int) p.size())];
            c = step (c, rng.nextBool() ? 1 : -1);
        }
    }
    return out;
}

SongWriter::Motif SongWriter::blockEnd (Motif bar)
{
    // The last note moved to a degree drawn from the songs' block ends, nearest the note before.
    auto& p = bar.second;
    const auto d = writer.draw (song.blockEnd);
    if (p.empty() || ! d) return bar;
    const int before = p.size() > 1 ? p[p.size() - 2] : p.back();
    int best = p.back(), dist = -1;
    for (int o = -2; o <= 3; ++o)
        if (const int c = cents (*d + n * o); inRange (c) && (dist < 0 || std::abs (c - before) < dist))
        {
            best = c;
            dist = std::abs (c - before);
        }
    p.back() = best;
    return bar;
}

SongWriter::Motif SongWriter::ending (Motif bar)
{
    // The bar's notes up to a measured cadence to the tonic.
    auto& [onsets, p] = bar;
    if (p.empty()) return bar;
    const size_t keep = juce::jmax<size_t> (1, p.size() > 3 ? p.size() - 3 : 1);
    const int last = p[keep - 1], held = p.back();
    auto end = writer.cadence (last, 0, true);
    if (! end) end = writer.cadence (last, 0, false);
    p.resize (keep);
    if (end) p.insert (p.end(), end->begin(), end->end());
    else     p.push_back (writer.place (0, held, false));
    const int lastStep = barBeats * song.grid - 1;
    if (onsets.size() > p.size()) onsets.resize (p.size());
    while (onsets.size() < p.size())   // the cadence needs more onsets than the bar had
        onsets.push_back (juce::jmin (lastStep, onsets.empty() ? 0 : onsets.back() + 1));
    return bar;
}

std::vector<bool> SongWriter::neighbours (std::vector<int>& p)
{
    // A lower neighbour in the mode becomes the chromatic one, a semitone under (measured share).
    std::vector<bool> marks (p.size(), false);
    for (size_t i = 1; i + 1 < p.size(); ++i)
        if (p[i - 1] == p[i + 1] && p[i - 1] - p[i] > 0 && p[i - 1] - p[i] <= 200 && rng.nextFloat() < song.chromaticLower)
        {
            p[i] = p[i - 1] - 100;
            marks[i] = true;
        }
    return marks;
}

std::vector<SongWriter::Bar> SongWriter::bars (int count, bool cadence)
{
    std::vector<Motif> out;
    if (! usable()) return {};
    Counts<juce::String> same;
    for (auto& [k, w] : song.bars.items) if (k != "new") same.items.push_back ({ k, w });

    while ((int) out.size() < count)
    {
        // One 4-bar block in a measured form: a letter seen before is that motif again (changed as
        // the songs change it), a new letter a new motif.
        const auto form = writer.draw (song.forms).value_or ("ABCD");
        std::map<juce::juce_wchar, Motif> seen;
        std::vector<Motif> letters;
        for (auto letter : form)
        {
            if ((int) out.size() >= count) break;
            Motif bar;
            if (const auto it = seen.find (letter); it != seen.end())
                bar = vary (it->second, writer.draw (same).value_or ("exact"));
            else if (seen.empty() && ! out.empty())
            {
                // A block's first bar against the last bar before it.
                const auto kind = writer.draw (song.bars).value_or ("new");
                bar = kind == "new" ? newMotif (&out.back()) : vary (out.back(), kind);
            }
            else
                bar = fresh (out.empty() ? nullptr : &out.back(), letters);
            if (seen.emplace (letter, bar).second) letters.push_back (bar);
            out.push_back (std::move (bar));
        }
        out.back() = blockEnd (out.back());
    }
    if (cadence) out.back() = ending (out.back());

    std::vector<Bar> bars;
    for (auto& [onsets, pitches] : out)
    {
        Bar b { onsets, pitches, {} };
        b.chromatic = neighbours (b.pitches);
        bars.push_back (std::move (b));
    }
    return bars;
}
} // namespace sp::karvan::mel
