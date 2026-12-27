#include "MainComponent.h"

#include "PreferencesComponent.h"
#include "RecentProjectsView.h"

#include <AvailableMemory.h>

#include <juce_audio_utils/juce_audio_utils.h>

#include <algorithm>

namespace diffuscore
{
namespace
{
constexpr int bottomBarHeight = 28;
constexpr int transportButtonWidth = 64;
constexpr int elapsedTimeWidth = 120;
constexpr double zoomPerKeyPress = 2.0;
constexpr int emptyViewHeadlineHeight = 32;
constexpr int emptyViewButtonWidth = 140;
constexpr int emptyViewButtonHeight = 32;
constexpr int emptyViewLineHeight = 22;
constexpr int emptyViewGap = 16;
constexpr int emptyViewMargin = 20;
constexpr float emptyViewHeadlineFontSize = 24.0f;
constexpr float emptyViewHintFontSize = 15.0f;
constexpr float emptyViewFormatsFontSize = 13.0f;
constexpr float emptyViewHintAlpha = 0.7f;
constexpr float emptyViewFormatsAlpha = 0.45f; // faint: a detail, not part of the invitation
const juce::String recentProjectsKey = "recentProjects";

struct StartScreenLayout
{
    StartScreenLayout (juce::Rectangle<int> bounds, int count)
    {
        const auto width = std::min (540, bounds.getWidth() - 2 * emptyViewMargin);
        const auto fixedHeight = 32 + 18 + 38 + 22 + 22 + 18;
        const auto available = bounds.getHeight() - 60;
        const auto recentHeight = std::max (72, std::min (28 + count * 56, available - fixedHeight));
        const auto height = fixedHeight + recentHeight;
        auto column = juce::Rectangle<int> (width, height).withCentre (bounds.getCentre());
        column.setY (std::max (30, column.getY()));
        heading = column.removeFromTop (32);
        column.removeFromTop (18);
        auto buttons = column.removeFromTop (38).withSizeKeepingCentre (360, 38);
        newButton = buttons.removeFromLeft (170);
        openButton = buttons.removeFromRight (170);
        column.removeFromTop (22);
        recent = column.removeFromTop (recentHeight);
        column.removeFromTop (18);
        hint = column.removeFromTop (22);
    }

    juce::Rectangle<int> heading, newButton, openButton, recent, hint;
};

/** The empty Project invitation's parts, centred in the window. */
struct EmptyViewLayout
{
    explicit EmptyViewLayout (juce::Rectangle<int> area)
    {
        const auto totalHeight = emptyViewHeadlineHeight + emptyViewGap + emptyViewButtonHeight + emptyViewGap + 2 * emptyViewLineHeight;
        auto column = area.reduced (emptyViewMargin, 0).withSizeKeepingCentre (area.getWidth() - 2 * emptyViewMargin, totalHeight);

        headline = column.removeFromTop (emptyViewHeadlineHeight);
        column.removeFromTop (emptyViewGap);
        auto buttons = column.removeFromTop (emptyViewButtonHeight);
        button = buttons.withSizeKeepingCentre (emptyViewButtonWidth, emptyViewButtonHeight);
        column.removeFromTop (emptyViewGap);
        hint = column.removeFromTop (emptyViewLineHeight);
        formats = column.removeFromTop (emptyViewLineHeight);
    }

    juce::Rectangle<int> headline, button, hint, formats;
};

/** Whole seconds, truncated, so the elapsed time reaches the total exactly at the end. */
juce::String describeDuration (double seconds)
{
    const auto totalSeconds = (int) std::floor (std::max (0.0, seconds));
    const auto hours = totalSeconds / 3600;
    const auto minutes = (totalSeconds / 60) % 60;
    const auto secs = totalSeconds % 60;

    const auto mmss = juce::String (minutes).paddedLeft ('0', hours > 0 ? 2 : 1) + ":" + juce::String (secs).paddedLeft ('0', 2);
    return hours > 0 ? juce::String (hours) + ":" + mmss : mmss;
}

juce::String describeSampleRate (double sampleRate)
{
    // 48000 → "48 kHz", 44100 → "44.1 kHz", 22050 → "22.05 kHz"
    auto kHz = juce::String (sampleRate / 1000.0, 3);

    if (kHz.containsChar ('.'))
        kHz = kHz.trimCharactersAtEnd ("0").trimCharactersAtEnd (".");

    return kHz + " kHz";
}

juce::String describeChannels (int numChannels)
{
    return numChannels == 1 ? "Mono" : "Stereo";
}

bool isSameSampleRate (double a, double b)
{
    return juce::roundToInt (a) == juce::roundToInt (b);
}

juce::PropertiesFile::Options settingsFileOptions()
{
    juce::PropertiesFile::Options options;
    options.applicationName = "DiffuScore";
    options.filenameSuffix = ".settings";
    options.folderName = "DiffuScore";
    options.osxLibrarySubFolder = "Application Support";
    return options;
}

const juce::String audioDeviceStateKey = "audioDeviceState";

void logAudioDeviceError (const juce::String& error)
{
    if (error.isNotEmpty())
        DBG ("Audio device: " << error);
}
} // namespace

MainComponent::MainComponent (juce::ApplicationCommandManager& commandManager)
    : commands (commandManager)
{
    addAndMakeVisible (overview);
    addAndMakeVisible (timeRuler);
    addAndMakeVisible (lanesView);
    lanesView.onVisibleRangeChanged = [this]
    {
        timeRuler.setVisibleRange (lanesView.getVisibleRange());
        overview.setVisibleRange (lanesView.getVisibleRange());
    };
    lanesView.onSeek = [this] (double seconds) { seekToTime (seconds); };
    lanesView.onLayoutChanged = [this] (const Layout& layout, const std::vector<Sign>& signs) { setScoreContent (layout, signs); };
    lanesView.onSignsChanged = [this] (const std::vector<Sign>& signs)
    {
        if (const auto* score = getScore())
            setScoreContent (score->layout, signs);
    };
    lanesView.setLayoutEditable (isLayoutEditable());
    lanesView.onCanZoomChanged = [this] { commands.commandStatusChanged(); };
    lanesView.onFollowingChanged = [this] { commands.commandStatusChanged(); }; // updates the Follow button and menu tick
    analyses.addListener (*this);
    overview.onMoveVisibleRange = [this] (double startSeconds) { lanesView.moveVisibleRangeTo (startSeconds); };

    for (auto* button : { &playPauseButton, &stopButton, &followButton, &layoutEditingButton })
    {
        button->setWantsKeyboardFocus (false); // Space is the Play/Pause key, not a button click
        addAndMakeVisible (button);
    }

    for (auto [button, command] : { std::pair { &newProjectButton, newProject }, { &openProjectButton, openProject }, { &addSourceButton, addSource } })
    {
        button->setWantsKeyboardFocus (false);
        button->setCommandToTrigger (&commands, command, false);
        addChildComponent (button);
    }

    playPauseButton.setCommandToTrigger (&commands, playPause, true);
    stopButton.setCommandToTrigger (&commands, stopPlayback, true);
    followButton.setCommandToTrigger (&commands, toggleFollow, true);
    layoutEditingButton.setCommandToTrigger (&commands, toggleLayoutEditing, true);

    settings.setStorageParameters (settingsFileOptions());
    preferences = readPreferences (*settings.getUserSettings());
    recentProjects = RecentProjects::fromJson (settings.getUserSettings()->getValue (recentProjectsKey));
    recentProjectsView = std::make_unique<RecentProjectsView>();
    recentProjectsView->onOpen = [this] (const juce::File& folder)
    {
        askToSaveChanges ([this, folder] { openProjectAt (folder); });
    };
    recentProjectsView->onRemove = [this] (const juce::File& folder) { removeRecentProject (folder); };
    recentProjectsView->setProjects (recentProjects);
    addChildComponent (*recentProjectsView);
    savePreferences(); // at once, so the Layout of an earlier version becomes the default Layout for good
    applyPreferences();
    initialiseAudioDevice();
    updateEmptyView();

    setSize (1000, 600);
}

MainComponent::~MainComponent()
{
    delete preferencesWindow.getComponent(); // its content calls back into this component
    analyses.removeListener (*this);
    stopTimer();
    deviceManager.removeChangeListener (this);
    deviceManager.removeAudioCallback (this);
    deviceManager.closeAudioDevice();
}

void MainComponent::initialiseAudioDevice()
{
    const auto savedState = settings.getUserSettings()->getXmlValue (audioDeviceStateKey);
    logAudioDeviceError (deviceManager.initialise (0, 2, savedState.get(), true));

    deviceManager.addChangeListener (this);
    deviceManager.addAudioCallback (this);
}

void MainComponent::saveAudioDeviceSettings()
{
    // Only settings the performer chose: nothing is saved while the default device is in use.
    if (const auto state = deviceManager.createStateXml())
    {
        settings.getUserSettings()->setValue (audioDeviceStateKey, state.get());
        settings.saveIfNeeded();
    }
}

void MainComponent::showAudioSettings()
{
    // Two outputs, as a stereo pair: the Source goes to the pair chosen here, outputs 1 + 2 by default.
    auto selector = std::make_unique<juce::AudioDeviceSelectorComponent> (deviceManager, 0, 0, 2, 2, false, false, true, false);
    selector->setSize (500, 400);

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (selector.release());
    options.dialogTitle = "Audio Settings";
    options.dialogBackgroundColour = getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId);
    options.componentToCentreAround = this;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = true;
    options.launchAsync();
}

void MainComponent::showPreferences()
{
    if (preferencesWindow != nullptr)
    {
        preferencesWindow->toFront (true);
        return;
    }

    auto content = std::make_unique<PreferencesComponent> (preferences);
    content->onChange = [this] (const Preferences& changed)
    {
        preferences = changed;
        applyPreferences();
        savePreferences();
    };

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (content.release());
    options.dialogTitle = "Preferences";
    options.dialogBackgroundColour = getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId);
    options.componentToCentreAround = this;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;
    preferencesWindow = options.launchAsync();
}

void MainComponent::applyPreferences()
{
    // Editor mode is the only mode so far; the Overview's analysis is shared by both. The Layout is the Score's.
    lanesView.setFollowStyle (preferences.editor.style, preferences.editor.playheadFraction);
    overview.setDrawnFrom (preferences.overviewDrawnFrom);
    applyScoreContent();
}

bool MainComponent::isLayoutEditable() const noexcept
{
    // Under the Layout editing toggle of Editor mode, the only mode so far; Performance mode will lock the Layout
    // whatever the toggle says (ADR-0010).
    return layoutEditing;
}

void MainComponent::setLayoutEditing (bool shouldEdit)
{
    layoutEditing = shouldEdit;
    lanesView.setLayoutEditable (isLayoutEditable());
    commands.commandStatusChanged(); // updates the button and the menu tick
}

void MainComponent::applyScoreContent()
{
    const auto* score = getScore();
    const auto& layout = score != nullptr ? score->layout : preferences.defaultLayout;
    lanesView.setLayout (layout);
    if (score != nullptr)
        lanesView.setSigns (score->signs);
    else
        lanesView.setSigns ({});
    overview.setAmplitudeScale (layout.getAmplitudeScale(), layout.getDecibelFloor());
    overview.setFrequencyScale (layout.getFrequencyScale());
}

void MainComponent::setScoreLayout (const Layout& layout)
{
    if (const auto* score = getScore())
        setScoreContent (layout, score->signs);
}

void MainComponent::setScoreContent (const Layout& layout, const std::vector<Sign>& signs)
{
    auto* score = getScore();

    if (score == nullptr || ! scoreHistory.apply (*score, layout, signs))
        return;

    applyScoreContent();
    projectChanged();
}

void MainComponent::useLayoutAsDefaultForNewScores()
{
    if (const auto* score = getScore())
    {
        preferences.defaultLayout = score->layout;
        savePreferences();

        if (preferencesWindow != nullptr)
            if (auto* content = dynamic_cast<PreferencesComponent*> (preferencesWindow->getContentComponent()))
                content->setDefaultLayout (preferences.defaultLayout);
    }
}

void MainComponent::savePreferences()
{
    writePreferences (preferences, *settings.getUserSettings());
    settings.saveIfNeeded();
}

void MainComponent::audioDeviceIOCallbackWithContext (const float* const*,
                                                      int,
                                                      float* const* outputChannelData,
                                                      int numOutputChannels,
                                                      int numSamples,
                                                      const juce::AudioIODeviceCallbackContext&)
{
    transport.render (outputChannelData, numOutputChannels, numSamples);
}

void MainComponent::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    // Before any callback at a new rate: never play the Source at the wrong pitch, even for one block.
    // The message thread then disables playback in changeListenerCallback().
    if (! isSameSampleRate (device->getCurrentSampleRate(), sourceSampleRate.load()))
        transport.pause();
}

void MainComponent::changeListenerCallback (juce::ChangeBroadcaster*)
{
    saveAudioDeviceSettings();
    updatePlayability();
}

void MainComponent::switchDeviceToSourceRate()
{
    auto* device = deviceManager.getCurrentAudioDevice();

    if (device == nullptr || isSameSampleRate (device->getCurrentSampleRate(), source->sampleRate))
        return;

    // JACK, for one, offers only the server's rate: nothing to try then.
    const auto rates = device->getAvailableSampleRates();

    if (std::none_of (rates.begin(), rates.end(), [this] (double rate) { return isSameSampleRate (rate, source->sampleRate); }))
        return;

    auto setup = deviceManager.getAudioDeviceSetup();
    setup.sampleRate = source->sampleRate;
    logAudioDeviceError (deviceManager.setAudioDeviceSetup (setup, true));
}

void MainComponent::updatePlayability()
{
    const auto wasPlayable = isPlayable();
    playbackRefusal.reset();

    if (source != nullptr)
    {
        auto* device = deviceManager.getCurrentAudioDevice();

        if (device == nullptr)
            playbackRefusal = "No audio device is open. Choose one in File > Audio Settings.";
        else if (! isSameSampleRate (device->getCurrentSampleRate(), source->sampleRate))
            playbackRefusal = "The audio device runs at " + describeSampleRate (device->getCurrentSampleRate())
                            + " and can't switch to " + describeSampleRate (source->sampleRate)
                            + ". Convert the file or change the interface rate.";
    }

    if (! isPlayable())
        transport.pause();

    if (wasPlayable != isPlayable())
        commands.commandStatusChanged();

    updateTransportDisplay();
    repaint (getBottomBarArea());
}

void MainComponent::seekToTime (double secondsInSource)
{
    if (isPlayable())
        transport.seek ((juce::int64) std::llround (secondsInSource * source->sampleRate));
}

juce::String MainComponent::describeElapsedAndTotal() const
{
    if (source == nullptr)
        return {};

    return describeDuration ((double) transport.getPosition() / source->sampleRate)
         + " / " + describeDuration (source->getDurationSeconds());
}

void MainComponent::analysisResultsChanged()
{
    overview.setAnalyses (analyses.getWaveform(), analyses.getSpectrogram());
}

void MainComponent::timerCallback()
{
    updateTransportDisplay();
}

void MainComponent::updateTransportDisplay()
{
    if (source == nullptr || source->getLengthInFrames() == 0)
    {
        lanesView.setPlayhead (std::nullopt);
        overview.setPlayhead (std::nullopt);
        return;
    }

    const auto playhead = (double) transport.getPosition() / source->sampleRate;
    lanesView.setPlayhead (playhead);
    overview.setPlayhead (playhead);
    playPauseButton.setButtonText (transport.isPlaying() ? "Pause" : "Play");

    if (auto text = describeElapsedAndTotal(); text != elapsedAndTotal)
    {
        elapsedAndTotal = std::move (text);
        repaint (getBottomBarArea());
    }
}

juce::Rectangle<int> MainComponent::getBottomBarArea() const
{
    return getLocalBounds().removeFromBottom (bottomBarHeight);
}

void MainComponent::paint (juce::Graphics& g)
{
    const auto& lf = getLookAndFeel();
    g.fillAll (lf.findColour (juce::ResizableWindow::backgroundColourId));

    const auto textColour = lf.findColour (juce::Label::textColourId);
    const auto* score = getScore();

    if (isDraggingFileOver)
    {
        g.setColour (textColour);
        g.setFont (juce::FontOptions (emptyViewHeadlineFontSize).withStyle ("Bold"));
        g.drawFittedText ("Drop to open the Project", getLocalBounds().reduced (emptyViewMargin), juce::Justification::centred, 1);
        return;
    }

    if (score == nullptr)
    {
        if (! project.has_value())
        {
            const StartScreenLayout layout (getLocalBounds(), recentProjects.paths().size());
            g.setColour (textColour);
            g.setFont (juce::FontOptions (emptyViewHeadlineFontSize).withStyle ("Bold"));
            g.drawText ("DiffuScore", layout.heading, juce::Justification::centred);
            g.setColour (textColour.withAlpha (emptyViewHintAlpha));
            g.setFont (emptyViewHintFontSize);
            g.drawText ("or drop a Project folder here", layout.hint, juce::Justification::centred);
            return;
        }

        // An empty Project invites the performer to add its Source.
        const EmptyViewLayout layout (getLocalBounds());
        const auto headline = "\"" + project->getName() + "\" has no Source yet";
        const auto hint = "Add the audio file of the piece: DiffuScore copies it into the Project";
        const auto formats = describeSupportedFormats();

        g.setColour (textColour);
        g.setFont (juce::FontOptions (emptyViewHeadlineFontSize).withStyle ("Bold"));
        g.drawFittedText (headline, layout.headline, juce::Justification::centred, 1);

        g.setColour (textColour.withAlpha (emptyViewHintAlpha));
        g.setFont (emptyViewHintFontSize);
        g.drawFittedText (hint, layout.hint, juce::Justification::centred, 1);

        g.setColour (textColour.withAlpha (emptyViewFormatsAlpha));
        g.setFont (emptyViewFormatsFontSize);
        g.drawFittedText (formats, layout.formats, juce::Justification::centred, 1);
        return;
    }

    const auto bottomBar = getBottomBarArea();
    g.setColour (lf.findColour (juce::ResizableWindow::backgroundColourId).brighter (0.1f));
    g.fillRect (bottomBar);

    auto textArea = bottomBar.withLeft (layoutEditingButton.getRight() + 4); // right of the buttons
    const auto timeArea = textArea.removeFromLeft (elapsedTimeWidth);

    juce::String info;

    if (source != nullptr)
    {
        info = source->fileName
             + "   |   " + describeSampleRate (source->sampleRate)
             + "   |   " + describeChannels (source->getNumChannels());

        if (playbackRefusal.has_value())
            info += "   |   Playback unavailable: " + *playbackRefusal;
    }
    else if (! isBusy())
    {
        info = "No Source: \"" + score->sourceFileName + "\" is missing or could not be opened. File > Locate Source... replaces it.";
    }

    g.setColour (textColour);
    g.setFont (juce::FontOptions (14.0f).withStyle ("Bold"));
    g.drawFittedText (elapsedAndTotal, timeArea.reduced (8, 0), juce::Justification::centred, 1);
    g.setFont (14.0f);
    g.drawFittedText (info, textArea.reduced (10, 0), juce::Justification::centredLeft, 1);
}

void MainComponent::updateEmptyView()
{
    const auto hasScore = getScore() != nullptr;

    const std::initializer_list<juce::Component*> scoreViews { &overview, &timeRuler, &lanesView, &playPauseButton, &stopButton, &followButton, &layoutEditingButton };

    for (auto* view : scoreViews)
        view->setVisible (hasScore && ! isDraggingFileOver);

    newProjectButton.setVisible (! project.has_value() && ! isDraggingFileOver);
    openProjectButton.setVisible (! project.has_value() && ! isDraggingFileOver);
    addSourceButton.setVisible (project.has_value() && ! hasScore && ! isDraggingFileOver);
    recentProjectsView->setVisible (! project.has_value() && ! isDraggingFileOver);
    repaint();
}

void MainComponent::paintOverChildren (juce::Graphics& g)
{
    // Over the Lanes, which would otherwise hide it.
    if (isDraggingFileOver)
    {
        g.setColour (getLookAndFeel().findColour (juce::TextButton::buttonOnColourId));
        g.drawRect (getLocalBounds(), 3);
    }
}

void MainComponent::resized()
{
    const EmptyViewLayout emptyView (getLocalBounds());
    const StartScreenLayout startScreen (getLocalBounds(), recentProjects.paths().size());
    newProjectButton.setBounds (startScreen.newButton);
    openProjectButton.setBounds (startScreen.openButton);
    recentProjectsView->setBounds (startScreen.recent);
    addSourceButton.setBounds (emptyView.button);

    auto area = getLocalBounds();
    auto bottomBar = area.removeFromBottom (bottomBarHeight).reduced (4, 2);
    overview.setBounds (area.removeFromTop (OverviewView::preferredHeight));
    timeRuler.setBounds (area.removeFromTop (TimeRulerView::preferredHeight));
    lanesView.setBounds (area);

    playPauseButton.setBounds (bottomBar.removeFromLeft (transportButtonWidth));
    stopButton.setBounds (bottomBar.removeFromLeft (transportButtonWidth).withTrimmedLeft (4));
    followButton.setBounds (bottomBar.removeFromLeft (transportButtonWidth).withTrimmedLeft (4));
    layoutEditingButton.setBounds (bottomBar.removeFromLeft (transportButtonWidth).withTrimmedLeft (4));
}

juce::ApplicationCommandTarget* MainComponent::getNextCommandTarget()
{
    return juce::JUCEApplication::getInstance();
}

void MainComponent::getAllCommands (juce::Array<juce::CommandID>& ids)
{
    ids.addArray ({ newProject, openProject, saveProject, saveProjectAs, closeProject, addSource, locateSource, replaceSource, audioSettings, openPreferences,
                    playPause, stopPlayback, zoomIn, zoomOut, zoomOutToWholeSource, toggleFollow, toggleLayoutEditing, useLayoutAsDefault,
                    undoScoreEdit, redoScoreEdit, amplitudeScaleLinear, amplitudeScaleDecibel, frequencyScaleMel, frequencyScaleLinear });

    for (int i = 0; i < (int) std::size (allDecibelFloors); ++i)
        ids.add (decibelFloorFirst + i);
}

void MainComponent::getCommandInfo (juce::CommandID commandID, juce::ApplicationCommandInfo& result)
{
    const auto* score = getScore();
    // The scales act on the open Score, in Editor mode only: the only mode so far.
    const auto* layout = score != nullptr ? &score->layout : nullptr;

    if (commandID == newProject)
    {
        result.setInfo ("New Project...", "Creates a Project folder and adds the audio file of the piece to it", "File", 0);
        result.addDefaultKeypress ('n', juce::ModifierKeys::commandModifier);
        result.setActive (! isBusy());
    }
    else if (commandID == openProject)
    {
        result.setInfo ("Open Project...", "Opens a Project from its folder or its project file", "File", 0);
        result.addDefaultKeypress ('o', juce::ModifierKeys::commandModifier);
        result.setActive (! isBusy());
    }
    else if (commandID == saveProject)
    {
        result.setInfo ("Save", "Saves the changes to the Project", "File", 0);
        result.addDefaultKeypress ('s', juce::ModifierKeys::commandModifier);
        result.setActive (project.has_value() && ! isBusy());
    }
    else if (commandID == saveProjectAs)
    {
        result.setInfo ("Save Project As...", "Copies the whole Project folder, Sources included, to a new name and place, and carries on in the copy", "File", 0);
        result.addDefaultKeypress ('s', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier);
        result.setActive (project.has_value() && ! isBusy());
    }
    else if (commandID == closeProject)
    {
        result.setInfo ("Close Project", "Closes the Project", "File", 0);
        result.addDefaultKeypress ('w', juce::ModifierKeys::commandModifier);
        result.setActive (project.has_value() && ! isBusy());
    }
    else if (commandID == undoScoreEdit)
    {
        result.setInfo ("Undo", "Undoes the last Score edit", "Edit", 0);
        result.addDefaultKeypress ('z', juce::ModifierKeys::commandModifier);
        result.setActive (score != nullptr && ! isBusy() && scoreHistory.canUndo());
    }
    else if (commandID == redoScoreEdit)
    {
        result.setInfo ("Redo", "Redoes the last undone Score edit", "Edit", 0);
        result.addDefaultKeypress ('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier);
        result.setActive (score != nullptr && ! isBusy() && scoreHistory.canRedo());
    }
    else if (commandID == addSource)
    {
        result.setInfo ("Add Source...", "Copies the audio file of the piece into the empty Project", "File", 0);
        result.setActive (project.has_value() && score == nullptr && ! isBusy());
    }
    else if (commandID == locateSource)
    {
        result.setInfo ("Locate Source...", "Copies a replacement for the Score's missing Source into the Project", "File", 0);
        result.setActive (score != nullptr && source == nullptr && ! isBusy());
    }
    else if (commandID == replaceSource)
    {
        // In Editor mode only: the only mode so far.
        result.setInfo ("Replace Source...", "Copies another audio file into the Project in place of the Score's Source, keeping the times of its Signs", "File", 0);
        result.setActive (score != nullptr && source != nullptr && ! isBusy());
    }
    else if (commandID == audioSettings)
    {
        result.setInfo ("Audio Settings...", "Chooses the audio device and its outputs", "File", 0);
    }
    else if (commandID == openPreferences)
    {
        result.setInfo ("Preferences...", "Chooses how DiffuScore behaves, such as how Follow moves the Visible Range", "File", 0);
        result.addDefaultKeypress (',', juce::ModifierKeys::commandModifier);
    }
    else if (commandID == playPause)
    {
        result.setInfo ("Play/Pause", "Plays or pauses the Source", "Transport", 0);
        result.addDefaultKeypress (juce::KeyPress::spaceKey, juce::ModifierKeys::noModifiers);
        result.setActive (isPlayable());
    }
    else if (commandID == stopPlayback)
    {
        result.setInfo ("Stop", "Stops and returns to the start of the Source", "Transport", 0);
        result.setActive (isPlayable());
    }
    else if (commandID == zoomIn)
    {
        result.setInfo ("Zoom In", "Zooms in around the Playhead, or the centre when the Playhead is off screen", "View", 0);
        result.addDefaultKeypress ('+', juce::ModifierKeys::noModifiers);
        result.addDefaultKeypress ('+', juce::ModifierKeys::shiftModifier); // Shift + '=' on US layouts
        result.addDefaultKeypress ('=', juce::ModifierKeys::noModifiers);
        result.addDefaultKeypress (juce::KeyPress::numberPadAdd, juce::ModifierKeys::noModifiers);
        result.setActive (lanesView.canZoom());
    }
    else if (commandID == zoomOut)
    {
        result.setInfo ("Zoom Out", "Zooms out around the Playhead, or the centre when the Playhead is off screen", "View", 0);
        result.addDefaultKeypress ('-', juce::ModifierKeys::noModifiers);
        result.addDefaultKeypress (juce::KeyPress::numberPadSubtract, juce::ModifierKeys::noModifiers);
        result.setActive (lanesView.canZoom());
    }
    else if (commandID == zoomOutToWholeSource)
    {
        result.setInfo ("Zoom Out to Whole Source", "Shows the whole Source", "View", 0);
        result.addDefaultKeypress ('0', juce::ModifierKeys::noModifiers);
        result.addDefaultKeypress (juce::KeyPress::numberPad0, juce::ModifierKeys::noModifiers);
        result.setActive (lanesView.canZoom());
    }
    else if (commandID == toggleFollow)
    {
        result.setInfo ("Follow", "Keeps the Playhead in view while the Transport plays", "View", 0);
        result.addDefaultKeypress ('f', juce::ModifierKeys::noModifiers);
        result.setTicked (lanesView.isFollowing());
        result.setActive (source != nullptr);
    }
    else if (commandID == toggleLayoutEditing)
    {
        result.setInfo ("Layout Editing", "Shows the controls to rearrange the Lanes on the Sheet", "View", 0);
        result.addDefaultKeypress ('l', juce::ModifierKeys::noModifiers);
        result.setTicked (layoutEditing);
        result.setActive (score != nullptr); // the Lanes, and the button, show only with a Score
    }
    else if (commandID == useLayoutAsDefault)
    {
        result.setInfo ("Use this Layout as Default for New Scores", "New Scores start from a copy of this Score's Layout", "View", 0);
        result.setActive (score != nullptr);
    }
    else if (commandID == amplitudeScaleLinear || commandID == amplitudeScaleDecibel)
    {
        const auto scale = commandID == amplitudeScaleDecibel ? AmplitudeScale::decibel : AmplitudeScale::linear;
        result.setInfo (scale == AmplitudeScale::decibel ? "Decibel" : "Linear", "How the Waveform maps amplitude to height in this Score", "View", 0);
        result.setTicked (layout != nullptr && layout->getAmplitudeScale() == scale);
        result.setActive (layout != nullptr);
    }
    else if (commandID == frequencyScaleMel || commandID == frequencyScaleLinear)
    {
        const auto scale = commandID == frequencyScaleLinear ? FrequencyScale::linear : FrequencyScale::mel;
        result.setInfo (scale == FrequencyScale::linear ? "Linear" : "Mel", "How the Spectrogram maps frequency to height in this Score", "View", 0);
        result.setTicked (layout != nullptr && layout->getFrequencyScale() == scale);
        result.setActive (layout != nullptr);
    }
    else if (const auto index = commandID - decibelFloorFirst; index >= 0 && index < (int) std::size (allDecibelFloors))
    {
        const auto floor = allDecibelFloors[index];
        result.setInfo (juce::String::fromUTF8 ("\xe2\x88\x92") + juce::String (-static_cast<int> (floor)) + " dBFS",
                        "The quietest level the Waveform shows in this Score with the Decibel Amplitude scale", "View", 0);
        result.setTicked (layout != nullptr && layout->getDecibelFloor() == floor);
        result.setActive (layout != nullptr && layout->getAmplitudeScale() == AmplitudeScale::decibel);
    }
}

bool MainComponent::perform (const InvocationInfo& info)
{
    auto* score = getScore();

    switch (info.commandID)
    {
        case newProject:
            chooseNewProject();
            return true;
        case openProject:
            chooseProjectToOpen();
            return true;
        case saveProject:
            if (! isBusy())
                saveProjectFile();
            return true;
        case saveProjectAs:
            chooseSaveProjectAs();
            return true;
        case closeProject:
            askToSaveChanges ([this] { setProject (std::nullopt); });
            return true;
        case undoScoreEdit:
        case redoScoreEdit:
            if (score != nullptr && ! isBusy()
                && (info.commandID == undoScoreEdit ? scoreHistory.undo (*score) : scoreHistory.redo (*score)))
            {
                applyScoreContent();
                projectChanged();
            }
            return true;
        case addSource:
            if (project.has_value() && score == nullptr)
                chooseSourceFile (std::nullopt);
            return true;
        case locateSource:
            if (const auto* missing = getScoreSource(); missing != nullptr && source == nullptr)
                chooseSourceFile (*missing);
            return true;
        case replaceSource:
            if (const auto* present = getScoreSource(); present != nullptr && source != nullptr)
                chooseSourceFile (*present);
            return true;
        case audioSettings:
            showAudioSettings();
            return true;
        case openPreferences:
            showPreferences();
            return true;
        case playPause:
            if (isPlayable())
                transport.togglePlayPause();
            updateTransportDisplay();
            return true;
        case stopPlayback:
            transport.stop();
            updateTransportDisplay();
            return true;
        case zoomIn:
            lanesView.zoomAroundPlayhead (zoomPerKeyPress);
            return true;
        case zoomOut:
            lanesView.zoomAroundPlayhead (1.0 / zoomPerKeyPress);
            return true;
        case zoomOutToWholeSource:
            lanesView.zoomOutToWholeSource();
            return true;
        case toggleFollow:
            lanesView.setFollowing (! lanesView.isFollowing());
            return true;
        case toggleLayoutEditing:
            setLayoutEditing (! layoutEditing);
            return true;
        case useLayoutAsDefault:
            useLayoutAsDefaultForNewScores();
            return true;
        default:
            break;
    }

    if (score == nullptr)
        return false;

    const auto& layout = score->layout;

    switch (info.commandID)
    {
        case amplitudeScaleLinear:
            setScoreLayout (layout.withAmplitudeScale (AmplitudeScale::linear));
            return true;
        case amplitudeScaleDecibel:
            setScoreLayout (layout.withAmplitudeScale (AmplitudeScale::decibel));
            return true;
        case frequencyScaleMel:
            setScoreLayout (layout.withFrequencyScale (FrequencyScale::mel));
            return true;
        case frequencyScaleLinear:
            setScoreLayout (layout.withFrequencyScale (FrequencyScale::linear));
            return true;
        default:
            break;
    }

    if (const auto index = info.commandID - decibelFloorFirst; index >= 0 && index < (int) std::size (allDecibelFloors))
    {
        setScoreLayout (layout.withDecibelFloor (allDecibelFloors[index]));
        return true;
    }

    return false;
}

bool MainComponent::isInterestedInFileDrag (const juce::StringArray& files)
{
    if (files.size() != 1 || isBusy())
        return false;

    const juce::File file (files[0]);
    return file.isDirectory() || file.hasFileExtension (projectFileExtension);
}

void MainComponent::fileDragEnter (const juce::StringArray&, int, int)
{
    isDraggingFileOver = true;
    updateEmptyView();
}

void MainComponent::fileDragExit (const juce::StringArray&)
{
    isDraggingFileOver = false;
    updateEmptyView();
}

void MainComponent::filesDropped (const juce::StringArray& files, int, int)
{
    isDraggingFileOver = false;
    updateEmptyView();
    askToSaveChanges ([this, file = juce::File (files[0])] { openProjectAt (file); });
}

juce::String MainComponent::getTitle() const
{
    const juce::String app ("DiffuScore");

    if (! project.has_value())
        return app;

    return project->getName() + (hasUnsavedChanges() ? " *" : "") + juce::String::fromUTF8 (" \xe2\x80\x94 ") + app; // an em dash
}

Score* MainComponent::getScore() noexcept
{
    return project.has_value() && ! project->scores.empty() ? &project->scores.front() : nullptr;
}

const Score* MainComponent::getScore() const noexcept
{
    return project.has_value() && ! project->scores.empty() ? &project->scores.front() : nullptr;
}

const ProjectSource* MainComponent::getScoreSource() const
{
    const auto* score = getScore();
    return score != nullptr ? project->findSource (score->sourceFileName) : nullptr;
}

void MainComponent::projectChanged()
{
    if (onTitleChanged != nullptr)
        onTitleChanged();

    commands.commandStatusChanged();
    updateEmptyView();
}

void MainComponent::setProject (std::optional<Project> replacement)
{
    setSource (nullptr);
    project = std::move (replacement);
    scoreHistory = {};
    savedProject = project.value_or (Project {});
    applyScoreContent();
    projectChanged();
}

void MainComponent::recordRecentProject (const juce::File& folder)
{
    recentProjects.record (folder);
    persistRecentProjects();
}

void MainComponent::removeRecentProject (const juce::File& folder)
{
    recentProjects.remove (folder);
    persistRecentProjects();
}

void MainComponent::persistRecentProjects()
{
    settings.getUserSettings()->setValue (recentProjectsKey, recentProjects.toJson());
    settings.saveIfNeeded();
    recentProjectsView->setProjects (recentProjects);
    resized();
}

void MainComponent::setSource (std::unique_ptr<Source> newSource)
{
    // Neither the audio callback nor the analysis may touch the old Source once it is destroyed.
    deviceManager.removeAudioCallback (this);
    analyses.setSource (nullptr);
    lanesView.setSource (nullptr);
    transport.setSource (nullptr);
    source = std::move (newSource);
    sourceSampleRate = source != nullptr ? source->sampleRate : 0.0;

    if (source != nullptr)
    {
        transport.setSource (source.get());
        lanesView.setSource (source.get());
        analyses.setSource (source.get());
        switchDeviceToSourceRate();
        startTimerHz (30);
    }
    else
    {
        stopTimer();
        elapsedAndTotal.clear();
    }

    deviceManager.addAudioCallback (this); // after the switch, so audioDeviceAboutToStart() sees the new rate
    updatePlayability();
    commands.commandStatusChanged();
    updateEmptyView();
}

void MainComponent::askToSaveChanges (std::function<void()> thenContinue)
{
    if (isBusy())
        return;

    if (! hasUnsavedChanges())
    {
        thenContinue();
        return;
    }

    const auto options = juce::MessageBoxOptions()
                             .withIconType (juce::MessageBoxIconType::QuestionIcon)
                             .withTitle ("Save the changes to \"" + project->getName() + "\"?")
                             .withMessage ("Your changes to the Score will be lost if you don't save them.")
                             .withButton (juce::MessageBoxButtonOptions ("Save", 1).withPreferredAction())
                             .withButton (juce::MessageBoxButtonOptions ("Don't Save", 2))
                             .withButton (juce::MessageBoxButtonOptions ("Cancel", 0).withRole (juce::MessageBoxButtonRole::cancel))
                             .withAssociatedComponent (this);

    isAskingToSave = true;
    commands.commandStatusChanged();
    juce::AlertWindow::showAsync (options, [safeThis = SafePointer (this), thenContinue = std::move (thenContinue)] (int result)
                                  {
                                      if (safeThis == nullptr)
                                          return;

                                      safeThis->isAskingToSave = false;
                                      safeThis->commands.commandStatusChanged();

                                      if (result == 0 || (result == 1 && ! safeThis->saveProjectFile()))
                                          return;

                                      thenContinue();
                                  });
}

bool MainComponent::saveProjectFile()
{
    if (! project.has_value())
        return false;

    if (const auto written = writeProject (*project); written.failed())
    {
        showWarning ("Can't save \"" + project->getName() + "\"", written.getErrorMessage());
        return false;
    }

    savedProject = *project;
    projectChanged();
    return true;
}

void MainComponent::chooseFile (const juce::String& title, const juce::File& startingPlace, const juce::String& wildcard, int chooserFlags,
                                std::function<void (const juce::File&)> onChosen)
{
    fileChooser = std::make_unique<juce::FileChooser> (title, startingPlace, wildcard);
    fileChooser->launchAsync (chooserFlags, [safeThis = SafePointer (this), onChosen = std::move (onChosen)] (const juce::FileChooser& chooser)
                              {
                                  if (safeThis != nullptr && chooser.getResult() != juce::File() && ! safeThis->isBusy())
                                      onChosen (chooser.getResult());
                              });
}

namespace
{
/** The folder of a Project named and placed as chosen in a save dialog, which may have added the extension. */
juce::File projectFolderFromChoice (const juce::File& chosen)
{
    return chosen.hasFileExtension (projectFileExtension) ? chosen.withFileExtension ({}) : chosen;
}

/** Where to look for a Project's folder by default: the user's documents, or their home folder without one. */
juce::File getDefaultProjectPlace()
{
    const auto documents = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    return documents.isDirectory() ? documents : juce::File::getSpecialLocation (juce::File::userHomeDirectory);
}
} // namespace

void MainComponent::chooseNewProject()
{
    askToSaveChanges ([this]
                      {
                          chooseFile ("New Project: its name and place", getDefaultProjectPlace(), "*",
                                      juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                                      [this] (const juce::File& chosen)
                                      {
                                          auto created = createProject (projectFolderFromChoice (chosen));

                                          if (! created.project.has_value())
                                          {
                                              showWarning ("Can't create the Project", created.refusal);
                                              return;
                                          }

                                          setProject (std::move (created.project));
                                          recordRecentProject (project->getFolder());
                                          chooseSourceFile (std::nullopt);
                                      });
                      });
}

void MainComponent::chooseProjectToOpen()
{
    askToSaveChanges ([this]
                      {
                          chooseFile ("Open a Project: its folder or its project file", getDefaultProjectPlace(), "*" + projectFileExtension,
                                      juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                          | juce::FileBrowserComponent::canSelectDirectories,
                                      [this] (const juce::File& chosen) { openProjectAt (chosen); });
                      });
}

void MainComponent::openProjectAt (const juce::File& folderOrProjectFile)
{
    auto result = readProject (folderOrProjectFile);

    if (! result.project.has_value())
    {
        showWarning ("Can't open \"" + folderOrProjectFile.getFileName() + "\"", result.refusal);
        return;
    }

    setProject (std::move (result.project));
    recordRecentProject (project->getFolder());
    startLoadingScoreSource(); // an empty Project shows its invitation to add a Source instead
}

void MainComponent::chooseSourceFile (std::optional<ProjectSource> replaced)
{
    const auto title = replaced.has_value() ? (source != nullptr ? "Replace \"" : "Locate a replacement for \"") + replaced->fileName + "\""
                                            : juce::String ("Add the audio file of the piece");

    chooseFile (title, {}, supportedFileWildcard(), juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [this, replaced, projectFile = project->file] (const juce::File& chosen)
                {
                    // Only for the same Source of the same Project: another may have been opened meanwhile.
                    const auto* current = getScoreSource();
                    const auto isSameSource = replaced.has_value() ? current != nullptr && *current == *replaced : current == nullptr;

                    if (project.has_value() && project->file == projectFile && isSameSource)
                        startAddingSource (chosen, replaced);
                });
}

void MainComponent::startTask (const juce::String& title, TaskWindow::Task task, TaskWindow::FinishedCallback onFinished)
{
    if (isBusy())
        return;

    taskWindow = std::make_unique<TaskWindow> (title, this, std::move (task), std::move (onFinished));
    commands.commandStatusChanged();
    repaint();
    taskWindow->launchThread();
}

void MainComponent::startAddingSource (const juce::File& original, std::optional<ProjectSource> replaced)
{
    if (! project.has_value())
        return;

    struct Outcome
    {
        SourceCopyResult copy;
        SourceLoadResult load;
    };

    auto outcome = std::make_shared<Outcome>();

    startTask ("Adding " + original.getFileName(),
               [outcome, original, projectToCopyInto = *project] (const TaskWindow::ProgressCallback& onProgress)
               {
                   // The copy first, then the copy decoded, so the Source is what the Project holds (ADR-0011).
                   outcome->copy = copySourceIntoProject (original, projectToCopyInto, [&] (double progress) { return onProgress (0.5 * progress); });

                   if (outcome->copy.copy != juce::File())
                       outcome->load = loadSourceFile (outcome->copy.copy, availableRamBytes(),
                                                       [&] (double progress) { return onProgress (0.5 + 0.5 * progress); });
               },
               [this, outcome, original, replaced] (bool cancelled)
               {
                   sourceAdded (original, std::move (outcome->copy), std::move (outcome->load), cancelled, replaced);
               });
}

void MainComponent::sourceAdded (juce::File original, SourceCopyResult copy, SourceLoadResult load, bool cancelled,
                                 std::optional<ProjectSource> replaced)
{
    // Deletes the window, and the callback that called us: only use the parameters from here on.
    taskWindow = nullptr;
    commands.commandStatusChanged();
    repaint();

    if (load.source == nullptr || cancelled)
    {
        // A copy the Project won't list is not left behind.
        if (copy.copy != juce::File())
            copy.copy.deleteFile();

        const auto refusal = copy.refusal.isNotEmpty() ? copy.refusal : load.refusal;

        if (! cancelled && refusal.isNotEmpty())
            showWarning ("Can't add \"" + original.getFileName() + "\"", refusal);

        return;
    }

    const ProjectSource added { copy.copy.getFileName(), { load.source->getNumChannels(), load.source->getLengthInFrames(), load.source->sampleRate } };

    const auto addTo = [&] (const Project& to)
    {
        return replaced.has_value() ? withSourceReplaced (to, replaced->fileName, added) : withSourceAdded (to, added, preferences.defaultLayout);
    };

    // The project file lists the Source at once, so it never misses one its Score needs (ADR-0011); a Source
    // just replaced keeps its copy, no longer listed (ADR-0014). A change to the Score not yet saved stays unsaved.
    *project = addTo (*project);

    if (const auto saved = addTo (savedProject); writeProject (saved).wasOk())
        savedProject = saved;
    else
        showWarning ("Can't save \"" + project->getName() + "\"", "The project file could not be written. Save the Project to keep \"" + added.fileName + "\" in it.");

    applyScoreContent();
    setSource (std::move (load.source));
    projectChanged();

    if (replaced.has_value())
    {
        juce::StringArray warnings;

        for (const auto& warning : { describeSourceMismatch (replaced->format, added.format), describeSignsBeyondSource (*project, added.fileName) })
            if (warning.has_value())
                warnings.add (*warning);

        if (! warnings.isEmpty())
            showWarning ("\"" + added.fileName + "\" replaces \"" + replaced->fileName + "\"", warnings.joinIntoString ("\n\n"));
    }

    showPlaybackRefusal();
}

void MainComponent::startLoadingScoreSource()
{
    const auto* projectSource = getScoreSource();

    if (projectSource == nullptr)
        return;

    const auto file = project->getSourceFile (*projectSource);

    if (! file.existsAsFile())
    {
        offerToLocateSource();
        return;
    }

    auto outcome = std::make_shared<SourceLoadResult>();

    startTask ("Opening " + file.getFileName(),
               [outcome, file] (const TaskWindow::ProgressCallback& onProgress) { *outcome = loadSourceFile (file, availableRamBytes(), onProgress); },
               [this, outcome, file] (bool cancelled) { scoreSourceLoaded (file, std::move (*outcome), cancelled); });
}

void MainComponent::scoreSourceLoaded (juce::File file, SourceLoadResult result, bool cancelled)
{
    // Deletes the window, and the callback that called us: only use the parameters from here on.
    taskWindow = nullptr;
    commands.commandStatusChanged();
    repaint();

    if (result.source != nullptr && ! cancelled)
    {
        setSource (std::move (result.source));
        showPlaybackRefusal();
    }
    else if (! cancelled && ! result.cancelled)
    {
        showWarning ("Can't open \"" + file.getFileName() + "\"", result.refusal);
    }
}

void MainComponent::offerToLocateSource()
{
    const auto* missing = getScoreSource();

    if (missing == nullptr)
        return;

    const auto options = juce::MessageBoxOptions()
                             .withIconType (juce::MessageBoxIconType::WarningIcon)
                             .withTitle ("\"" + missing->fileName + "\" is missing")
                             .withMessage ("The Source \"" + missing->fileName + "\" is no longer in the Sources folder of \"" + project->getName()
                                           + "\". The Score opens without it.\n\nLocate a replacement? It will be copied into the Project.")
                             .withButton (juce::MessageBoxButtonOptions ("Locate...", 1).withPreferredAction())
                             .withButton (juce::MessageBoxButtonOptions ("Not Now", 0).withRole (juce::MessageBoxButtonRole::cancel))
                             .withAssociatedComponent (this);

    juce::AlertWindow::showAsync (options, [safeThis = SafePointer (this), expected = *missing] (int result)
                                  {
                                      // Only for the same Source still missing: the Project may have changed meanwhile.
                                      if (safeThis == nullptr || result != 1 || safeThis->source != nullptr || safeThis->isBusy())
                                          return;

                                      if (const auto* stillMissing = safeThis->getScoreSource(); stillMissing != nullptr && *stillMissing == expected)
                                          safeThis->chooseSourceFile (expected);
                                  });
}

void MainComponent::chooseSaveProjectAs()
{
    if (! project.has_value() || isBusy())
        return;

    chooseFile ("Save Project As: the copy's name and place", project->getFolder().getParentDirectory(), "*",
                juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                [this] (const juce::File& chosen) { startSavingProjectAs (projectFolderFromChoice (chosen)); });
}

void MainComponent::startSavingProjectAs (const juce::File& newFolder)
{
    if (! project.has_value())
        return;

    auto outcome = std::make_shared<ProjectResult>();

    startTask ("Copying the Project to " + newFolder.getFileName(),
               [outcome, newFolder, toCopy = *project] (const TaskWindow::ProgressCallback& onProgress)
               {
                   *outcome = diffuscore::saveProjectAs (toCopy, newFolder, onProgress);
               },
               [this, outcome] (bool) { savedProjectAs (std::move (*outcome)); });
}

void MainComponent::savedProjectAs (ProjectResult result)
{
    // Deletes the window, and the callback that called us: only use the parameters from here on.
    taskWindow = nullptr;
    commands.commandStatusChanged();

    if (result.project.has_value())
    {
        // Carries on in the copy: the same Score, and the same Source, now the copy's.
        project = savedProject = *result.project;
        recordRecentProject (project->getFolder());
        projectChanged();
    }
    else if (! result.cancelled)
    {
        showWarning ("Can't save a copy of the Project", result.refusal);
    }
}

void MainComponent::showWarning (const juce::String& title, const juce::String& message)
{
    juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                      .withIconType (juce::MessageBoxIconType::WarningIcon)
                                      .withTitle (title)
                                      .withMessage (message)
                                      .withButton ("OK", 0)
                                      .withAssociatedComponent (this),
                                  nullptr);
}

void MainComponent::showPlaybackRefusal()
{
    if (source != nullptr && playbackRefusal.has_value())
        showWarning ("Can't play \"" + source->fileName + "\"", *playbackRefusal);
}
} // namespace diffuscore
