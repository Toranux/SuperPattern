#pragma once
#include "Device.h"
#include <array>

namespace sp
{
namespace melody
{
constexpr int kBanks     = 4;
constexpr int kPerBank   = 8;
constexpr int kPatterns  = kBanks * kPerBank;
constexpr int kMaxBars   = 8;
constexpr int kMaxLoop   = 256;          // steps in the longest loop (8 bars of 1/32)
constexpr int kRangeOct  = 3;            // the pitch range is always three octaves
constexpr int kMaxArp    = 5;
constexpr float kRest    = -1.0f;        // contour value for "no note"

// Loop lengths and step resolutions (straight values only, so a bar is a whole number of steps).
inline const int kBarChoices[] = { 1, 2, 4, 8 };
constexpr int kNumResolutions = 3;
inline const char* kResolutionNames[kNumResolutions] = { "1/8", "1/16", "1/32" };
inline const int kStepsPerBar[kNumResolutions] = { 8, 16, 32 };
constexpr int kDefaultResolution = 1;

// Tonality: 7 diatonic modes, 5 colour modes, plus Atonal (chromatic).
constexpr int kNumModes = 12;
constexpr int kAtonal   = kNumModes;
inline const char* kModeNames[kNumModes] = {
    "Major", "Dorian", "Phrygian", "Lydian", "Mixolydian", "Minor", "Locrian",
    "Harmonic minor", "Melodic minor", "Phrygian dominant", "Lydian dominant", "Mixolydian b6" };
inline const char* kModeShort[kNumModes] = {
    "Maj", "Dor", "Phr", "Lyd", "Mix", "Min", "Loc", "HMin", "MMin", "PhrD", "LydD", "Mixb6" };
inline const int kModeSteps[kNumModes][7] = {
    { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 9, 10 }, { 0, 1, 3, 5, 7, 8, 10 }, { 0, 2, 4, 6, 7, 9, 11 },
    { 0, 2, 4, 5, 7, 9, 10 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 1, 3, 5, 6, 8, 10 },
    { 0, 2, 3, 5, 7, 8, 11 }, { 0, 2, 3, 5, 7, 9, 11 }, { 0, 1, 4, 5, 7, 8, 10 }, { 0, 2, 4, 6, 7, 9, 10 },
    { 0, 2, 4, 5, 7, 8, 10 } };

enum class Harmony { Chord = 0, Beats = 1, Scale = 2 };      // which notes the contour may land on
constexpr int kNumHarmony = 3;
inline const char* kHarmonyNames[kNumHarmony] = { "Chord tones", "Chord on beats", "Whole scale" };

enum class Arp { Up = 0, Down = 1, UpDown = 2, Random = 3 };
constexpr int kNumArp = 4;
inline const char* kArpNames[kNumArp] = { "Up", "Down", "Up-Down", "Random" };

struct Pattern
{
    std::atomic<int> bars       { 4 };
    std::atomic<int> resolution { kDefaultResolution };
    std::atomic<int> ring       { 16 };     // rhythm cycle: 16 or 32 steps
    std::atomic<int> hits       { 6 };
    std::atomic<int> rotate     { 0 };
    std::atomic<int> ties       { 0 };      // own ring: 0..ring, independent of hits
    std::atomic<int> tieRotate  { 0 };
    std::atomic<int> arpNotes   { 1 };      // 1 = no arpeggio
    std::atomic<int> arpMode    { 0 };
    std::atomic<int> harmony    { 0 };
    std::array<std::atomic<int>, kMaxBars> chords;       // scale degree 0-6 per bar
    std::array<std::atomic<float>, kMaxLoop> contour;    // 0..1 = low..high, kRest = silent
};

struct PatternData
{
    int bars = 4, resolution = kDefaultResolution, ring = 16, hits = 6, rotate = 0;
    int ties = 0, tieRotate = 0, arpNotes = 1, arpMode = 0, harmony = 0;
    int   chords[kMaxBars] { 0, 4, 5, 3, 0, 4, 5, 3 };
    float contour[kMaxLoop] {};
};

/** Settings the pitch calculation needs (device level). */
struct Tonality
{
    int key = 0;          // 0 = C
    int mode = 0;         // 0..kNumModes-1, or kAtonal
    int lowNote = 48;     // bottom of the three-octave range
};
} // namespace melody

//==============================================================================
/** Melodic pattern device: rhythm ring + ties ring, tonality-driven harmony per bar,
    a drawn pitch contour and an automatic arpeggiator. 32 patterns in banks A-D. */
class MelodySequencer : public Device
{
public:
    static constexpr const char* typeID = "melody-pattern";

    // Timeline parameters (indices into getParams())
    enum Param { pVolume = 0, pGate, pVelocity, pAccent, pSwing, pGlide, pKey, pOctave, pMute };

    MelodySequencer();

    std::array<melody::Pattern, melody::kPatterns> patterns;

    std::atomic<int>   key { 0 };
    std::atomic<int>   mode { 0 };
    std::atomic<int>   octave { 2 };          // low end of the range is key + octave (C3 = 60)
    std::atomic<int>   selectedPattern { 0 };
    std::atomic<int>   pendingPattern  { -1 };
    std::atomic<bool>  muted { false };
    std::atomic<float> gate { 0.8f };         // fraction of the time to the next hit
    std::atomic<int>   velocity { 100 };
    std::atomic<int>   accent { 20 };         // added on beats
    std::atomic<float> swing { 0.0f };
    std::atomic<int>   bendRange { 12 };      // semitones; must match the pitch bend range of the synth
    std::atomic<float> glide { 0.5f };        // length of a tie's slide, in steps
    std::atomic<int>   currentStep { -1 };    // position in the loop, for the UI
    std::atomic<int>   currentRing { -1 };    // position in the rhythm ring, for the UI
    std::atomic<int>   lastNote { -1 };

    // Device
    void render (const Block&, juce::MidiBuffer&) override;
    void stopped (juce::MidiBuffer&) override;
    void saveState (juce::XmlElement&) const override;
    void loadState (const juce::XmlElement&) override;

    // Timeline
    int    numPatterns() const override { return melody::kPatterns; }
    double patternBeats (int p) const override;
    int    currentPattern() const override { return selectedPattern.load(); }
    void   followTimeline (int p) override;
    void   renderPattern (int p, double fromPpq, double toPpq, double originPpq, const Block&, juce::MidiBuffer&) override;
    const std::vector<timeline::Param>& getParams() const override;

    // Remote control (Source/Control/MelodyRemote.cpp)
    control::FieldList settingsFields() override;
    juce::var getPattern (int p) override;
    void setPattern (int p, const juce::var&) override;
    juce::var describePattern() override;
    bool isPatternUsed (int p) const override;
    std::vector<control::Action> actions() override;

    // Editing (message thread)
    void requestPattern (int index) override;
    melody::PatternData snapshot (int p) const;
    void restore (int p, const melody::PatternData&);
    void newHarmony (int p, juce::Random&);
    void newMelody (int p, juce::Random&);
    void clearMelody (int p);
    void shiftPattern (int p, int direction);
    juce::File writeMidiFile (int p, double bpm, const juce::File&) const override;
    melody::Tonality tonality() const;

    //==========================================================================
    // Pure music functions (used by the engine, the UI and the tests).
    /** A note started by a rhythm step. It is held through the tie steps after it. */
    struct Note { int pitch = -1; int velocity = 0; double lengthSteps = 0; };
    /** A tie step: the held note slides from `from` to `to` semitones above `base` (the played note). */
    struct Bend { bool valid = false; int base = -1; int from = 0; int to = 0; int nextEventSteps = 1; };

    static int  loopSteps (const melody::PatternData&);
    static bool isHit (const melody::PatternData&, long long step);
    static bool isTie (const melody::PatternData&, long long step);      // the ties ring has a tie here
    static bool isTieStep (const melody::PatternData&, long long step);  // a tie that is not overridden by a hit
    static int  eventIndex (const melody::PatternData&, int ringStep);    // notes + ties before this ring step
    /** Pitch sounding right before `step` (through ties back to a hit), -1 if silent. */
    static int  soundingBefore (const melody::PatternData&, const melody::Tonality&, long long step);
    static int  numPositions (const melody::Tonality&);                   // rows of the pitch pad
    static int  pitchOfPosition (const melody::Tonality&, int position);
    static bool isChordTone (const melody::Tonality&, int degreeOfChord, int position);
    static int  positionFor (const melody::PatternData&, const melody::Tonality&, long long step);  // -1 = rest
    static int  pitchAt (const melody::PatternData&, const melody::Tonality&, long long step);      // -1 = rest
    static Bend bendAt (const melody::PatternData&, const melody::Tonality&, long long step);
    static int  bendValue (double semitones, int range);                  // 14-bit pitch wheel value
    /** The note started by the hit at `step`. pitch == -1: nothing starts here. */
    static Note noteAt (const melody::PatternData&, const melody::Tonality&, long long step, float gate, int vel, int accent);
    static juce::String chordName (const melody::Tonality&, int degree);
    static juce::String romanName (const melody::Tonality&, int degree);
    /** A common chord progression for 8 bars (scale degrees 0-6); `bars` = 2 gets a call and answer. */
    static void makeProgression (int* chords, int bars, juce::Random&);

private:
    void generate (int patternIndex, double fromPpq, double toPpq, double originPpq, const Block&, juce::MidiBuffer&);
    melody::Tonality playingTonality() const;   // tonality() with the timeline's key / octave
    melody::PatternData renderCache;     // reused on the audio thread (no allocation)
    bool bendActive = false;             // audio thread: pitch wheel is not centred
};
} // namespace sp
