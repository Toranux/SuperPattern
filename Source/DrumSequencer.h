#pragma once
#include "Device.h"
#include <array>

namespace sp
{
namespace drum
{
constexpr int kLanes     = 10;
constexpr int kMaxSteps  = 64;
constexpr int kBanks     = 4;
constexpr int kPerBank   = 8;
constexpr int kPatterns  = kBanks * kPerBank;
constexpr int kPageSize  = 16;

constexpr int kNumResolutions = 13;
inline const char* kResolutionNames[kNumResolutions] = {
    "1/2", "1/2T", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T", "1/64", "1/64T", "1/128" };
inline const double kResolutionBeats[kNumResolutions] = {
    2.0, 4.0 / 3.0, 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 1.0 / 12.0, 0.0625, 1.0 / 24.0, 0.03125 };
constexpr int kDefaultResolution = 6; // 1/16

inline const int kDefaultNotes[kLanes] = { 36, 38, 42, 46, 39, 41, 45, 49, 51, 37 };

enum Level : uint8_t { Off = 0, Soft = 1, Medium = 2, Hard = 3 };

struct Step
{
    std::atomic<uint8_t> level { Off };
    std::atomic<bool>    flam  { false };
    std::atomic<bool>    tie   { false };   // continues the note of the previous step (no new hit)
};

struct Pattern
{
    std::array<std::array<Step, kMaxSteps>, kLanes> steps;
    std::atomic<int>  length     { 16 };
    std::atomic<int>  resolution { kDefaultResolution };
    std::atomic<bool> shuffle    { false };
};

struct PatternData
{
    uint8_t level[kLanes][kMaxSteps] {};
    bool    flam [kLanes][kMaxSteps] {};
    bool    tie  [kLanes][kMaxSteps] {};
    int     length = 16;
    int     resolution = kDefaultResolution;
    bool    shuffle = false;
};
} // namespace drum

//==============================================================================
/** Drum pattern step sequencer: 10 lanes, up to 64 steps, 32 patterns in banks A-D. */
class DrumSequencer : public Device
{
public:
    static constexpr const char* typeID = "drum-pattern";

    // Timeline parameters (indices into getParams())
    enum Param { pVolume = 0, pGate, pVelocity, pShuffle, pFlam, pMute };

    DrumSequencer();

    std::array<drum::Pattern, drum::kPatterns> patterns;
    std::array<std::atomic<int>, drum::kLanes> notes;

    std::atomic<int>   selectedPattern { 0 };
    std::atomic<int>   pendingPattern  { -1 };
    std::atomic<bool>  muted { false };
    std::atomic<float> shuffleAmount { 0.5f };
    std::atomic<float> flamMs { 20.0f };
    std::atomic<float> gate { 0.5f };
    std::atomic<int>   velSoft { 45 }, velMed { 90 }, velHard { 127 };
    std::atomic<int>   currentStep { -1 };

    // Device
    void render (const Block&, juce::MidiBuffer&) override;
    void stopped (juce::MidiBuffer&) override;
    void saveState (juce::XmlElement&) const override;
    void loadState (const juce::XmlElement&) override;

    // Timeline
    int    numPatterns() const override { return drum::kPatterns; }
    double patternBeats (int p) const override;
    int    currentPattern() const override { return selectedPattern.load(); }
    void   followTimeline (int p) override;
    void   renderPattern (int p, double fromPpq, double toPpq, double originPpq, const Block&, juce::MidiBuffer&) override;
    const std::vector<timeline::Param>& getParams() const override;

    // Remote control (Source/Control/DrumRemote.cpp)
    control::FieldList settingsFields() override;
    juce::var getPattern (int p) override;
    void setPattern (int p, const juce::var&) override;
    juce::var describePattern() override;
    bool isPatternUsed (int p) const override;
    std::vector<control::Action> actions() override;

    // Editing (message thread)
    void requestPattern (int index) override;
    drum::PatternData snapshot (int p) const;
    void restore (int p, const drum::PatternData&);
    void clearPattern (int p);
    void shiftPattern (int p, int direction, int lane = -1);
    void randomize (int p, int lane = -1);
    void alter (int p, int lane = -1);
    juce::File writeMidiFile (int p, double bpm, const juce::File&) const override;

    int velocityFor (uint8_t level) const;

    /** Number of tied steps following a hit at step s (0 = normal short note). */
    static int tiesAfter (const drum::Pattern&, int lane, int s, int length);
    static int tiesAfter (const drum::PatternData&, int lane, int s, int length);
    static double stepTime (long long k, double stepLen, bool shuffle, float amount);

private:
    void generate (int patternIndex, double fromPpq, double toPpq, double originPpq, const Block&, juce::MidiBuffer&);
};
} // namespace sp
