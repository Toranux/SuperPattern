// The Standalone app. JUCE's default one draws its own title bar with only minimise and close
// buttons and thin resize edges. This one uses the operating system's window instead: native
// title bar, maximise / zoom (and full screen on macOS), and resizing from any edge.
//
// Enabled by JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1 (CMakeLists.txt).

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_devices/juce_audio_devices.h>

#if JucePlugin_Build_Standalone && JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP

#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#include "PluginProcessor.h"

namespace
{
class MainWindow : public juce::StandaloneFilterWindow
{
public:
    MainWindow (const juce::String& title, juce::Colour background, std::unique_ptr<juce::StandalonePluginHolder> holder)
        : StandaloneFilterWindow (title, background, std::move (holder))
    {
        // JUCE's "Options" button lives in its own title bar. With the native title bar it would
        // sit on top of the editor, so it is hidden; the audio settings are in the editor's
        // Settings menu instead.
        for (auto* child : getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*> (child))
                b->setVisible (false);

        const auto content = getContentComponent() != nullptr ? getContentComponent()->getBounds() : juce::Rectangle<int>();
        setUsingNativeTitleBar (true);
        setTitleBarButtonsRequired (juce::DocumentWindow::allButtons, false);
        setResizable (true, false);
        if (! content.isEmpty())
            setContentComponentSize (content.getWidth(), content.getHeight());

        SuperPatternProcessor::showAudioSettings = [this]
        {
            if (auto* h = getPluginHolder())
                h->showAudioSettingsDialog();
        };
    }

    ~MainWindow() override
    {
        SuperPatternProcessor::showAudioSettings = nullptr;
    }
};

class SuperPatternApp : public juce::JUCEApplication
{
public:
    SuperPatternApp()
    {
        juce::PropertiesFile::Options options;
        options.applicationName     = juce::CharPointer_UTF8 (JucePlugin_Name);
        options.filenameSuffix      = ".settings";
        options.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX || JUCE_BSD
        options.folderName          = "~/.config";
       #else
        options.folderName          = "";
       #endif
        appProperties.setStorageParameters (options);
    }

    const juce::String getApplicationName() override       { return juce::CharPointer_UTF8 (JucePlugin_Name); }
    const juce::String getApplicationVersion() override    { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override             { return true; }
    void anotherInstanceStarted (const juce::String&) override {}

    void initialise (const juce::String&) override
    {
        if (juce::Desktop::getInstance().getDisplays().displays.isEmpty())
            return;

        auto holder = std::make_unique<juce::StandalonePluginHolder> (appProperties.getUserSettings(), false,
                                                                      juce::String(), nullptr,
                                                                      juce::Array<juce::StandalonePluginHolder::PluginInOuts>(),
                                                                      false);
        mainWindow = std::make_unique<MainWindow> (getApplicationName(),
                                                   juce::LookAndFeel::getDefaultLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId),
                                                   std::move (holder));
        mainWindow->setVisible (true);
    }

    void shutdown() override
    {
        mainWindow = nullptr;
        appProperties.saveIfNeeded();
    }

    void systemRequestedQuit() override
    {
        if (mainWindow != nullptr)
            mainWindow->pluginHolder->savePluginState();

        if (juce::ModalComponentManager::getInstance()->cancelAllModalComponents())
        {
            juce::Timer::callAfterDelay (100, []
            {
                if (auto* app = juce::JUCEApplicationBase::getInstance())
                    app->systemRequestedQuit();
            });
        }
        else
        {
            quit();
        }
    }

private:
    juce::ApplicationProperties appProperties;
    std::unique_ptr<MainWindow> mainWindow;
};
} // namespace

juce::JUCEApplicationBase* juce_CreateApplication();
juce::JUCEApplicationBase* juce_CreateApplication() { return new SuperPatternApp(); }

#endif
