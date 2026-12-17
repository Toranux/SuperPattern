#pragma once
#include "Device.h"
#include <array>

namespace sp
{
namespace mono
{
constexpr int kMaxSteps  = 32;
constexpr int kBanks     = 4;
constexpr int kPerBank   = 8;
constexpr int kPatterns  = kBanks * kPerBank;
constexpr int kOctaves   = 5;            // the note lane shows one of five octaves
constexpr int kLowestC   = 36;           // C1 (middle C = C3 = 60)
constexpr int kDefaultNote = 60;
constexpr int kDefaultGate = 100;        // velocity of a step that gets a note drawn on it
constexpr int kEmpty     = -1;           // curve value of an empty step
constexpr int kChain     = 256;          // a run of tied steps of the same pitch restarts every 256 steps

constexpr int kNumResolutions = 13;
inline const char* kResolutionNames[kNumResolutions] = {
    "1/2", "1/2T", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T", "1/64", "1/64T", "1/128" };
inline const double kResolutionBeats[kNumResolutions] = {
    2.0, 4.0 / 3.0, 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 1.0 / 12.0, 0.0625, 1.0 / 24.0, 0.03125 };
constexpr int kDefaultResolution = 6;    // 1/16

enum class Direction { Forward = 0, Backward = 1, PingPong = 2, Random = 3 };
constexpr int kNumDirections = 4;
inline const char* kDirectionNames[kNumDirections] = { "Forward", "Backward", "Ping-pong", "Random" };

/** Where the curve lane goes. */
enum class CurveDest { Off = 0, CC = 1, PitchBend = 2, Pressure = 3 };
constexpr int kNumCurveDests = 4;
inline const char* kCurveDestNames[kNumCurveDests] = { "Off", "CC", "Pitch bend", "Aftertouch" };

/** Scale 0 = chromatic, 1..12 = the modes of the Melody sequencer. */
constexpr int kNumScales = 13;

struct Pattern
{
    Pattern()
    {
        for (auto& n : note)  n = kDefaultNote;
        for (auto& g : gate)  g = 0;
        for (auto& t : tie)   t = false;
        for (auto& c : curve) c = kEmpty;
    }

    std::array<std::atomic<int>,  kMaxSteps> note;    // MIDI note 0-127
    std::array<std::atomic<int>,  kMaxSteps> gate;    // velocity 1-127, 0 = no note
    std::array<std::atomic<bool>, kMaxSteps> tie;     // hold into the next step (legato)
    std::array<std::atomic<int>,  kMaxSteps> curve;   // 0-127, kEmpty = nothing drawn
    std::atomic<int>  length     { 16 };
    std::atomic<int>  resolution { kDefaultResolution };
    std::atomic<int>  direction  { 0 };
    std::atomic<bool> shuffle    { false };
};

struct PatternData
{
    PatternData()
    {
        for (auto& n : note)  n = kDefaultNote;
        for (auto& c : curve) c = kEmpty;
    }

    int  note[kMaxSteps];
    int  gate[kMaxSteps] {};
    bool tie[kMaxSteps] {};
    int  curve[kMaxSteps];
    int  length = 16, resolution = kDefaultResolution, direction = 0;
    bool shuffle = false;

    bool isEmpty() const;
};
} // namespace mono

//==============================================================================
/** Monophonic step sequencer with three lanes per step: note, gate (velocity + tie) and
    a curve that goes out as a CC, pitch bend or aftertouch. 32 patterns in banks A-D. */
class MonoSequencer : public Device
{
public:
    static constexpr const char* typeID = "mono-pattern";

    // Timeline parameters (indices into getParams())
    enum Param { pVolume = 0, pGate, pVelocity, pShuffle, pTranspose, pMute };

    MonoSequencer();

    std::array<mono::Pattern, mono::kPatterns> patterns;

    std::atomic<int>   selectedPattern { 0 };
    std::atomic<int>   pendingPattern  { -1 };
    std::atomic<bool>  muted { false };
    std::atomic<float> gate { 0.5f };            // length of an untied note, fraction of a step
    std::atomic<float> shuffleAmount { 0.5f };
    std::atomic<int>   transpose { 0 };          // semitones, applied on output
    std::atomic<int>   key { 0 };                // scale root (0 = C)
    std::atomic<int>   scale { 0 };              // 0 = chromatic
    std::atomic<int>   viewOctave { 2 };         // octave shown in the note lane (0 = C1 ... 4 = C5)
    std::atomic<int>   curveDest { (int) mono::CurveDest::CC };
    std::atomic<int>   curveCC { 74 };
    std::atomic<bool>  bipolar { false };
    std::atomic<bool>  curveSmooth { false };    // glide between steps instead of jumping
    std::atomic<int>   currentStep { -1 };       // step being played, for the UI
    std::atomic<int>   lastNote { -1 };

    // Device
    void render (const Block&, juce::MidiBuffer&) override;
    void stopped (juce::MidiBuffer&) override;
    void saveState (juce::XmlElement&) const override;
    void loadState (const juce::XmlElement&) override;

    // Timeline
    int    numPatterns() const override { return mono::kPatterns; }
    double patternBeats (int p) const override;
    int    currentPattern() const override { return selectedPattern.load(); }
    void   followTimeline (int p) override;
    void   renderPattern (int p, double fromPpq, double toPpq, double originPpq, const Block&, juce::MidiBuffer&) override;
    const std::vector<timeline::Param>& getParams() const override;

    // Remote control (Source/Control/MonoRemote.cpp)
    control::FieldList settingsFields() override;
    juce::var getPattern (int p) override;
    void setPattern (int p, const juce::var&) override;
    juce::var describePattern() override;
    bool isPatternUsed (int p) const override;
    std::vector<control::Action> actions() override;

    // Editing (message thread)
    void requestPattern (int index) override;
    mono::PatternData snapshot (int p) const;
    void restore (int p, const mono::PatternData&);
    void clearPattern (int p);
    void shiftSteps (int p, int direction);           // rotate one step left (-1) or right (+1)
    void transposePattern (int p, int semitones);     // notes only, the curve stays
    void reversePattern (int p);
    void doublePattern (int p);                       // steps 1..n copied to n+1..2n
    void randomizePattern (int p, juce::Random&);
    void alterPattern (int p, juce::Random&);         // small changes; an empty pattern stays empty
    juce::File writeMidiFile (int p, double bpm, const juce::File&) const override;
    bool inScale (int note) const;
    /** Nearest note of the scale (ties go down). */
    int  snapToScale (int note) const;

    //==========================================================================
    // Pure functions (engine, UI, export and tests).
    struct Note
    {
        int pitch = -1;          // -1 = nothing starts here
        int velocity = 0;
        double lengthBeats = 0;
        bool legato = false;     // ends on the next note-on (a tie into another pitch)
    };

    static int    stepCount (const mono::PatternData&);
    static double stepBeats (const mono::PatternData&);
    /** Steps in one full cycle of the play order (ping-pong goes there and back). */
    static int    cycleSteps (const mono::PatternData&);
    /** Which step of the pattern plays at count k (k = 0 is the first step of the pattern). */
    static int    orderAt (const mono::PatternData&, long long k);
    /** Start of count k in beats from the pattern start, shuffle included. */
    static double stepTime (const mono::PatternData&, long long k, float shuffleAmount);
    /** The note of count k carries on through count k + 1 (tie into the same pitch). */
    static bool   linked (const mono::PatternData&, long long k);
    static Note   noteAt (const mono::PatternData&, long long k, float gate, float shuffleAmount,
                          int transpose, float velocityScale);
    /** Curve value as sent (0-127), or -1 when the destination is off. Empty steps give 0 or,
        bipolar, the centre. */
    static int    curveOut (const mono::PatternData&, long long k, bool bipolar);
    /** The MIDI message for a curve value (0-127) on a destination. */
    static juce::MidiMessage curveMessage (mono::CurveDest, int channel, int cc, int value, bool bipolar);

private:
    void generate (int patternIndex, double fromPpq, double toPpq, double originPpq, const Block&, juce::MidiBuffer&);
    void sendCurve (int value, juce::int64 at, juce::MidiBuffer* now, int offset);

    mono::PatternData renderCache;   // reused on the audio thread (no allocation)
    int lastCurve = -1;              // audio thread: last curve value sent
    int heldPitch = -1;              // audio thread: the note that is sounding ...
    juce::int64 heldUntil = 0;       // ... and the sample of its note-off
};
} // namespace sp
