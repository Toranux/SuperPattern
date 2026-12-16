#include "AiSettingsPanel.h"
#include "Theme.h"
#include "../Control/ControlServer.h"

namespace sp::ui
{
namespace
{
constexpr int pad = 16, rowH = 26, titleH = 18, gap = 8;
}

AiSettingsPanel::AiSettingsPanel (juce::File bridgeFile)
    : bridge (bridgeFile == juce::File() ? control::Server::bridgeFile() : bridgeFile)
{
    enabledBtn.onClick = [this]
    {
        control::Server::setEnabled (enabledBtn.getToggleState());
        refresh();
    };
    addAndMakeVisible (enabledBtn);

    statusLbl.setFont (juce::FontOptions (12.0f));
    statusLbl.setColour (juce::Label::textColourId, col::dim);
    addAndMakeVisible (statusLbl);

    setUpRow (command, "Apps that start a program (Claude Desktop, Claude Code, Codex / ChatGPT, Cursor): the command");
    setUpRow (url, "Apps that take a URL, on this computer");

    refresh();
}

void AiSettingsPanel::setUpRow (CopyRow& row, const juce::String& title)
{
    row.title.setText (title, juce::dontSendNotification);
    row.title.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    row.title.setColour (juce::Label::textColourId, col::dim);
    row.title.setMinimumHorizontalScale (0.8f);

    row.value.setReadOnly (true);
    row.value.setCaretVisible (false);
    row.value.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.5f, juce::Font::plain));
    row.value.setColour (juce::TextEditor::backgroundColourId, col::bg);
    row.value.setColour (juce::TextEditor::textColourId, col::text);
    row.value.setColour (juce::TextEditor::outlineColourId, col::panelHi);

    row.copy.setTooltip ("Copy to the clipboard");
    row.copy.onClick = [&row] { juce::SystemClipboard::copyTextToClipboard (row.value.getText()); };

    addAndMakeVisible (row.title);
    addAndMakeVisible (row.value);
    addAndMakeVisible (row.copy);
}

void AiSettingsPanel::show (CopyRow& row, const juce::String& text, bool visible)
{
    row.value.setText (text, false);
    row.value.moveCaretToTop (false);          // show the start of a long path
    for (auto* c : std::initializer_list<juce::Component*> { &row.title, &row.value, &row.copy })
        c->setVisible (visible);
}

void AiSettingsPanel::refresh()
{
    const bool on = control::Server::isEnabled();
    const int port = control::Server::getPort();
    enabledBtn.setToggleState (on, juce::dontSendNotification);
    statusLbl.setText (! on ? juce::String ("Off: AI apps cannot reach SuperPattern.")
                            : port > 0 ? "On, on this computer only (127.0.0.1, port " + juce::String (port) + ")."
                                       : juce::String ("On, but no free port was found (7437-7446)."),
                       juce::dontSendNotification);

    show (command, "\"" + bridge.getFullPathName() + "\" --mcp", on);
    show (url, "http://127.0.0.1:" + juce::String (port > 0 ? port : 7437) + "/mcp", on);
    resized();
}

void AiSettingsPanel::layoutRow (CopyRow& row, juce::Rectangle<int>& area)
{
    if (! row.value.isVisible())
        return;
    row.title.setBounds (area.removeFromTop (titleH));
    auto line = area.removeFromTop (rowH);
    row.copy.setBounds (line.removeFromRight (64));
    line.removeFromRight (6);
    row.value.setBounds (line);
    area.removeFromTop (gap);
}

void AiSettingsPanel::resized()
{
    auto area = juce::Rectangle<int> (0, 0, panelWidth, 2000).reduced (pad);
    area.removeFromTop (26);                                  // title, painted
    enabledBtn.setBounds (area.removeFromTop (rowH));
    statusLbl.setBounds (area.removeFromTop (20));
    area.removeFromTop (gap);
    layoutRow (command, area);
    layoutRow (url, area);

    const int height = area.getY() + pad - gap;
    if (getWidth() != panelWidth || getHeight() != height)
        setSize (panelWidth, height);
}

void AiSettingsPanel::paint (juce::Graphics& g)
{
    g.fillAll (col::panel);
    g.setColour (col::text);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText ("AI assistants (MCP)", pad, pad - 2, panelWidth - 2 * pad, 22, juce::Justification::centredLeft);
}
} // namespace sp::ui
