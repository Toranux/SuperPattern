#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include "Device.h"
#include "SongExport.h"
#include "UndoHistory.h"

class SuperPatternProcessor : public juce::AudioProcessor,
                              public juce::MidiInputCallback,
                              private juce::Timer
{
public:
    static constexpr int kMaxDevices = 32;

    SuperPatternProcessor();
    ~SuperPatternProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override { return true; }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SuperPattern"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==========================================================================
    // Project files (*.superpattern). The host also stores everything with its own project.
    static constexpr const char* projectExtension = ".superpattern";
    bool saveProject (const juce::File&);
    bool loadProject (const juce::File&);
    void newProject();
    /** The project as XML text (like a project file: no routing) and back. Used by the control API. */
    juce::String exportProjectText() const;
    bool importProjectText (const juce::String&);
    /** App-wide on/off settings (shared by every instance, kept next to the recent projects). */
    static bool getAppFlag (const juce::String& key, bool fallback);
    static void setAppFlag (const juce::String& key, bool value);
    static juce::String getAppText (const juce::String& key);
    static void setAppText (const juce::String& key, const juce::String& value);
    juce::File getProjectFile() const;
    juce::StringArray getRecentProjects() const;          // newest first, max 20

    //==========================================================================
    // Undo / redo of the project and its unsaved changes (message thread). The window records
    // after each click or key, the control API after each tool that changes something.
    /** Records the project now; returns true when it changed (a new undo step). */
    bool checkpoint();
    bool undo();                                          // false: nothing to undo
    bool redo();
    bool canUndo() const { return history.canUndo(); }
    bool canRedo() const { return history.canRedo(); }
    /** Changed since it was last opened, saved or started new. */
    bool hasUnsavedChanges();
    /** The same, as of the last checkpoint (cheap, for the window's title). */
    bool isModified() const { return history.isModified(); }
    void forgetRecentProject (const juce::File&);
    // Mac App Store sandbox: re-opens access to the recent projects from their saved bookmarks.
    // Call before listing or opening them. Does nothing outside the sandbox.
    void restoreRecentProjectAccess();

    //==========================================================================
    // Rack (message thread)
    sp::Device* addDevice (const juce::String& typeId);   // nullptr when the rack is full
    void removeDevice (sp::Device*);
    void moveDevice (sp::Device*, int direction);         // -1 up, +1 down
    std::vector<sp::Device*> getDevices() const;          // top -> bottom
    juce::String nextDefaultName (const sp::DeviceType&) const;
    std::atomic<int> rackVersion { 0 };                   // bumps when devices are added/removed/moved

    // Global transport
    std::atomic<bool>   playAll     { false };   // Play all / Stop all (internal transport)
    std::atomic<bool>   syncEnabled { true };    // follow MIDI clock / host
    std::atomic<float>  internalBpm { 120.0f };
    std::atomic<double> currentBpm  { 120.0 };
    std::atomic<bool>   transportPlaying { false };
    std::atomic<bool>   clockDriven { false };
    std::atomic<bool>   hostDriven  { false };
    void stopAll();

    // Timeline (arrangement): each device's track picks its pattern from the song position.
    std::atomic<bool>   timelineEnabled { false };
    std::atomic<bool>   timelineLoop    { true };    // jump from the loop end back to the loop start
    std::atomic<double> loopStart       { 0.0 };     // beats
    std::atomic<double> loopEnd         { -1.0 };    // beats, < 0: the end of the song
    std::atomic<int>    loopCount       { 0 };       // passes of the loop section, 0 = forever
    std::atomic<bool>   endEnabled      { false };   // silent from the end marker on
    std::atomic<double> endPosition     { -1.0 };    // beats, < 0: the end of the song
    std::atomic<double> songPosition    { -1.0 };    // beats, -1 while stopped (for the UI)
    std::atomic<int>    loopPass        { 0 };       // 1, 2, ... while in the loop section (for the UI)
    std::atomic<bool>   songEnded       { false };   // past the end marker (for the UI)
    // The host's loop (cycle) range: hosts don't report the length of the song, only this.
    std::atomic<bool>   fitToHost       { true };    // fit the loop passes into the host's loop range
    std::atomic<double> hostLoopEnd     { -1.0 };    // beats, -1: the host reports no loop range
    // Moving the playhead (message thread -> audio thread)
    std::atomic<double> cuePosition     { 0.0 };     // song beats: play starts here
    std::atomic<double> seekRequest     { -1.0 };    // song beats: jump here while playing
    /** The song settings as the audio thread uses them. */
    sp::timeline::Song currentSong() const;
    std::atomic<int>    timeSigNum { 4 }, timeSigDen { 4 };
    double barBeats() const { return timeSigNum.load() * 4.0 / juce::jmax (1, timeSigDen.load()); }
    double songLength() const;                       // the longest track, in beats
    /** What a MIDI export of the timeline plays: the song from bar 1 to its end, at the
        current tempo (a loop that plays forever is exported once). */
    sp::songexport::Settings songExportSettings() const;
    /** Tracks without clips get one clip of the device's current pattern. */
    void seedEmptyTracks();

    // Editor layout (message thread; stored with the host session and in project files)
    int   timelineHeight = 240;
    float timelineZoom   = 14.0f;                    // pixels per beat
    int   editorWidth = 1240, editorHeight = 820;   // host session only

    /** Standalone app only: opens the audio / MIDI device settings (set by the app). */
    static std::function<void()> showAudioSettings;

    // Note preview (audition a note right away, also while stopped)
    std::atomic<bool> previewOnSelect     { true };
    std::atomic<bool> previewOnNoteChange { true };
    void previewNote (int channel, int note, int velocity = 100);

    // Outputs / clock
    std::atomic<bool> virtualOutEnabled { false };
    std::atomic<bool> hostOutEnabled    { false };
    juce::String getVirtualPortName() const { return virtualPortName; }
    bool hasVirtualPort() const { return virtualOut != nullptr; }
    void setOutputDevice (const juce::String& name);     // "" = none
    juce::String getOutputDeviceName() const;
    void setClockInput (const juce::String& name);       // "" = none
    juce::String getClockInputName() const;

    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;

private:
    std::unique_ptr<juce::XmlElement> createStateXml (bool forProjectFile) const;
    void loadStateXml (const juce::XmlElement&, bool fromProjectFile);
    void addRecentProject (const juce::File&);
    void resetHistory();
    /** The project's content without view state: what an undo step and unsaved changes compare. */
    static juce::int64 contentKey (const juce::XmlElement& projectXml);
    sp::UndoHistory history;

    mutable juce::CriticalSection projectLock;
    juce::File projectFile;

    void timerCallback() override;   // frees removed devices
    void renderDevice (sp::Device&, const sp::Block&, bool timeline, const sp::timeline::Song&);
    bool wasTimeline = false;
    double songOffset = 0.0;       // song time = transport time + songOffset (play from / jumps)
    void sendNowToOutputs (const juce::MidiMessage&);

    // Preview notes for the host's MIDI out (filled on the message thread, read in processBlock)
    std::shared_ptr<int> aliveToken = std::make_shared<int> (0);   // guards delayed note-offs
    juce::AbstractFifo previewFifo { 64 };
    std::array<juce::MidiMessage, 64> previewBuffer;

    // Devices: the audio thread only reads `slots`.
    std::array<std::atomic<sp::Device*>, kMaxDevices> slots {};
    mutable juce::CriticalSection rackLock;
    std::vector<std::unique_ptr<sp::Device>> owned;
    std::vector<sp::Device*> order;
    struct Dead { std::unique_ptr<sp::Device> device; juce::uint64 block; double timeMs; };
    std::vector<Dead> graveyard;
    std::atomic<juce::uint64> blockCounter { 0 };

    double sampleRate = 44100.0;
    juce::int64 sampleCounter = 0;
    double transportPpq = 0.0;     // internal transport position
    double freeRunPpq = 0.0;       // always running, for devices started on their own
    bool wasTransportPlaying = false, wasPlayAll = false, wasHostPlaying = false, wasClockRunning = false;
    double lastHostPpq = 0.0, moveStartPpq = 0.0;
    bool lastHostPpqValid = false;
    int movingBlocks = 0;

    std::unique_ptr<juce::MidiOutput> virtualOut;
    juce::String virtualPortName;
    std::unique_ptr<juce::MidiOutput> deviceOut;
    juce::String deviceOutName;
    juce::SpinLock outLock;
    juce::MidiBuffer seqOut;

    std::unique_ptr<juce::MidiInput> clockIn;
    juce::String clockInName;
    mutable juce::CriticalSection clockLock;
    std::atomic<bool>   clkRunning { false };
    std::atomic<bool>   clkStarted { false };
    std::atomic<double> clkPpq { 0.0 };
    std::atomic<double> clkBpm { 120.0 };
    std::atomic<double> clkLastTickMs { 0.0 };
    double clkTickAvgMs = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SuperPatternProcessor)
};
