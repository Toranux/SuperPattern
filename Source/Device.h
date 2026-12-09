#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>
#include "Timeline.h"
#include "Control/Remote.h"

namespace sp
{
//==============================================================================
/** Timing info handed to a device for one audio block. All positions in quarter notes. */
struct Block
{
    double fromPpq = 0.0;        // range to render: [fromPpq, toPpq)
    double toPpq = 0.0;
    double blockStartPpq = 0.0;  // position of sample 0 of this block
    double samplesPerQuarter = 0.0;
    double bpm = 120.0;
    bool   justStarted = false;  // first block after the device started playing
    int    numSamples = 0;
    int    tsNum = 4, tsDen = 4;
    juce::int64 sampleCounter = 0; // absolute sample position of sample 0

    int offsetFor (double ppq) const
    {
        return juce::jlimit (0, numSamples - 1, (int) ((ppq - blockStartPpq) * samplesPerQuarter));
    }
};

//==============================================================================
/**
    Base class for everything that lives in the rack.

    A new device type:
      1. subclass Device (audio/engine side) and implement render(), save/load,
      2. subclass sp::ui::DeviceBody for its panel (see UI/DeviceComponent.h),
      3. register both in DeviceRegistry.cpp.
*/
class Device
{
public:
    explicit Device (juce::String typeIdentifier) : typeId (std::move (typeIdentifier))
    {
        for (auto& a : automation)
            a = timeline::kUnset;
    }
    virtual ~Device() = default;

    const juce::String typeId;

    // ---- shared by every device (thread-safe) --------------------------------
    std::atomic<int>  channel   { 10 };
    std::atomic<bool> bypass    { false };   // completely off
    std::atomic<bool> running   { false };   // run on its own while the transport is stopped
    std::atomic<bool> isPlaying { false };   // for the UI

    // ---- message thread only -------------------------------------------------
    juce::String name;
    bool collapsed = false;

    // ---- audio thread ----------------------------------------------------------
    virtual void prepare (double sr)
    {
        sampleRate = sr;
        pending.clear();
        pending.reserve (1024);
    }

    /** Produce MIDI for block.fromPpq .. block.toPpq. Called only while playing. */
    virtual void render (const Block& block, juce::MidiBuffer& out) = 0;

    /** Called once when the device stops playing. Default: send pending note-offs. */
    virtual void stopped (juce::MidiBuffer& out) { flushNoteOffs (out); }

    /** Emit scheduled events that fall in this block. */
    void processDue (juce::int64 blockStart, int numSamples, juce::MidiBuffer& out)
    {
        const auto blockEnd = blockStart + numSamples;
        for (size_t i = 0; i < pending.size();)
        {
            if (pending[i].at < blockEnd)
            {
                out.addEvent (pending[i].msg, (int) juce::jlimit ((juce::int64) 0, (juce::int64) numSamples - 1, pending[i].at - blockStart));
                pending[i] = pending.back();
                pending.pop_back();
            }
            else ++i;
        }
    }

    // Transport bookkeeping, owned by the processor.
    bool   wasPlaying = false;
    bool   wasSoloRunning = false;
    double runOrigin = 0.0;

    // ---- timeline (see Timeline.h) -------------------------------------------
    timeline::Track track;

    /** Patterns this device has (0 = it has none and cannot be arranged). */
    virtual int numPatterns() const { return 0; }
    /** Length of one pass of pattern p in quarter notes. Audio thread safe. */
    virtual double patternBeats (int /*p*/) const { return 4.0; }
    /** The pattern shown / played when the timeline is off. */
    virtual int currentPattern() const { return 0; }
    /** Audio thread: the timeline switched to pattern p (show it, drop any queued switch). */
    virtual void followTimeline (int /*p*/) {}
    /** Audio thread: play pattern p in [fromPpq, toPpq), with its first step at originPpq. */
    virtual void renderPattern (int /*p*/, double /*fromPpq*/, double /*toPpq*/, double /*originPpq*/,
                                const Block&, juce::MidiBuffer&) {}
    /** Parameters a clip can change. Index 0 is always timeline::volumeParam(). */
    virtual const std::vector<timeline::Param>& getParams() const;

    double clipBeats (int clip, double barBeats) const;   // one clip, repeats included
    double trackBeats (double barBeats) const;            // the whole track
    /** Audio thread: render this block from the track (falls back to render() if it is empty). */
    void renderTimeline (const Block&, juce::MidiBuffer&, const timeline::Song&);
    /** Audio thread: forget the values set by the timeline (the device's own values apply). */
    void clearAutomation();
    /** Audio thread, when the transport stops: back to the device's own values, and the
        channel volume back to the MIDI default (100) if the timeline changed it. */
    void resetTimeline (juce::MidiBuffer&);

    /** A parameter value: the one from the playing clip if it sets one, otherwise `own`. */
    float automated (int param, float own) const
    {
        const float v = automation[(size_t) param].load();
        return timeline::isSet (v) ? v : own;
    }

    // ---- remote control (AI / scripts; message thread only) --------------------
    // Everything the panel can change is also reachable as JSON. A device lists its settings
    // once (settingsFields), its patterns as JSON, and the things it can do to a pattern.
    // See Control/Remote.h and docs/AI_CONTROL.md.

    /** Shared settings (name, channel ...). Subclasses call the base first, then add their own. */
    virtual control::FieldList settingsFields();
    juce::var getSettings()                      { return settingsFields().toVar(); }
    void setSettings (const juce::var& patch)    { settingsFields().apply (patch); }
    /** One pattern as JSON; setPattern merges a (partial) JSON pattern into it. Both throw control::ApiError. */
    virtual juce::var getPattern (int /*p*/)     { return {}; }
    virtual void setPattern (int /*p*/, const juce::var&) { control::fail ("This device has no patterns"); }
    virtual juce::var describePattern()          { return {}; }       // JSON schema "properties" of a pattern
    virtual juce::var describeExtra()            { return {}; }       // more reference for the AI (e.g. ready-made styles)
    virtual bool isPatternUsed (int /*p*/) const { return false; }    // has anything in it
    virtual std::vector<control::Action> actions() { return {}; }     // clear, shift, randomize ...
    /** Show / play pattern p (queued to the next bar while playing). */
    virtual void requestPattern (int /*p*/) {}
    /** Writes pattern p as a MIDI file. */
    virtual juce::File writeMidiFile (int /*p*/, double /*bpm*/, const juce::File&) const { return {}; }

    // ---- state ---------------------------------------------------------------
    virtual void saveState (juce::XmlElement& e) const
    {
        e.setAttribute ("type", typeId);
        e.setAttribute ("name", name);
        e.setAttribute ("channel", channel.load());
        e.setAttribute ("bypass", bypass.load());
        e.setAttribute ("collapsed", collapsed);
        saveTrack (e);
    }

    virtual void loadState (const juce::XmlElement& e)
    {
        name      = e.getStringAttribute ("name", name);
        channel   = juce::jlimit (1, 16, e.getIntAttribute ("channel", channel.load()));
        bypass    = e.getBoolAttribute ("bypass", false);
        collapsed = e.getBoolAttribute ("collapsed", false);
        loadTrack (e);
    }

protected:
    void schedule (juce::int64 at, const juce::MidiMessage& m) { pending.push_back ({ at, m }); }

    void flushNoteOffs (juce::MidiBuffer& out)
    {
        for (auto& e : pending)
            if (e.msg.isNoteOff())
                out.addEvent (e.msg, 0);
        pending.clear();
    }

    double sampleRate = 44100.0;

private:
    void saveTrack (juce::XmlElement&) const;
    void loadTrack (const juce::XmlElement&);

    std::array<std::atomic<float>, timeline::kMaxParams> automation {};
    int sentVolume = -1;   // audio thread: last CC 7 value sent by the timeline

    struct Scheduled { juce::int64 at; juce::MidiMessage msg; };
    std::vector<Scheduled> pending;
};

//==============================================================================
/** All device types the rack can create. */
struct DeviceType
{
    juce::String id;           // stored in the project, never change it
    juce::String displayName;  // shown in the Add menu
    juce::String defaultName;  // new devices are called "<defaultName> N"
    std::function<std::unique_ptr<Device>()> create;
};

const std::vector<DeviceType>& getDeviceTypes();
const DeviceType* findDeviceType (const juce::String& id);
} // namespace sp
