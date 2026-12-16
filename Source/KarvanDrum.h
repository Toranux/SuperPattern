#pragma once
#include "KarvanCommon.h"

namespace sp
{
/**
    Karvan Drum: an automatic percussion ensemble for the music of the old caravan routes, from the
    Balkans over Turkey, the Arab world and Persia to Central Asia and India.

    A style (a rhythmic cycle of one tradition) is played by up to five parts: a hand drum, a bass
    drum, a frame drum, a metal idiophone and hands (claps, snaps, spoons). Each region has its own
    rules for how the parts are derived from the cycle, how it is ornamented, varied and filled.
*/
namespace karvan
{
constexpr int kParts         = kDrumParts;
constexpr int kMaxHits       = 64;     // notes one stroke can play (a long roll)
constexpr int kArticulations = 11;
constexpr int kAlternates    = 4;      // notes per sound, played in turn (tom1, tom2 ...)

/** The parts of the ensemble. */
enum class Role { Drum = 0, Bass, Frame, Metal, Hands };
inline const char* kRoleIds[kParts]   = { "drum", "bass", "frame", "metal", "hands" };
inline const char* kRoleNames[kParts] = { "Drum", "Bass drum", "Frame drum", "Metal", "Hands" };

/** The sounds of an instrument: Dum (low / centre), Tek (high / edge), Ka (other hand), Slap,
    Pop (snap, open tone), Shake (jingles, rings), a recorded Roll and Flam (when the kit has them;
    otherwise they are played stroke by stroke) and three extra sounds an instrument may name
    (the tombak's taragh, rat and khert). Each instrument names them its own way. */
inline const char* kArticulationIds[kArticulations] = { "dum", "tek", "ka", "slap", "pop", "shake", "roll", "flam", "x", "y", "z" };
inline const char* kArticulationLetters = "DTKSPJRFXYZ";
enum { kRoll = 6, kFlam = 7, kExtra = 8 };

/** Stroke letters. D T K S P J X Y Z one sound; B = D + T together (Dha), H = D + P together (Dhin);
    R = roll (riz), continued by '-'; F = flam (grace note, then T); '.' rest.
    A small letter is a ghost note (soft; the Ornaments knob thins them out). */
inline const char* kStrokeLetters = ".-DTKSPJBHRFXYZ";
inline bool isStroke (juce::juce_wchar c)
{
    return c > 0 && c < 128 && std::strchr (kStrokeLetters, (int) juce::CharacterFunctions::toUpperCase (c)) != nullptr;
}

/** A percussion instrument. `mode` says how it plays when the generator derives its part:
    frame: 1 = jingles shimmer between the strokes; metal: 0 beat groups, 1 gallop, 2 every pulse, 3 shake;
    hands: 0 claps, 1 snaps on the off-beats, 2 running (spoons, sticks). */
struct Instrument
{
    const char* id;          // stored in projects, never change it
    const char* name;
    int role;
    const char* origin;
    const char* sounds[kArticulations];   // "" or missing = this instrument doesn't have it
    int mode;
    int gm[kArticulations];               // default notes (General MIDI percussion); 0 = the role's default
};
extern const Instrument kInstruments[];
extern const int kNumInstruments;
int findInstrument (const juce::String& id);      // -1 if unknown
/** The default note of a sound, -1 if it has none (a recorded roll, flam or extra sound needs a kit). */
int defaultNote (int instrument, int articulation);
/** What an instrument calls a sound ("" if it doesn't have it). Every instrument can have a recorded roll and flam. */
juce::String soundName (int instrument, int articulation);

/** The notes of every sound of every instrument: up to kAlternates per sound (-1 = unused), played in turn. */
using KitNotes = std::array<std::array<std::array<int, kAlternates>, kArticulations>, 64>;

//==============================================================================
struct Pattern : PatternBase
{
    Pattern()
    {
        for (auto& i : instruments) i = -1;
        for (auto& o : on) o = true;
        for (auto& part : strokes)
            for (auto& s : part) s = '.';
    }

    std::array<std::atomic<int>, kParts>  instruments;   // index into kInstruments, -1 = none
    std::array<std::atomic<bool>, kParts> on;
    std::array<std::array<std::atomic<int>, kMaxSteps>, kParts> strokes;
};

struct PatternData : PatternDataBase
{
    PatternData()
    {
        for (auto& i : instruments) i = -1;
        for (auto& o : on) o = true;
        for (auto& part : strokes)
            for (auto& s : part) s = '.';
    }

    int  instruments[kParts];
    bool on[kParts];
    char strokes[kParts][kMaxSteps];

    bool isEmpty() const;
};

/** The device settings the notes depend on. */
struct Setup
{
    int   velocity = 110;
    float accent = 0.0f;       // 0-1: how much the start of a beat group / cycle stands out
    float ornaments = 1.0f;    // 0-1: how many ghost notes play
    float humanize = 0.0f;
    int   roll = 8;            // roll strokes per beat
    float levels[kParts] { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
    float swing = 0.0f;        // the pattern's, or the timeline's
    KitNotes notes {};          // per instrument (kNumInstruments <= 64)
};

/** One note. Times in beats from the start of its step. */
struct Hit
{
    int part = 0, pitch = 0, velocity = 0;
    double start = 0, length = 0;
};

struct Stroke
{
    std::array<Hit, kMaxHits> hits {};
    int count = 0;
};
} // namespace karvan

//==============================================================================
/** Karvan Drum: an automatic ensemble of oriental percussion. Pick a region and a style; the
    generator writes every part by the rules of that tradition (cycle, ornaments, variations,
    fills, tihai ...). Then fine-tune by hand. 32 patterns in banks A-D. */
class KarvanDrum : public KarvanDevice
{
public:
    static constexpr const char* typeID = "karvan-drum";

    // Timeline parameters (indices into getParams())
    enum Param { pVolume = 0, pVelocity, pAccent, pOrnaments, pSwing, pHumanize, pRoll, pMute };

    KarvanDrum();

    std::array<karvan::Pattern, karvan::kPatterns> patterns;
    /** The kit: per instrument and sound, up to four notes played in turn (-1 = unused). */
    std::array<std::array<std::array<std::atomic<int>, karvan::kAlternates>, karvan::kArticulations>, 64> notes;

    std::atomic<int>   velocity { 110 };
    std::atomic<float> accent { 0.0f };       // 0: every stroke as written
    std::atomic<float> ornaments { 1.0f };
    std::atomic<float> humanize { 0.0f };     // 0: exactly on the step
    std::atomic<int>   roll { 8 };
    std::atomic<bool>  splitChannels { false };   // part n plays on channel + n
    std::array<std::atomic<float>, karvan::kParts> levels;

    // Device
    void saveState (juce::XmlElement&) const override;
    void loadState (const juce::XmlElement&) override;

    // Timeline
    double patternBeats (int p) const override;
    const std::vector<timeline::Param>& getParams() const override;

    // Remote control (Source/Control/KarvanDrumRemote.cpp)
    control::FieldList settingsFields() override;
    juce::var getPattern (int p) override;
    void setPattern (int p, const juce::var&) override;
    juce::var describePattern() override;
    juce::var describeExtra() override;
    bool isPatternUsed (int p) const override;
    std::vector<control::Action> actions() override;

    // Editing (message thread)
    karvan::PatternData snapshot (int p) const;
    void restore (int p, const karvan::PatternData&);
    karvan::Setup setup() const;
    void applyStyle (int p, int style);              // the style's cycle, instruments and feel, then generate
    void regenerate (int p);                         // write the parts again from the pattern's settings
    void generateNew (int p, juce::Random&);         // the same, with a new seed
    void vary (int p, juce::Random&);                // a few small changes; the cycle stays
    void clearPattern (int p);
    void shiftPattern (int p, int direction);
    /** Ensemble presets: "full", "drums" (drum + bass), "percussion" (frame, metal, hands) or a role id alone. */
    void setEnsemble (int p, const juce::String& preset);
    void resetNotes();                               // back to General MIDI
    karvan::KitNotes kit() const;
    void setKit (const karvan::KitNotes&);
    /** The notes of one sound (empty = none). */
    std::vector<int> soundNotes (int instrument, int articulation) const;
    void setSoundNotes (int instrument, int articulation, const std::vector<int>&);
    juce::File writeMidiFile (int p, double bpm, const juce::File&) const override;

    //==========================================================================
    // Pure functions (used by the engine, the UI, the export and the tests).
    static char   strokeAt (const karvan::PatternData&, int part, long long step);
    /** The articulation that sounds for a letter on an instrument (missing sounds fall back), -1 = none. */
    static int    articulationFor (int instrument, char letter);
    /** Every note one part starts at `step`. beatsPerMs = bpm / 60000. */
    static karvan::Stroke strokeNotes (const karvan::PatternData&, const karvan::Setup&, int part, long long step, double beatsPerMs);
    /** Writes a style's cycle, instruments, step size and swing (not the strokes). */
    static void   applyStyle (karvan::PatternData&, int style);
    /** The generator: writes every part from the style, section, cycles, complexity and seed. */
    static void   generate (karvan::PatternData&);

private:
    void play (int patternIndex, double fromPpq, double toPpq, double originPpq, const Block&, juce::MidiBuffer&) override;
    karvan::Setup playingSetup (const karvan::PatternData&) const;
    karvan::PatternData renderCache;   // reused on the audio thread (no allocation)
};
} // namespace sp
