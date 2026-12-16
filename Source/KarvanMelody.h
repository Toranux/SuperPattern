#pragma once
#include "KarvanCommon.h"

namespace sp
{
/**
    Karvan Melody: the melodic half of the Karvan family. A pattern takes its rhythm from a Karvan
    style (the same catalogue as Karvan Drum) and its notes from a mode: a Persian dastgah or avaz,
    an Arabic maqam, a Turkish makam, a Greek dromos, an Azerbaijani mugham, a Central Asian maqom
    or an Indian raga, quarter tones included (sent as pitch bend).

    Four parts play it like a small ensemble: a lead, a second voice that plays the same melody in
    its own way (heterophony), an accompaniment (ostinato, chords or a sustained echo) and a bass or
    a drone. Each region has its own melodic rules.
*/
namespace karvan::mel
{
constexpr int kParts      = 4;
constexpr int kMaxDegrees = 7;
constexpr int kMaxHits    = 64;
constexpr int kNoDegree   = -100;

enum class Role { Lead = 0, Second, Accomp, Bass };
inline const char* kRoleIds[kParts]   = { "lead", "second", "accomp", "bass" };
inline const char* kRoleNames[kParts] = { "Lead", "Second voice", "Accompaniment", "Bass / drone" };

/** What happens on a step: N note, n soft note, C chord (the note with the mode's 3rd and 5th above),
    c soft chord, - the note before goes on, . rest. */
inline const char* kEventLetters = ".-NnCc";
inline bool isEvent (char c) { return c != 0 && std::strchr (kEventLetters, c) != nullptr; }
inline bool isOnset (char c) { return c == 'N' || c == 'n' || c == 'C' || c == 'c'; }

/** Ornaments of a note: g grace note (kan, tahrir), t trill, m mordent, s slide (meend, glissando),
    r tremolo (the riz of santur and tar), l chromatic (a semitone under the degree above: a lower
    neighbour as dance songs play it), . none. */
constexpr int kNumOrnaments = 7;
inline const char* kOrnamentLetters = ".gtmsrl";
inline const char* kOrnamentNames[kNumOrnaments] = { "None", "Grace", "Trill", "Mordent", "Slide", "Tremolo", "Chromatic" };
inline bool isOrnament (char c) { return c != 0 && std::strchr (kOrnamentLetters, c) != nullptr; }

/** A mode: its degrees in cents above the tonic (quarter tones are 50), the degree the melody
    leans on (shahed / ghammaz / guclu / vadi), the one it rests on (ist / qarar / karar), and how
    it moves (seyir). Ragas may skip degrees going up or down (aroha / avaroha). */
struct Mode
{
    const char* id;              // stored in projects, never change it
    const char* name;
    int region;                  // index into kRegions (for the menus)
    const char* family;          // dastgah, avaz, maqam, raga ...
    float cents[kMaxDegrees];
    int count;                   // degrees per octave (5-7)
    int shahed, ist;             // degree indices (shahed may be the octave: count)
    int seyir;                   // 0 rises from the tonic, 1 falls from above, 2 moves around the middle
    unsigned skipUp, skipDown;   // bit d set: degree d is left out going up / down
    const char* help;
    int moving = -1;             // a degree played higher going up than coming down (-1: none) ...
    float up = 0, down = 0;      // ... its cents going up and coming down (Hijaz's sixth: 850 / 800)
};
extern const Mode kModes[];
extern const int kNumModes;
int findMode (const juce::String& idOrName);     // -1 if unknown

/** A melodic instrument. `roles` is a bit set of the parts it can play (1 lead, 2 second, 4 accomp, 8 bass). */
struct Instrument
{
    const char* id;              // stored in projects, never change it
    const char* name;
    unsigned roles;
    const char* origin;
    int tonic;                   // MIDI note of the tonic C in its middle register (C3 = 60)
    int lo, hi;                  // range
    bool sustained;              // bowed or blown (plucked and struck instruments fade)
    bool tremolo;                // can play the riz (santur, tar, oud, qanun ...)
    bool drone;                  // tanpura, shruti box: a drone, not a bass line
};
extern const Instrument kInstruments[];
extern const int kNumInstruments;
int findInstrument (const juce::String& id);     // -1 if unknown

/** How a tradition makes a melody. */
struct School
{
    float step;            // chance of moving by step (else a leap)
    int   leap;            // largest leap in degrees
    float density;         // notes between the strokes of the cycle
    float ornament;        // how often a note is ornamented
    const char* ornaments; // which ornaments it uses
    float sequence;        // motifs repeated a degree higher / lower
    int   accomp;          // 0 ostinato on the cycle, 1 sustained echo of the lead, 2 chords on the off-beats
};
const School& schoolFor (int region);

/** The mode and instruments a style starts with (by its region and group). */
struct Defaults
{
    int mode;
    int instruments[kParts];
};
Defaults defaultsFor (int style);

//==============================================================================
struct Pattern : PatternBase
{
    Pattern()
    {
        for (auto& i : instruments) i = -1;
        for (auto& o : on) o = true;
        for (int r = 0; r < kParts; ++r)
            for (int i = 0; i < kMaxSteps; ++i)
            {
                events[(size_t) r][(size_t) i] = '.';
                degrees[(size_t) r][(size_t) i] = 0;
                ornaments[(size_t) r][(size_t) i] = '.';
            }
    }

    std::atomic<int> mode { 0 };
    std::array<std::atomic<int>, kParts>  instruments;
    std::array<std::atomic<bool>, kParts> on;
    std::array<std::array<std::atomic<int>, kMaxSteps>, kParts> events, degrees, ornaments;
};

struct PatternData : PatternDataBase
{
    PatternData()
    {
        for (auto& i : instruments) i = -1;
        for (auto& o : on) o = true;
        for (int r = 0; r < kParts; ++r)
            for (int i = 0; i < kMaxSteps; ++i)
            {
                events[r][i] = '.';
                degrees[r][i] = 0;
                ornaments[r][i] = '.';
            }
    }

    int  mode = 0;
    int  instruments[kParts];
    bool on[kParts];
    char events[kParts][kMaxSteps];
    int  degrees[kParts][kMaxSteps];    // scale degree from the tonic: 0 = tonic, 7 = an octave up (in a 7-note mode), -1 below
    char ornaments[kParts][kMaxSteps];

    bool isEmpty() const;
};

/** The device settings the notes depend on. */
struct Setup
{
    int   velocity = 100;
    float ornaments = 1.0f;     // how many ornaments play
    float humanize = 0.15f;
    float gate = 0.95f;         // note length, fraction of the time to the next note
    int   speed = 12;           // ornament and tremolo notes per beat
    int   key = 7;              // tonic: 0 = C ... 7 = G
    int   octave = 0;
    bool  microtones = true;    // quarter tones as pitch bend (else the nearest semitone)
    int   bendRange = 2;        // the synth's pitch bend range in semitones
    float swing = 0.0f;
    float levels[kParts] { 1.0f, 1.0f, 1.0f, 1.0f };
    int   octaves[kParts] {};
};

/** One note, or a pitch bend (pitch < 0). Times in beats from the start of its step. */
struct Hit
{
    int part = 0, pitch = 0, velocity = 0, bend = 8192;
    double start = 0, length = 0;
};

struct Notes
{
    std::array<Hit, kMaxHits> hits {};
    int count = 0;
};
} // namespace karvan::mel

//==============================================================================
/** Karvan Melody: an automatic melodic ensemble in the modes of the Persian, Arabic, Turkish,
    Balkan, Greek, Caucasian, Central Asian and Indian traditions. 32 patterns in banks A-D. */
class KarvanMelody : public KarvanDevice
{
public:
    static constexpr const char* typeID = "karvan-melody";

    // Timeline parameters (indices into getParams())
    enum Param { pVolume = 0, pVelocity, pOrnaments, pSwing, pHumanize, pGate, pKey, pOctave, pMute };

    KarvanMelody();

    std::array<karvan::mel::Pattern, karvan::kPatterns> patterns;

    std::atomic<int>   velocity { 100 };
    std::atomic<float> ornaments { 1.0f };
    std::atomic<float> humanize { 0.15f };
    std::atomic<float> gate { 0.95f };
    std::atomic<int>   speed { 12 };
    std::atomic<int>   key { 7 };                 // G: the usual tonic of Shur on the tar
    std::atomic<int>   octave { 0 };
    std::atomic<bool>  microtones { true };
    std::atomic<int>   bendRange { 2 };
    std::atomic<bool>  splitChannels { true };    // part n on channel + n (pitch bends need their own channel)
    std::array<std::atomic<float>, karvan::mel::kParts> levels;
    std::array<std::atomic<int>, karvan::mel::kParts>   octaves;

    // Device
    void saveState (juce::XmlElement&) const override;
    void loadState (const juce::XmlElement&) override;

    // Timeline
    double patternBeats (int p) const override;
    const std::vector<timeline::Param>& getParams() const override;

    // Remote control (Source/Control/KarvanMelodyRemote.cpp)
    control::FieldList settingsFields() override;
    juce::var getPattern (int p) override;
    void setPattern (int p, const juce::var&) override;
    juce::var describePattern() override;
    juce::var describeExtra() override;
    bool isPatternUsed (int p) const override;
    std::vector<control::Action> actions() override;

    // Editing (message thread)
    karvan::mel::PatternData snapshot (int p) const;
    void restore (int p, const karvan::mel::PatternData&);
    karvan::mel::Setup setup() const;
    void applyStyle (int p, int style);              // the style's rhythm (and its tradition's mode and instruments), then generate
    void regenerate (int p);
    void generateNew (int p, juce::Random&);
    void vary (int p, juce::Random&);                // a few ornaments and passing notes; the phrase ends stay
    void clearPattern (int p);
    void shiftPattern (int p, int direction);
    void transpose (int p, int degrees);             // every part by scale degrees
    juce::File writeMidiFile (int p, double bpm, const juce::File&) const override;

    //==========================================================================
    // Pure functions (used by the engine, the UI, the export and the tests).
    /** The pitch of a degree in semitones (fractional for quarter tones) for a part. */
    static double pitchOf (const karvan::mel::PatternData&, const karvan::mel::Setup&, int part, int degree);
    /** A note name with a quarter-tone mark, e.g. "A3" or "B3-50" (cents below). */
    static juce::String pitchName (double semitones);
    /** Every note (and pitch bend) one part starts at `step`. beatsPerMs = bpm / 60000. */
    static karvan::mel::Notes stepNotes (const karvan::mel::PatternData&, const karvan::mel::Setup&, int part, long long step, double beatsPerMs);
    /** True if two styles belong to the same tradition (region and group): then mode and instruments stay. */
    static bool   sameTradition (int styleA, int styleB);
    /** Takes a style's rhythm; with `withTradition` also the mode and instruments of its tradition. */
    static void   applyStyle (karvan::mel::PatternData&, int style, bool withTradition);
    /** The generator: writes every part from the style, mode, section, cycles, complexity and seed. */
    static void   generate (karvan::mel::PatternData&);

private:
    void play (int patternIndex, double fromPpq, double toPpq, double originPpq, const Block&, juce::MidiBuffer&) override;
    void stoppedPlaying (juce::MidiBuffer&) override;
    karvan::mel::Setup playingSetup (const karvan::mel::PatternData&) const;
    karvan::mel::PatternData renderCache;   // reused on the audio thread (no allocation)
    std::array<int, 16> sentBend {};        // audio thread: last pitch bend sent per channel (0 = none yet)
};
} // namespace sp
