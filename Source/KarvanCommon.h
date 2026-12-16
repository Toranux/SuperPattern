#pragma once
#include "Device.h"
#include <array>
#include <cstring>

namespace sp
{
/**
    What the Karvan devices (Karvan Drum, Karvan Melody) share: the catalogue of regions and styles
    (rhythmic cycles), the rhythm of a pattern (cycle, beat groups, cycles, step size, swing),
    sections, and the transport (pattern switches wait for the end of the playing loop).
*/
namespace karvan
{
constexpr int kBanks     = 4;
constexpr int kPerBank   = 8;
constexpr int kPatterns  = kBanks * kPerBank;
constexpr int kMaxSteps  = 64;     // all cycles of a pattern together
constexpr int kMaxGroups = 16;     // beat groups of one cycle (e.g. 2+2+3)
constexpr int kMaxRegionGroups = 8;
constexpr int kDrumParts = 5;      // the parts of Karvan Drum (a style names their instruments)

// Step sizes.
constexpr int kNumResolutions = 5;
inline const char* kResolutionNames[kNumResolutions] = { "1/8", "1/8T", "1/16", "1/16T", "1/32" };
inline const double kResolutionBeats[kNumResolutions] = { 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
enum { R8 = 0, R8T, R16, R16T, R32 };

/** What a pattern is for in a song. The generators write it differently. */
enum class Section { Groove = 0, Variation, Fill, Break, Intro, Ending };
constexpr int kNumSections = 6;
inline const char* kSectionNames[kNumSections] = { "Groove", "Variation", "Fill", "Break", "Intro", "Ending" };

inline const int kCycleChoices[] = { 1, 2, 4 };

//==============================================================================
/** How a tradition plays its percussion. */
struct School
{
    int   ornament;      // 0 hand alternation (tek-ka), 1 Persian (bak, peleng, riz), 2 Indian (bols stay, te-ka in between)
    float density;       // how many ornaments at full complexity
    float pickup;        // a ka just before a dum
    float roll;          // rolls in variations
    float slap;          // slaps in variations
    int   fill;          // 0 tek stream, 1 riz roll, 2 tihai, 3 mallet and switch (tapan)
    float stick;         // bass drum: the thin stick fills the off-beats
    bool  interlock;     // claps in two interlocking groups
};

struct Region
{
    const char* id;
    const char* name;
    const char* groups[kMaxRegionGroups];
    School school;
    const char* help;
};
extern const Region kRegions[];
extern const int kNumRegions;

/** A rhythmic cycle of one tradition. Strings are one cycle, one letter per step. */
struct Style
{
    const char* id;            // stored in projects, never change it
    const char* name;
    int region, group;
    const char* meter;         // as musicians write it
    int resolution;
    const char* grouping;      // beat groups in steps, e.g. "6+4+4"
    const char* skeleton;      // the cycle itself (usul, iqa, theka): what never moves
    const char* instruments[kDrumParts];   // Karvan Drum: default instrument of each part ("" = none)
    const char* parts[kDrumParts];         // Karvan Drum: a part written out (nullptr = derived from the skeleton)
    int tempoLo, tempoHi;
    float swing;
    const char* help;
};
extern const Style kStyles[];
extern const int kNumStyles;
int findStyle (const juce::String& idOrName);     // -1 if unknown
/** The style each of the 32 patterns starts with (bank A Persian, B Arabic and the Gulf,
    C Turkish, Balkan and Greek, D India and Central Asia). */
extern const char* const kStartStyles[kPatterns];
/** The beat groups of a style; returns how many. */
int parseGrouping (const char* text, int* out);

/** A fixed hash of a step and a number: humanize and thinning are the same on every pass. */
float noise (long long step, int i);
long long wrap (long long v, long long m);

//==============================================================================
/** The rhythm of a pattern: one cycle of `length` steps in beat groups, written out `cycles` times. */
struct Rhythm
{
    int   length = 16, cycles = 1, resolution = R16, numGroups = 0;
    int   groups[kMaxGroups] {};
    float swing = 0.0f;

    int    totalSteps() const;                      // cycles x length, never more than kMaxSteps
    double stepBeats() const;
    double stepTime (long long step, float swingAmount) const;
    bool   isGroupStart (int stepInCycle) const;
    int    pulse() const;                           // steps per eighth note
    juce::String groupingText() const;
    /** Takes the style's cycle length, groups, step size and swing; fewer cycles if they don't fit. */
    void   setFromStyle (int style);
};

/** The pattern values both devices share (generator settings and rhythm). */
struct PatternBase
{
    PatternBase() { for (auto& g : groups) g = 0; }
    std::atomic<int>   style { 0 };
    std::atomic<int>   section { 0 };
    std::atomic<int>   cycles { 1 };
    std::atomic<int>   seed { 1 };
    std::atomic<float> complexity { 0.4f };
    std::atomic<int>   resolution { R16 };
    std::atomic<float> swing { 0.0f };
    std::atomic<int>   length { 16 };       // steps of one cycle
    std::atomic<int>   numGroups { 0 };
    std::array<std::atomic<int>, kMaxGroups> groups;
};

struct PatternDataBase : Rhythm
{
    int   style = 0, section = 0, seed = 1;
    float complexity = 0.4f;

    void readFrom (const PatternBase&);
    void writeTo (PatternBase&) const;              // checks the ranges
    void saveTo (juce::XmlElement&) const;
    void loadFrom (const juce::XmlElement&);
};
} // namespace karvan

//==============================================================================
/** Base of the Karvan devices: pattern selection and the transport. A pattern switch waits for
    the end of the playing loop (odd meters don't fill whole bars). */
class KarvanDevice : public Device
{
public:
    using Device::Device;

    std::atomic<int>  selectedPattern { 0 };
    std::atomic<int>  pendingPattern  { -1 };
    std::atomic<bool> muted { false };
    std::atomic<int>  currentStep { -1 };

    void render (const Block&, juce::MidiBuffer&) override;
    void stopped (juce::MidiBuffer&) override;
    int  numPatterns() const override { return karvan::kPatterns; }
    int  currentPattern() const override { return selectedPattern.load(); }
    void followTimeline (int p) override;
    void renderPattern (int p, double fromPpq, double toPpq, double originPpq, const Block&, juce::MidiBuffer&) override;
    void requestPattern (int index) override;

protected:
    /** Audio thread: play pattern p in [fromPpq, toPpq) with its first step at originPpq. */
    virtual void play (int p, double fromPpq, double toPpq, double originPpq, const Block&, juce::MidiBuffer&) = 0;
    /** Called when the device stops (after the pending note-offs went out). */
    virtual void stoppedPlaying (juce::MidiBuffer&) {}

private:
    double playOrigin = 0.0;   // audio thread: where the playing pattern's first step is
};
} // namespace sp
