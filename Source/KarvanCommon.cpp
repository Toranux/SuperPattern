#include "KarvanCommon.h"

namespace sp
{
namespace karvan
{
long long wrap (long long v, long long m) { return m <= 0 ? 0 : ((v % m) + m) % m; }

float noise (long long step, int i)
{
    auto h = (juce::uint32) ((juce::uint64) step * 2654435761u + (juce::uint32) i * 40503u + 17u);
    h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
    return (float) (h & 0xffff) / 65535.0f;
}

int findStyle (const juce::String& idOrName)
{
    // Styles taken out since, with the one their projects open in.
    static const std::pair<const char*, const char*> retired[] = { { "fa-motrebi", "fa-zarbi-24" } };
    auto s = idOrName.trim();
    for (auto& [old, now] : retired)
        if (s.equalsIgnoreCase (old)) s = now;
    for (int i = 0; i < kNumStyles; ++i)
        if (s.equalsIgnoreCase (kStyles[i].id) || s.equalsIgnoreCase (kStyles[i].name))
            return i;
    return -1;
}

int parseGrouping (const char* text, int* out)
{
    int n = 0;
    for (auto& t : juce::StringArray::fromTokens (text, "+", {}))
        if (t.getIntValue() > 0 && n < kMaxGroups)
            out[n++] = t.getIntValue();
    return n;
}

//==============================================================================
int Rhythm::totalSteps() const
{
    return juce::jlimit (1, kMaxSteps, juce::jmax (1, length) * juce::jmax (1, cycles));
}

double Rhythm::stepBeats() const
{
    return kResolutionBeats[juce::jlimit (0, kNumResolutions - 1, resolution)];
}

double Rhythm::stepTime (long long k, float swingAmount) const
{
    const double len = stepBeats();
    return (double) k * len + ((k & 1) != 0 ? len * 0.5 * (double) swingAmount : 0.0);
}

bool Rhythm::isGroupStart (int i) const
{
    if (numGroups <= 0) return i % 4 == 0;
    int pos = 0;
    for (int g = 0; g < numGroups && pos <= i; ++g)
    {
        if (pos == i) return true;
        pos += juce::jmax (1, groups[g]);
    }
    return false;
}

int Rhythm::pulse() const
{
    switch (resolution)
    {
        case R16: case R16T: return 2;
        case R32: return 4;
        default:  return 1;
    }
}

juce::String Rhythm::groupingText() const
{
    juce::StringArray g;
    for (int i = 0; i < numGroups; ++i) g.add (juce::String (groups[i]));
    return g.joinIntoString ("+");
}

void Rhythm::setFromStyle (int styleIndex)
{
    const auto& st = kStyles[juce::jlimit (0, kNumStyles - 1, styleIndex)];
    resolution = st.resolution;
    swing = st.swing;
    length = juce::jlimit (1, kMaxSteps, (int) std::strlen (st.skeleton));
    numGroups = parseGrouping (st.grouping, groups);
    while (cycles > 1 && cycles * length > kMaxSteps)
        cycles /= 2;
}

//==============================================================================
void PatternDataBase::readFrom (const PatternBase& p)
{
    style      = p.style.load();
    section    = p.section.load();
    cycles     = p.cycles.load();
    seed       = p.seed.load();
    complexity = p.complexity.load();
    resolution = p.resolution.load();
    swing      = p.swing.load();
    length     = p.length.load();
    numGroups  = p.numGroups.load();
    for (int i = 0; i < kMaxGroups; ++i) groups[i] = p.groups[(size_t) i].load();
}

void PatternDataBase::writeTo (PatternBase& p) const
{
    const int len = juce::jlimit (1, kMaxSteps, length);
    int c = 1;
    for (int choice : kCycleChoices)
        if (choice <= cycles && choice * len <= kMaxSteps) c = choice;

    p.style      = juce::jlimit (0, kNumStyles - 1, style);
    p.section    = juce::jlimit (0, kNumSections - 1, section);
    p.cycles     = c;
    p.seed       = seed;
    p.complexity = juce::jlimit (0.0f, 1.0f, complexity);
    p.resolution = juce::jlimit (0, kNumResolutions - 1, resolution);
    p.swing      = juce::jlimit (0.0f, 1.0f, swing);
    p.length     = len;
    p.numGroups  = juce::jlimit (0, kMaxGroups, numGroups);
    for (int i = 0; i < kMaxGroups; ++i) p.groups[(size_t) i] = juce::jmax (0, groups[i]);
}

void PatternDataBase::saveTo (juce::XmlElement& e) const
{
    e.setAttribute ("style", kStyles[juce::jlimit (0, kNumStyles - 1, style)].id);
    e.setAttribute ("section", section);
    e.setAttribute ("cycles", cycles);
    e.setAttribute ("seed", seed);
    e.setAttribute ("complexity", (double) complexity);
    e.setAttribute ("resolution", resolution);
    e.setAttribute ("swing", (double) swing);
    e.setAttribute ("length", length);
    e.setAttribute ("grouping", groupingText());
}

void PatternDataBase::loadFrom (const juce::XmlElement& e)
{
    style = juce::jmax (0, findStyle (e.getStringAttribute ("style")));
    setFromStyle (style);
    section    = e.getIntAttribute ("section", 0);
    cycles     = e.getIntAttribute ("cycles", 1);
    seed       = e.getIntAttribute ("seed", 1);
    complexity = (float) e.getDoubleAttribute ("complexity", 0.4);
    resolution = e.getIntAttribute ("resolution", resolution);
    swing      = (float) e.getDoubleAttribute ("swing", swing);
    length     = e.getIntAttribute ("length", length);
    if (e.hasAttribute ("grouping"))
        numGroups = parseGrouping (e.getStringAttribute ("grouping").toRawUTF8(), groups);
}
} // namespace karvan

//==============================================================================
void KarvanDevice::render (const Block& b, juce::MidiBuffer& out)
{
    const int pp = pendingPattern.load();
    if (b.justStarted)
    {
        playOrigin = 0.0;
        if (pp >= 0)
        {
            selectedPattern = pp;
            pendingPattern = -1;
        }
    }
    else if (pp >= 0)
    {
        // Switch when the playing pattern has finished its loop.
        const double loop = juce::jmax (1.0e-3, patternBeats (selectedPattern.load()));
        const double nextLoop = playOrigin + std::ceil ((b.fromPpq - playOrigin) / loop - 1.0e-9) * loop;
        if (nextLoop < b.toPpq)
        {
            play (selectedPattern, b.fromPpq, nextLoop, playOrigin, b, out);
            selectedPattern = pp;
            pendingPattern = -1;
            playOrigin = nextLoop;
            play (pp, nextLoop, b.toPpq, playOrigin, b, out);
            return;
        }
    }
    play (selectedPattern, b.fromPpq, b.toPpq, playOrigin, b, out);
}

void KarvanDevice::stopped (juce::MidiBuffer& out)
{
    Device::stopped (out);
    currentStep = -1;
    playOrigin = 0.0;
    const int pp = pendingPattern.exchange (-1);
    if (pp >= 0) selectedPattern = pp;
    stoppedPlaying (out);
}

void KarvanDevice::followTimeline (int p)
{
    pendingPattern = -1;
    selectedPattern = juce::jlimit (0, karvan::kPatterns - 1, p);
}

void KarvanDevice::renderPattern (int p, double fromPpq, double toPpq, double originPpq, const Block& b, juce::MidiBuffer& out)
{
    play (juce::jlimit (0, karvan::kPatterns - 1, p), fromPpq, toPpq, originPpq, b, out);
}

void KarvanDevice::requestPattern (int index)
{
    index = juce::jlimit (0, karvan::kPatterns - 1, index);
    if (isPlaying.load()) pendingPattern = index;
    else                  selectedPattern = index;
}
} // namespace sp
