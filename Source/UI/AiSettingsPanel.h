#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace sp::ui
{
/**
    Settings > AI assistants: switches the control server on and off, and shows what to paste
    into an AI app (the --mcp command, the local URL), each with a copy button. Shown in a
    call-out from the Settings button.
*/
class AiSettingsPanel : public juce::Component
{
public:
    /** `bridge`: the program to show in the --mcp command (default: the installed one). */
    explicit AiSettingsPanel (juce::File bridge = {});

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int panelWidth = 620;

private:
    /** A value to copy: its title, the text (read only) and a Copy button. */
    struct CopyRow
    {
        juce::Label title;
        juce::TextEditor value;
        juce::TextButton copy { "Copy" };
    };

    void refresh();
    void setUpRow (CopyRow&, const juce::String& title);
    void layoutRow (CopyRow&, juce::Rectangle<int>& area);
    static void show (CopyRow&, const juce::String& text, bool visible);

    juce::ToggleButton enabledBtn { "Let AI assistants play and edit this" };
    juce::Label statusLbl;
    CopyRow command, url;

    juce::File bridge;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AiSettingsPanel)
};
} // namespace sp::ui
