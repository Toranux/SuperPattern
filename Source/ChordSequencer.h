#pragma once
#include "Device.h"
#include <array>
#include <cstring>

namespace sp
{
namespace chord
{
constexpr int kBanks     = 4;
constexpr int kPerBank   = 8;
constexpr int kPatterns  = kBanks * kPerBank;
constexpr int kMaxBars   = 8;
constexpr int kMaxSteps  = 32;           // longest rhythm
constexpr int kMaxVoices = 8;            // notes in one chord voicing
constexpr int kMaxHits   = 40;           // notes one stroke can play (a rasgueado: 4 strums)

inline const int kBarChoices[] = { 1, 2, 4, 8 };

// Step sizes. Only values that fill a 4/4 bar with whole steps.
constexpr int kNumResolutions = 4;
inline const char* kResolutionNames[kNumResolutions] = { "1/8", "1/8T", "1/16", "1/16T" };
inline const int kStepsPerBar[kNumResolutions] = { 8, 12, 16, 24 };
constexpr int kDefaultResolution = 2;

enum class Instrument { Guitar = 0, Piano = 1 };
constexpr int kNumInstruments = 2;
inline const char* kInstrumentNames[kNumInstruments] = { "Guitar", "Piano" };

/** Chord type of a bar, built from the scale (so it always stays in key). */
enum class ChordType { Triad = 0, Seventh, Sixth, Add9, Sus2, Sus4, Power };
constexpr int kNumChordTypes = 7;
inline const char* kChordTypeNames[kNumChordTypes] = { "Triad", "7th", "6th", "Add9", "Sus2", "Sus4", "Power" };

/** Techniques, grouped per instrument (the style buttons of the panel). */
constexpr int kMaxCategories = 4;
inline const int kNumCategories[kNumInstruments] = { 4, 3 };
inline const char* kCategoryNames[kNumInstruments][kMaxCategories] = {
    { "Strumming", "Arpeggios", "Percussive", "Pulgar" },
    { "Block chords", "Arpeggios", "Bass + chord", "" } };

/** A ready-made rhythm for one technique. Picking it writes its rhythm into the pattern. */
struct Style
{
    const char* id;          // stored in projects, never change it
    const char* name;
    int instrument, category;
    const char* rhythm;      // one stroke per step (see the stroke letters below)
    int resolution;
    bool sustain;            // let ring
    const char* help;
};
extern const Style kStyles[];
extern const int kNumStyles;
/** Index of a style by id, -1 if there is none. */
int findStyle (const juce::String& id);

/** The stroke letters of a rhythm. Capital = normal, small letter = soft (ghost note).
    Digits play one note of the chord, 1 = the lowest; past the top they climb on in octaves. */
inline const char* kStrokeLetters = ".-DUXMR<>BFOTP123456789";
inline bool isStroke (juce::juce_wchar c)
{
    return c > 0 && c < 128 && std::strchr (kStrokeLetters, (int) juce::CharacterFunctions::toUpperCase (c)) != nullptr;
}

struct Pattern
{
    Pattern()
    {
        for (auto& r : rhythm) r = '.';
        for (auto& c : chords) c = 0;
        for (auto& t : types)  t = 0;
    }

    std::atomic<int>  bars       { 4 };
    std::atomic<int>  resolution { kDefaultResolution };
    std::atomic<int>  length     { 16 };     // rhythm steps, repeated over the bars
    std::atomic<int>  style      { 0 };      // the style picked last (index into kStyles)
    std::atomic<bool> sustain    { false };  // let ring: notes sound until something stops them
    std::array<std::atomic<int>, kMaxSteps> rhythm;   // stroke letters
    std::array<std::atomic<int>, kMaxBars>  chords;   // scale degree 0-6 per bar
    std::array<std::atomic<int>, kMaxBars>  types;    // ChordType per bar
};

struct PatternData
{
    PatternData()
    {
        for (auto& r : rhythm) r = '.';
    }

    int  bars = 4, resolution = kDefaultResolution, length = 16, style = 0;
    bool sustain = false;
    char rhythm[kMaxSteps];
    int  chords[kMaxBars] { 0, 4, 5, 3, 0, 4, 5, 3 };
    int  types[kMaxBars] {};

    bool isEmpty() const;
};

/** The device settings the notes depend on. */
struct Setup
{
    int   instrument = 0;
    int   key = 0;               // 0 = C
    int   mode = 0;              // melody::kModeNames
    int   octave = 0;            // register, -2 .. +2
    int   velocity = 100;
    float gate = 0.9f;           // note length, fraction of the time to the next stroke
    float strumMs = 12.0f;       // time between two strings of a strum
    float swing = 0.0f;
    float humanize = 0.0f;       // 0-1: small random changes of timing and velocity
};

/** The notes of one chord, lowest first. Notes from `treble` on are the upper part
    (the top strings of a guitar, the right hand of a piano). */
struct Voicing
{
    int note[kMaxVoices] {};
    int count = 0;
    int treble = 1;
};

/** One note of a stroke. Times in beats from the start of its step. */
struct Hit
{
    int pitch = 0, velocity = 0;
    double start = 0, length = 0;
};

struct Stroke
{
    std::array<Hit, kMaxHits> hits {};
    int count = 0;
};
} // namespace chord

//==============================================================================
/** Chord pattern device: a chord per bar from the tonality, played by a guitar or a piano
    in one of many techniques (strums, arpeggios, muted rhythms, thumb bass, block chords ...).
    The rhythm is a row of strokes; the styles fill it in. 32 patterns in banks A-D. */
class ChordSequencer : public Device
{
public:
    static constexpr const char* typeID = "chord-pattern";

    // Timeline parameters (indices into getParams())
    enum Param { pVolume = 0, pGate, pVelocity, pStrum, pSwing, pHumanize, pKey, pOctave, pMute };

    ChordSequencer();

    std::array<chord::Pattern, chord::kPatterns> patterns;

    std::atomic<int>   instrument { 0 };
    std::atomic<int>   key { 0 };
    std::atomic<int>   mode { 0 };
    std::atomic<int>   octave { 0 };
    std::atomic<int>   velocity { 100 };
    std::atomic<float> gate { 0.9f };
    std::atomic<float> strum { 12.0f };      // ms between strings
    std::atomic<float> swing { 0.0f };
    std::atomic<float> humanize { 0.15f };
    std::atomic<int>   selectedPattern { 0 };
    std::atomic<int>   pendingPattern  { -1 };
    std::atomic<bool>  muted { false };
    std::atomic<int>   currentStep { -1 };   // position in the loop, for the UI
    std::atomic<int>   lastNote { -1 };

    // Device
    void render (const Block&, juce::MidiBuffer&) override;
    void stopped (juce::MidiBuffer&) override;
    void saveState (juce::XmlElement&) const override;
    void loadState (const juce::XmlElement&) override;

    // Timeline
    int    numPatterns() const override { return chord::kPatterns; }
    double patternBeats (int p) const override;
    int    currentPattern() const override { return selectedPattern.load(); }
    void   followTimeline (int p) override;
    void   renderPattern (int p, double fromPpq, double toPpq, double originPpq, const Block&, juce::MidiBuffer&) override;
    const std::vector<timeline::Param>& getParams() const override;

    // Remote control (Source/Control/ChordRemote.cpp)
    control::FieldList settingsFields() override;
    juce::var getPattern (int p) override;
    void setPattern (int p, const juce::var&) override;
    juce::var describePattern() override;
    juce::var describeExtra() override;
    bool isPatternUsed (int p) const override;
    std::vector<control::Action> actions() override;

    // Editing (message thread)
    void requestPattern (int index) override;
    chord::PatternData snapshot (int p) const;
    void restore (int p, const chord::PatternData&);
    chord::Setup setup() const;
    void applyStyle (int p, int style);              // writes the style's rhythm, step size and let ring
    void newHarmony (int p, juce::Random&);          // a new progression; mostly triads, a few colours
    void newPattern (int p, juce::Random&);          // a style of this instrument and a new progression
    void varyRhythm (int p, juce::Random&);          // small changes; an empty rhythm stays empty
    void clearPattern (int p);                       // rests only (chords and step size stay)
    void shiftRhythm (int p, int direction);
    juce::File writeMidiFile (int p, double bpm, const juce::File&) const override;
    /** Styles of the current instrument whose rhythm is exactly this pattern's ("" if it was edited). */
    juce::String styleName (int p) const;

    //==========================================================================
    // Pure music functions (used by the engine, the UI, the export and the tests).
    static int    stepsPerBar (const chord::PatternData&);
    static int    loopSteps (const chord::PatternData&);
    static double stepBeats (const chord::PatternData&);
    static double stepTime (const chord::PatternData&, long long step, float swing);
    static char   strokeAt (const chord::PatternData&, long long step);
    static int    barAt (const chord::PatternData&, long long step);
    static chord::Voicing voicing (const chord::Setup&, int degree, int type);
    /** The pitches a stroke plays, in the order they are played. */
    static int    strokePitches (const chord::PatternData&, const chord::Setup&, long long step, int* out);
    /** Every note started at `step`. beatsPerMs = bpm / 60000. */
    static chord::Stroke strokeNotes (const chord::PatternData&, const chord::Setup&, long long step, double beatsPerMs);
    /** Writes a style's rhythm, step size and let ring into a pattern. */
    static void   applyStyle (chord::PatternData&, int style);
    static juce::String chordName (const chord::Setup&, int degree, int type);
    static juce::String romanName (const chord::Setup&, int degree);

private:
    void generate (int patternIndex, double fromPpq, double toPpq, double originPpq, const Block&, juce::MidiBuffer&);
    chord::Setup playingSetup() const;    // setup() with the timeline's values
    chord::PatternData renderCache;       // reused on the audio thread (no allocation)
};
} // namespace sp
