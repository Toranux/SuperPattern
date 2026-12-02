#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "UI/Theme.h"
#include "UI/DeviceComponent.h"
#include "UI/TimelinePanel.h"

class SuperPatternEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SuperPatternEditor (SuperPatternProcessor&);
    ~SuperPatternEditor() override;

    /** Refresh everything now (normally done by the 30 Hz timer). */
    void refreshNow() { timerCallback(); }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class RackContent : public juce::Component
    {
    public:
        void paint (juce::Graphics&) override;
        bool empty = true;
    };

    void timerCallback() override;
    void syncRack();          // create / remove / reorder device components
    void layoutRack();
    void showAddMenu();
    void addDevice (const juce::String& typeId);
    void populateOutBox();
    void populateSyncBox();
    void refreshToolbar();

    SuperPatternProcessor& proc;
    sp::ui::LookAndFeel lnf;

    // Toolbar
    juce::TextButton addBtn, playBtn, stopBtn, syncBtn { "SYNC" };
    juce::TextButton collapseAllBtn { "Collapse all" }, expandAllBtn { "Expand all" };
    juce::TextButton settingsBtn;
    void showSettingsMenu();

    // Project
    juce::TextButton projectBtn;
    juce::Label projectLbl;
    std::unique_ptr<juce::FileChooser> projectChooser;
    void showProjectMenu();
    void openProject (const juce::File&);
    void saveProjectAs();
    void saveProject();
    juce::Slider bpmSlider;
    juce::ComboBox outBox, syncBox;
    juce::TextButton refreshBtn;
    juce::ToggleButton hostBtn { "To host" };
    juce::ToggleButton timelineBtn { "Timeline" };
    juce::Label outLbl, syncLbl, bpmLbl, statusLbl;
    juce::StringArray outNames, syncNames;

    // Rack
    juce::Viewport viewport;
    RackContent content;
    std::vector<std::unique_ptr<sp::ui::DeviceComponent>> deviceComps;
    int seenRackVersion = -1;

    // Timeline (bottom, resizable)
    sp::ui::TimelinePanel timelinePanel;
    bool timelineShown = false;
    bool rememberSize = false;   // set once the editor has its restored size
    void setTimelineShown (bool);
    int timelineHeightFor (int wanted) const;

    juce::TooltipWindow tooltipWindow { this, 700 };

    int blink = 0;
    std::vector<sp::ui::group::Box> groups;   // toolbar boxes
    static constexpr int toolbarHeight = 112;
    static constexpr int minWidth = 1240, minHeight = 420;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SuperPatternEditor)
};
