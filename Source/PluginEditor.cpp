#include "PluginEditor.h"
#include "Control/ControlServer.h"
#include "UI/AiSettingsPanel.h"
#include "KarvanPhrases.h"

using namespace sp::ui;

//==============================================================================
void SuperPatternEditor::RackContent::paint (juce::Graphics& g)
{
    if (! empty)
        return;

    auto r = getLocalBounds().reduced (40).toFloat();
    g.setColour (col::panelHi);
    const float dash[] = { 8.0f, 6.0f };
    juce::Path p;
    p.addRoundedRectangle (r, 12.0f);
    juce::Path dashed;
    juce::PathStrokeType (2.0f).createDashedStroke (dashed, p, dash, 2);
    g.fillPath (dashed);

    g.setColour (col::text);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("The rack is empty", r.withTrimmedBottom (r.getHeight() * 0.5f - 6), juce::Justification::centredBottom);
    g.setColour (col::dim);
    g.setFont (juce::FontOptions (14.0f));
    g.drawText (utf8 ("Click \xe2\x80\x9c+ ADD DEVICE\xe2\x80\x9d to add a pattern"), r.withTrimmedTop (r.getHeight() * 0.5f + 6),
                juce::Justification::centredTop);
}

//==============================================================================
SuperPatternEditor::SuperPatternEditor (SuperPatternProcessor& p)
    : AudioProcessorEditor (&p), proc (p), timelinePanel (p)
{
    setLookAndFeel (&lnf);

    // ---- Project --------------------------------------------------------------------
    projectBtn.setButtonText (utf8 ("PROJECT  \xe2\x96\xbe"));
    projectBtn.setTooltip ("New, open, save, recent projects");
    projectBtn.onClick = [this] { showProjectMenu(); };
    addAndMakeVisible (projectBtn);
    projectLbl.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    projectLbl.setColour (juce::Label::textColourId, col::text);
    projectLbl.setMinimumHorizontalScale (0.7f);
    addAndMakeVisible (projectLbl);

    undoBtn.setButtonText (utf8 ("\xe2\x86\xb6  Undo"));
    undoBtn.setTooltip ("Undo the last change (Cmd/Ctrl+Z)");
    undoBtn.onClick = [this] { undo(); };
    addAndMakeVisible (undoBtn);
    redoBtn.setButtonText (utf8 ("Redo  \xe2\x86\xb7"));
    redoBtn.setTooltip ("Redo (Cmd/Ctrl+Shift+Z)");
    redoBtn.onClick = [this] { redo(); };
    addAndMakeVisible (redoBtn);

    // ---- Toolbar row 1 -----------------------------------------------------------
    addBtn.setButtonText (utf8 ("+  ADD DEVICE  \xe2\x96\xbe"));
    addBtn.setColour (juce::TextButton::buttonColourId, col::accent);
    addBtn.setColour (juce::TextButton::textColourOffId, col::bg);
    addBtn.onClick = [this] { showAddMenu(); };
    addAndMakeVisible (addBtn);

    playBtn.setButtonText (utf8 ("\xe2\x96\xb6  PLAY ALL"));
    playBtn.setColour (juce::TextButton::buttonOnColourId, col::play);
    playBtn.setTooltip ("Start every device together (internal transport)");
    playBtn.onClick = [this] { proc.playAll = true; };
    addAndMakeVisible (playBtn);

    stopBtn.setButtonText (utf8 ("\xe2\x96\xa0  STOP ALL"));
    stopBtn.setTooltip ("Stop every device, including ones running on their own");
    stopBtn.onClick = [this] { proc.stopAll(); };
    addAndMakeVisible (stopBtn);

    syncBtn.setClickingTogglesState (true);
    syncBtn.setColour (juce::TextButton::buttonOnColourId, col::warm);
    syncBtn.setTooltip ("On: follow MIDI clock / host. Off: use the BPM here and the PLAY / STOP buttons.");
    syncBtn.onClick = [this] { proc.syncEnabled = syncBtn.getToggleState(); };
    addAndMakeVisible (syncBtn);

    bpmSlider.setSliderStyle (juce::Slider::LinearBar);
    bpmSlider.setRange (40.0, 300.0, 0.1);
    bpmSlider.setTextValueSuffix (" BPM");
    bpmSlider.setColour (juce::Slider::trackColourId, col::accent.withAlpha (0.35f));
    bpmSlider.setTooltip ("Internal tempo (used when SYNC is off or nothing is sending clock)");
    bpmSlider.onValueChange = [this] { proc.internalBpm = (float) bpmSlider.getValue(); };
    addAndMakeVisible (bpmSlider);

    statusLbl.setJustificationType (juce::Justification::centredLeft);
    statusLbl.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    statusLbl.setColour (juce::Label::textColourId, col::text);
    addAndMakeVisible (statusLbl);

    // ---- Toolbar row 2 -----------------------------------------------------------
    styleLabel (outLbl, "MIDI OUT");   // the toolbar box shows the title
    outBox.setTooltip ("Where notes are sent. For MPC Beats use the IAC Driver bus.");
    outBox.onChange = [this]
    {
        const int id = outBox.getSelectedId();
        if (id == 1)      { proc.virtualOutEnabled = false; proc.setOutputDevice ({}); }
        else if (id == 2) { proc.virtualOutEnabled = true;  proc.setOutputDevice ({}); }
        else if (id >= 10 && id - 10 < outNames.size()) { proc.virtualOutEnabled = false; proc.setOutputDevice (outNames[id - 10]); }
    };
    addAndMakeVisible (outBox);

    styleLabel (syncLbl, "SYNC IN");
    syncBox.setTooltip ("Follow MIDI clock (Start / Stop) from this port. In MPC: Sync Output = MIDI Clock.");
    syncBox.onChange = [this]
    {
        const int id = syncBox.getSelectedId();
        proc.setClockInput (id >= 10 && id - 10 < syncNames.size() ? syncNames[id - 10] : juce::String());
    };
    addAndMakeVisible (syncBox);

    refreshBtn.setButtonText (utf8 ("\xe2\x86\xbb"));
    refreshBtn.setTooltip ("Refresh MIDI port lists");
    refreshBtn.onClick = [this] { populateOutBox(); populateSyncBox(); };
    addAndMakeVisible (refreshBtn);

    hostBtn.setTooltip ("Also send notes to the host's plugin MIDI out. In MPC this goes to the selected track - keep it off.");
    hostBtn.onClick = [this] { proc.hostOutEnabled = hostBtn.getToggleState(); };
    addAndMakeVisible (hostBtn);

    timelineBtn.setTooltip ("Arrange the song: a track per device at the bottom chooses which pattern plays when");
    timelineBtn.onClick = [this]
    {
        const bool on = timelineBtn.getToggleState();
        if (on)
            proc.seedEmptyTracks();
        proc.timelineEnabled = on;
        setTimelineShown (on);
    };
    addAndMakeVisible (timelineBtn);

    collapseAllBtn.onClick = [this] { for (auto& c : deviceComps) c->setCollapsed (true); };
    expandAllBtn.onClick   = [this] { for (auto& c : deviceComps) c->setCollapsed (false); };
    settingsBtn.setButtonText (utf8 ("\xe2\x9a\x99  Settings"));
    settingsBtn.onClick = [this] { showSettingsMenu(); };
    addAndMakeVisible (settingsBtn);
    addAndMakeVisible (collapseAllBtn);
    addAndMakeVisible (expandAllBtn);

    // ---- Rack ---------------------------------------------------------------------
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (viewport);

    bpmSlider.setValue (proc.internalBpm.load(), juce::dontSendNotification);
    syncBtn.setToggleState (proc.syncEnabled.load(), juce::dontSendNotification);
    hostBtn.setToggleState (proc.hostOutEnabled.load(), juce::dontSendNotification);
    populateOutBox();
    populateSyncBox();

    // ---- Timeline -----------------------------------------------------------------
    timelinePanel.onHeightDragged = [this] (int h)
    {
        proc.timelineHeight = timelineHeightFor (h);
        resized();
    };
    addChildComponent (timelinePanel);

    // The standalone window is a native OS window (resized from its edges, with maximise),
    // see StandaloneApp.cpp. Plugin hosts get the corner grip as well.
    timelineShown = proc.timelineEnabled.load();
    timelineBtn.setToggleState (timelineShown, juce::dontSendNotification);
    timelinePanel.setVisible (timelineShown);

    // The last size is restored. Read it first: setResizeLimits() already resizes the editor.
    const int wantedWidth = juce::jmax (minWidth, proc.editorWidth);
    const int wantedHeight = juce::jmax (minHeight, proc.editorHeight);
    setResizable (true, proc.wrapperType != juce::AudioProcessor::wrapperType_Standalone);
    setResizeLimits (minWidth, minHeight, 16384, 16384);
    setSize (wantedWidth, wantedHeight);
    rememberSize = true;

    // Cmd/Ctrl+Z in the standalone window (a plugin leaves the keys to its host).
    setWantsKeyboardFocus (proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone);
    juce::Desktop::getInstance().addGlobalMouseListener (&editWatcher);

    syncRack();
    refreshToolbar();
    startTimerHz (30);
}

SuperPatternEditor::~SuperPatternEditor()
{
    juce::Desktop::getInstance().removeGlobalMouseListener (&editWatcher);
    deviceComps.clear();
    setLookAndFeel (nullptr);
}

//==============================================================================
void SuperPatternEditor::showAddMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Add device");
    for (auto& t : sp::getDeviceTypes())
    {
        const auto id = t.id;
        m.addItem (t.displayName, [this, id] { addDevice (id); });
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (addBtn));
}

void SuperPatternEditor::showProjectMenu()
{
    juce::PopupMenu m;
    m.addItem ("New project", [this]
    {
        const bool unsaved = proc.hasUnsavedChanges();
        juce::AlertWindow::showOkCancelBox (unsaved ? juce::MessageBoxIconType::WarningIcon : juce::MessageBoxIconType::QuestionIcon,
            "New project",
            unsaved ? "This project has changes that are not saved. Remove all devices and start an empty project? The changes will be lost."
                    : "Remove all devices and start an empty project?",
            "New", "Cancel", this,
            juce::ModalCallbackFunction::create ([this] (int r) { if (r == 1) { proc.newProject(); syncRack(); } }));
    });
    m.addItem (utf8 ("Open\xe2\x80\xa6"), [this] { confirmDiscard ("Open another project", [this]
    {
        projectChooser = std::make_unique<juce::FileChooser> ("Open SuperPattern project",
            proc.getProjectFile().existsAsFile() ? proc.getProjectFile().getParentDirectory()
                                                 : juce::File::getSpecialLocation (juce::File::userMusicDirectory),
            juce::String ("*") + SuperPatternProcessor::projectExtension);
        projectChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                     [this] (const juce::FileChooser& fc)
                                     {
                                         if (fc.getResult() != juce::File())
                                             openProject (fc.getResult());
                                     });
    }); });
    m.addItem ("Save", [this] { saveProject(); });
    m.addItem (utf8 ("Save as\xe2\x80\xa6"), [this] { saveProjectAs(); });

    proc.restoreRecentProjectAccess();
    const auto recent = proc.getRecentProjects();
    m.addSectionHeader ("Recent projects");
    if (recent.isEmpty())
        m.addItem ("(none yet)", false, false, [] {});
    for (int i = 0; i < recent.size(); ++i)
    {
        const juce::File f (recent[i]);
        const bool exists = f.existsAsFile();
        m.addItem (juce::String (i + 1) + ".  " + f.getFileNameWithoutExtension()
                     + utf8 ("   \xe2\x80\x94  ") + f.getParentDirectory().getFileName() + (exists ? "" : "  (missing)"),
                   true, f == proc.getProjectFile(), [this, f] { confirmDiscard ("Open another project", [this, f] { openProject (f); }); });
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (projectBtn));
}

void SuperPatternEditor::openProject (const juce::File& f)
{
    if (! f.existsAsFile())
    {
        proc.forgetRecentProject (f);
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Project not found",
                                                f.getFullPathName() + "\n\nIt was removed from the recent list.");
        return;
    }
    if (! proc.loadProject (f))
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Could not open project",
                                                f.getFullPathName() + "\n\nThis is not a SuperPattern project.");
    syncRack();
}

void SuperPatternEditor::saveProject()
{
    const auto f = proc.getProjectFile();
    if (f == juce::File())
    {
        saveProjectAs();
        return;
    }
    if (! proc.saveProject (f))
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Could not save", f.getFullPathName());
}

void SuperPatternEditor::saveProjectAs()
{
    auto start = proc.getProjectFile();
    if (start == juce::File())
        start = juce::File::getSpecialLocation (juce::File::userMusicDirectory)
                    .getChildFile (juce::String ("My Patterns") + SuperPatternProcessor::projectExtension);

    projectChooser = std::make_unique<juce::FileChooser> ("Save SuperPattern project", start,
                                                          juce::String ("*") + SuperPatternProcessor::projectExtension);
    projectChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                   | juce::FileBrowserComponent::warnAboutOverwriting,
                                 [this] (const juce::FileChooser& fc)
                                 {
                                     auto f = fc.getResult();
                                     if (f == juce::File()) return;
                                     f = f.withFileExtension (SuperPatternProcessor::projectExtension);
                                     if (! proc.saveProject (f))
                                         juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                                                 "Could not save", f.getFullPathName());
                                 });
}

void SuperPatternEditor::showSettingsMenu()
{
    juce::PopupMenu m;
    if (SuperPatternProcessor::showAudioSettings != nullptr)
    {
        m.addItem (utf8 ("Audio / MIDI device settings\xe2\x80\xa6"), [] { if (SuperPatternProcessor::showAudioSettings) SuperPatternProcessor::showAudioSettings(); });
        m.addSeparator();
    }
    m.addSectionHeader ("Note preview");
    m.addItem ("Play note when a Select button is clicked", true, proc.previewOnSelect.load(),
               [this] { proc.previewOnSelect = ! proc.previewOnSelect.load(); });
    m.addItem ("Play note when the Note value changes", true, proc.previewOnNoteChange.load(),
               [this] { proc.previewOnNoteChange = ! proc.previewOnNoteChange.load(); });
   #if SP_CONTROL_SERVER
    m.addSeparator();
    m.addItem (utf8 ("AI assistants (MCP)\xe2\x80\xa6"), true, sp::control::Server::isEnabled(), [this] { showAiSettings(); });
   #endif
    m.addSeparator();
    m.addItem (utf8 ("About and credits\xe2\x80\xa6"), []
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon,
                                                "SuperPattern " + juce::String (JucePlugin_VersionString),
                                                "By Toranux. Open source (GNU AGPL v3).\n\n" + juce::String (sp::karvan::mel::kLearnedFrom));
    });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (settingsBtn));
}

void SuperPatternEditor::showAiSettings()
{
    auto panel = std::make_unique<AiSettingsPanel>();
    panel->setLookAndFeel (&lnf);
    juce::CallOutBox::launchAsynchronously (std::move (panel), settingsBtn.getScreenBounds(), nullptr);
}

//==============================================================================
void SuperPatternEditor::recordSoon (int delayMs)
{
    recordAt = juce::Time::getMillisecondCounter() + (juce::uint32) delayMs;
}

void SuperPatternEditor::undo()
{
    if (proc.undo())
        syncRack();
}

void SuperPatternEditor::redo()
{
    if (proc.redo())
        syncRack();
}

bool SuperPatternEditor::keyPressed (const juce::KeyPress& key)
{
    const auto cmd = juce::ModifierKeys::commandModifier;
    if (key == juce::KeyPress ('z', cmd, 0))                                                        { undo(); return true; }
    if (key == juce::KeyPress ('z', cmd | juce::ModifierKeys::shiftModifier, 0) || key == juce::KeyPress ('y', cmd, 0)) { redo(); return true; }
    return false;
}

void SuperPatternEditor::confirmDiscard (const juce::String& action, std::function<void()> then)
{
    if (! proc.hasUnsavedChanges())
    {
        then();
        return;
    }
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, "Unsaved changes",
        "This project has changes that are not saved. " + action + " anyway? The changes will be lost.",
        action, "Cancel", this,
        juce::ModalCallbackFunction::create ([next = std::move (then)] (int r) { if (r == 1) next(); }));
}

void SuperPatternEditor::addDevice (const juce::String& typeId)
{
    if (proc.addDevice (typeId) == nullptr)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Rack full",
            "The rack can hold " + juce::String (SuperPatternProcessor::kMaxDevices) + " devices.");
        return;
    }
    if (proc.timelineEnabled.load())
        proc.seedEmptyTracks();
    syncRack();
    // Scroll to the new device at the bottom.
    viewport.setViewPosition (0, juce::jmax (0, content.getHeight() - viewport.getHeight()));
}

void SuperPatternEditor::syncRack()
{
    seenRackVersion = proc.rackVersion.load();
    const auto devices = proc.getDevices();

    // Keep existing components (they hold UI state such as the selected lane).
    std::vector<std::unique_ptr<DeviceComponent>> next;
    for (auto* d : devices)
    {
        auto it = std::find_if (deviceComps.begin(), deviceComps.end(),
                                [d] (auto& c) { return c != nullptr && &c->getDevice() == d; });
        if (it != deviceComps.end())
        {
            next.push_back (std::move (*it));
            continue;
        }

        auto comp = std::make_unique<DeviceComponent> (proc, *d);
        comp->onLayoutChanged = [this] { layoutRack(); };
        comp->onMove = [this, d] (int dir) { proc.moveDevice (d, dir); syncRack(); };
        comp->onRemove = [this, d]
        {
            // Deferred: the component that asked is destroyed by syncRack().
            juce::Component::SafePointer<SuperPatternEditor> self (this);
            juce::MessageManager::callAsync ([self, d]
            {
                if (self != nullptr) { self->proc.removeDevice (d); self->syncRack(); }
            });
        };
        content.addAndMakeVisible (*comp);
        next.push_back (std::move (comp));
    }
    deviceComps = std::move (next);   // components of removed devices are destroyed here

    content.empty = deviceComps.empty();
    layoutRack();
}

void SuperPatternEditor::layoutRack()
{
    const int w = viewport.getWidth() - viewport.getScrollBarThickness() - 2;
    int y = 10;
    for (auto& c : deviceComps)
    {
        c->setBounds (10, y, w - 20, c->getDesiredHeight());
        y += c->getDesiredHeight() + 10;
    }
    content.setSize (w, juce::jmax (y, viewport.getHeight()));
    content.repaint();
}

//==============================================================================
void SuperPatternEditor::populateOutBox()
{
    outBox.clear (juce::dontSendNotification);
    outNames.clear();
    outBox.addItem ("None", 1);
    if (proc.hasVirtualPort())
        outBox.addItem (proc.getVirtualPortName() + " (virtual)", 2);
    for (auto& d : juce::MidiOutput::getAvailableDevices())
        if (! d.name.startsWith ("SuperPattern"))
            outNames.add (d.name);
    const auto current = proc.getOutputDeviceName();
    if (current.isNotEmpty() && ! outNames.contains (current))
        outNames.add (current);
    for (int i = 0; i < outNames.size(); ++i)
        outBox.addItem (outNames[i], 10 + i);

    int sel = 1;
    if (current.isNotEmpty())               sel = 10 + outNames.indexOf (current);
    else if (proc.virtualOutEnabled.load()) sel = 2;
    outBox.setSelectedId (sel, juce::dontSendNotification);
}

void SuperPatternEditor::populateSyncBox()
{
    syncBox.clear (juce::dontSendNotification);
    syncNames.clear();
    syncBox.addItem ("None", 1);
    for (auto& d : juce::MidiInput::getAvailableDevices())
        if (! d.name.startsWith ("SuperPattern"))
            syncNames.add (d.name);
    const auto current = proc.getClockInputName();
    if (current.isNotEmpty() && ! syncNames.contains (current))
        syncNames.add (current);
    for (int i = 0; i < syncNames.size(); ++i)
        syncBox.addItem (syncNames[i], 10 + i);
    syncBox.setSelectedId (current.isNotEmpty() ? 10 + syncNames.indexOf (current) : 1, juce::dontSendNotification);
}

void SuperPatternEditor::refreshToolbar()
{
    const bool playing = proc.transportPlaying.load();
    playBtn.setToggleState (playing, juce::dontSendNotification);
    syncBtn.setToggleState (proc.syncEnabled.load(), juce::dontSendNotification);

    const bool external = proc.clockDriven.load() || proc.hostDriven.load();
    if (! bpmSlider.isMouseButtonDown())
        bpmSlider.setValue (external ? proc.currentBpm.load() : (double) proc.internalBpm.load(), juce::dontSendNotification);
    bpmSlider.setEnabled (! external);

    int running = 0;
    for (auto* d : proc.getDevices())
        running += d->isPlaying.load() ? 1 : 0;

    juce::String s;
    if (proc.clockDriven.load())     s = utf8 ("\xe2\x96\xb6 MIDI clock");
    else if (proc.hostDriven.load()) s = utf8 ("\xe2\x96\xb6 host");
    else if (playing)                s = utf8 ("\xe2\x96\xb6 internal");
    else                             s = utf8 ("\xe2\x96\xa0 stopped");
    s << "   " << juce::String (proc.currentBpm.load(), 1) << " BPM   "
      << running << " / " << (int) deviceComps.size() << " playing";
    statusLbl.setText (s, juce::dontSendNotification);

    undoBtn.setEnabled (proc.canUndo());
    redoBtn.setEnabled (proc.canRedo());

    const auto f = proc.getProjectFile();
    projectLbl.setText ((f == juce::File() ? juce::String ("Untitled project") : f.getFileNameWithoutExtension())
                          + (proc.isModified() ? utf8 (" \xe2\x80\xa2") : juce::String()),
                        juce::dontSendNotification);
    projectLbl.setTooltip (f.getFullPathName());
}

void SuperPatternEditor::timerCallback()
{
    ++blink;
    // Record edits: soon after a click, and every 2 s for the rest (typing). Not while dragging.
    const auto now = juce::Time::getMillisecondCounter();
    if (! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()
        && ((recordAt != 0 && now >= recordAt) || now - lastRecord > 2000))
    {
        proc.checkpoint();
        recordAt = 0;
        lastRecord = now;
    }
    if (proc.rackVersion.load() != seenRackVersion)
        syncRack();
    refreshToolbar();
    if (proc.timelineEnabled.load() != timelineShown)   // e.g. a project was opened
    {
        timelineBtn.setToggleState (proc.timelineEnabled.load(), juce::dontSendNotification);
        setTimelineShown (proc.timelineEnabled.load());
    }
    if (timelineShown)
        timelinePanel.refresh();
    for (auto& c : deviceComps)
        c->refresh (blink);
}

//==============================================================================
void SuperPatternEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);
    g.setColour (col::toolbar);
    g.fillRect (getLocalBounds().removeFromTop (toolbarHeight));
    g.setColour (col::panelHi);
    g.fillRect (0, toolbarHeight - 1, getWidth(), 1);

    g.setColour (col::text);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("SUPERPATTERN", 16, 30, 160, 30, juce::Justification::centredLeft);
    g.setColour (col::accent);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (utf8 ("MIDI pattern rack"), 16, 56, 160, 14, juce::Justification::centredLeft);

    group::paint (g, groups);
}

void SuperPatternEditor::resized()
{
    // Two rows of boxes on one grid: the boxes of both rows have the same column widths, so
    // their edges line up. The logo spans both rows on the left.
    //   TRANSPORT | TEMPO    | MIDI IN | MIDI OUT
    //   PROJECT   | RACK     | OPTIONS | STATUS
    groups.clear();
    constexpr int boxH = 46, gap = 8, logoW = 168;
    constexpr int c1 = 236, c2 = 290, c3 = 192, portW = 160;
    const int used = 12 + logoW + c1 + c2 + c3 + 4 * 2 * group::pad + 3 * gap + 12;
    const int c4 = juce::jlimit (250, 400, getWidth() - used);   // the last column takes spare room

    auto row1 = juce::Rectangle<int> (12 + logoW, 6, getWidth() - 24 - logoW, boxH);
    auto row2 = row1.translated (0, boxH + 6);

    auto transport = group::take (row1, c1, "TRANSPORT", groups, false, gap);
    playBtn.setBounds (transport.removeFromLeft (116));
    transport.removeFromLeft (6);
    stopBtn.setBounds (transport);

    auto tempo = group::take (row1, c2, "TEMPO", groups, false, gap);
    syncBtn.setBounds (tempo.removeFromLeft (60));
    tempo.removeFromLeft (6);
    bpmSlider.setBounds (tempo);

    auto in = group::take (row1, c3, "MIDI IN (CLOCK)", groups, false, gap);
    syncBox.setBounds (in.removeFromLeft (portW));
    in.removeFromLeft (4);
    refreshBtn.setBounds (in);

    auto out = group::take (row1, c4, "MIDI OUT", groups, false, gap);
    outBox.setBounds (out.removeFromLeft (portW + (c4 - 250)));
    out.removeFromLeft (6);
    hostBtn.setBounds (out);

    auto project = group::take (row2, c1, "PROJECT", groups, false, gap);
    projectBtn.setBounds (project.removeFromLeft (110));
    project.removeFromLeft (6);
    projectLbl.setBounds (project);

    auto rack = group::take (row2, c2, "RACK", groups, false, gap);
    addBtn.setBounds (rack.removeFromLeft (124));
    rack.removeFromLeft (6);
    collapseAllBtn.setBounds (rack.removeFromLeft (82));
    rack.removeFromLeft (6);
    expandAllBtn.setBounds (rack);

    auto options = group::take (row2, c3, "OPTIONS", groups, false, gap);
    timelineBtn.setBounds (options.removeFromLeft (96));
    options.removeFromLeft (6);
    settingsBtn.setBounds (options);

    statusLbl.setBounds (group::take (row2, c4, "STATUS", groups, false, gap).withTrimmedLeft (2));

    undoBtn.setBounds (16, 78, 72, 24);
    redoBtn.setBounds (92, 78, 72, 24);

    auto rest = getLocalBounds().withTrimmedTop (toolbarHeight);
    if (timelineShown)
        timelinePanel.setBounds (rest.removeFromBottom (timelineHeightFor (proc.timelineHeight)));
    viewport.setBounds (rest);
    layoutRack();

    if (rememberSize)
    {
        proc.editorWidth = getWidth();
        proc.editorHeight = getHeight();
    }
}

int SuperPatternEditor::timelineHeightFor (int wanted) const
{
    // Leave the rack at least ~140 px.
    const int most = juce::jmax (120, getHeight() - toolbarHeight - 140);
    return juce::jlimit (120, most, wanted);
}

void SuperPatternEditor::setTimelineShown (bool shown)
{
    timelineShown = shown;
    timelinePanel.setVisible (shown);
    resized();
}
