#include "MainComponent.h"

#include "PreferencesComponent.h"
#include "SourceLoadingWindow.h"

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
constexpr int emptyViewButtonWidth = 120;
constexpr int emptyViewButtonHeight = 32;
constexpr int emptyViewLineHeight = 22;
constexpr int emptyViewGap = 16;
constexpr int emptyViewMargin = 20;
constexpr float emptyViewHeadlineFontSize = 24.0f;
constexpr float emptyViewHintFontSize = 15.0f;
constexpr float emptyViewFormatsFontSize = 13.0f;
constexpr float emptyViewHintAlpha = 0.7f;
constexpr float emptyViewFormatsAlpha = 0.45f; // faint: a detail, not part of the invitation

/** The empty view's parts, centred in the window: headline, Open button, then the hint and the formats lines. */
struct EmptyViewLayout
{
    explicit EmptyViewLayout (juce::Rectangle<int> area)
    {
        const auto totalHeight = emptyViewHeadlineHeight + emptyViewGap + emptyViewButtonHeight + emptyViewGap + 2 * emptyViewLineHeight;
        auto column = area.reduced (emptyViewMargin, 0).withSizeKeepingCentre (area.getWidth() - 2 * emptyViewMargin, totalHeight);

        headline = column.removeFromTop (emptyViewHeadlineHeight);
        column.removeFromTop (emptyViewGap);
        button = column.removeFromTop (emptyViewButtonHeight).withSizeKeepingCentre (emptyViewButtonWidth, emptyViewButtonHeight);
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
    lanesView.onLayoutChanged = [this] (const Layout& layout) { layoutChanged (layout); };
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

    openButton.setWantsKeyboardFocus (false);
    openButton.setCommandToTrigger (&commands, openFile, false);
    addChildComponent (openButton);

    playPauseButton.setCommandToTrigger (&commands, playPause, true);
    stopButton.setCommandToTrigger (&commands, stopPlayback, true);
    followButton.setCommandToTrigger (&commands, toggleFollow, true);
    layoutEditingButton.setCommandToTrigger (&commands, toggleLayoutEditing, true);

    settings.setStorageParameters (settingsFileOptions());
    preferences = readPreferences (*settings.getUserSettings());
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
    // Editor mode is the only mode so far; the Amplitude scale, the Frequency scale, the Layout and the Overview's analysis
    // are shared by both.
    lanesView.setFollowStyle (preferences.editor.style, preferences.editor.playheadFraction);
    lanesView.setAmplitudeScale (preferences.amplitudeScale, preferences.decibelFloor);
    lanesView.setFrequencyScale (preferences.frequencyScale);
    lanesView.setLayout (preferences.layout);
    overview.setDrawnFrom (preferences.overviewDrawnFrom);
    overview.setAmplitudeScale (preferences.amplitudeScale, preferences.decibelFloor);
    overview.setFrequencyScale (preferences.frequencyScale);
}

bool MainComponent::isLayoutEditable() const noexcept
{
    // Under the Layout editing toggle of Editor mode, the only mode so far; Performance mode will lock the Layout
    // whatever the toggle says (ADR-0008).
    return layoutEditing;
}

void MainComponent::setLayoutEditing (bool shouldEdit)
{
    layoutEditing = shouldEdit;
    lanesView.setLayoutEditable (isLayoutEditable());
    commands.commandStatusChanged(); // updates the button and the menu tick
}

void MainComponent::layoutChanged (const Layout& layout)
{
    preferences.layout = layout;
    savePreferences();

    if (preferencesWindow != nullptr)
        if (auto* content = dynamic_cast<PreferencesComponent*> (preferencesWindow->getContentComponent()))
            content->setLayout (layout);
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

    if (source == nullptr)
    {
        // The empty view: the whole window invites the performer to open an audio file.
        g.setColour (textColour);
        g.setFont (juce::FontOptions (emptyViewHeadlineFontSize).withStyle ("Bold"));

        if (isDraggingFileOver)
        {
            g.drawFittedText ("Drop to open", getLocalBounds().reduced (emptyViewMargin), juce::Justification::centred, 1);
            return;
        }

        const EmptyViewLayout layout (getLocalBounds());
        g.drawFittedText ("Open an audio file to start", layout.headline, juce::Justification::centred, 1);

        juce::String hint ("or drop one here");

        if (const auto shortcut = describeOpenFileShortcut(); shortcut.isNotEmpty())
            hint << "  " << juce::String::charToString (0x00b7) << "  " << shortcut; // a middle dot

        g.setColour (textColour.withAlpha (emptyViewHintAlpha));
        g.setFont (emptyViewHintFontSize);
        g.drawFittedText (hint, layout.hint, juce::Justification::centred, 1);

        g.setColour (textColour.withAlpha (emptyViewFormatsAlpha));
        g.setFont (emptyViewFormatsFontSize);
        g.drawFittedText (describeSupportedFormats(), layout.formats, juce::Justification::centred, 1);
        return;
    }

    const auto bottomBar = getBottomBarArea();
    g.setColour (lf.findColour (juce::ResizableWindow::backgroundColourId).brighter (0.1f));
    g.fillRect (bottomBar);

    auto textArea = bottomBar.withLeft (layoutEditingButton.getRight() + 4); // right of the buttons
    const auto timeArea = textArea.removeFromLeft (elapsedTimeWidth);

    auto info = source->fileName
              + "   |   " + describeSampleRate (source->sampleRate)
              + "   |   " + describeChannels (source->getNumChannels());

    if (playbackRefusal.has_value())
        info += "   |   Playback unavailable: " + *playbackRefusal;

    g.setColour (textColour);
    g.setFont (juce::FontOptions (14.0f).withStyle ("Bold"));
    g.drawFittedText (elapsedAndTotal, timeArea.reduced (8, 0), juce::Justification::centred, 1);
    g.setFont (14.0f);
    g.drawFittedText (info, textArea.reduced (10, 0), juce::Justification::centredLeft, 1);
}

void MainComponent::updateEmptyView()
{
    const auto isEmpty = source == nullptr;

    const std::initializer_list<juce::Component*> sourceViews { &overview, &timeRuler, &lanesView, &playPauseButton, &stopButton, &followButton, &layoutEditingButton };

    for (auto* view : sourceViews)
        view->setVisible (! isEmpty);

    openButton.setVisible (isEmpty && ! isDraggingFileOver);
    repaint();
}

juce::String MainComponent::describeOpenFileShortcut() const
{
    const auto keys = commands.getKeyMappings()->getKeyPressesAssignedToCommand (openFile);

    if (keys.isEmpty())
        return {};

   #if JUCE_MAC
    return keys.getFirst().getTextDescriptionWithIcons(); // e.g. "⌘O"
   #else
    // JUCE writes "ctrl + O"; people expect "Ctrl+O".
    auto parts = juce::StringArray::fromTokens (keys.getFirst().getTextDescription(), "+", {});
    parts.trim();
    parts.removeEmptyStrings();

    for (auto& part : parts)
        part = part.substring (0, 1).toUpperCase() + part.substring (1);

    return parts.joinIntoString ("+");
   #endif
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
    openButton.setBounds (EmptyViewLayout (getLocalBounds()).button);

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
    ids.addArray ({ openFile, audioSettings, openPreferences, playPause, stopPlayback, zoomIn, zoomOut, zoomOutToWholeSource, toggleFollow, toggleLayoutEditing });
}

void MainComponent::getCommandInfo (juce::CommandID commandID, juce::ApplicationCommandInfo& result)
{
    if (commandID == openFile)
    {
        result.setInfo ("Open...", "Opens an audio file as the Source", "File", 0);
        result.addDefaultKeypress ('o', juce::ModifierKeys::commandModifier);
        result.setActive (! isLoading());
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
        result.setActive (source != nullptr); // the Lanes, and the button, show only with a Source
    }
}

bool MainComponent::perform (const InvocationInfo& info)
{
    switch (info.commandID)
    {
        case openFile:
            chooseFileToOpen();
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
        default:
            return false;
    }
}

bool MainComponent::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() == 1 && ! isLoading();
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
    requestOpen (juce::File (files[0]));
}

void MainComponent::chooseFileToOpen()
{
    if (isLoading())
        return;

    fileChooser = std::make_unique<juce::FileChooser> ("Open an audio file", juce::File(), supportedFileWildcard());
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safeThis = SafePointer (this)] (const juce::FileChooser& chooser)
                              {
                                  if (safeThis != nullptr && chooser.getResult() != juce::File())
                                      safeThis->requestOpen (chooser.getResult());
                              });
}

void MainComponent::requestOpen (const juce::File& file)
{
    if (isLoading() || isConfirmingReplace)
        return;

    if (source == nullptr)
    {
        startLoading (file);
        return;
    }

    const auto options = juce::MessageBoxOptions()
                             .withIconType (juce::MessageBoxIconType::QuestionIcon)
                             .withTitle ("Replace the Source?")
                             .withMessage ("\"" + source->fileName + "\" is open. Open \"" + file.getFileName() + "\" instead?")
                             .withButton (juce::MessageBoxButtonOptions ("Open", 1).withPreferredAction())
                             .withButton (juce::MessageBoxButtonOptions ("Cancel", 0).withRole (juce::MessageBoxButtonRole::cancel))
                             .withAssociatedComponent (this);

    isConfirmingReplace = true;
    juce::AlertWindow::showAsync (options, [safeThis = SafePointer (this), file] (int result)
                                  {
                                      if (safeThis == nullptr)
                                          return;

                                      safeThis->isConfirmingReplace = false;

                                      if (result == 1)
                                          safeThis->startLoading (file);
                                  });
}

void MainComponent::startLoading (const juce::File& file)
{
    if (isLoading())
        return;

    loadingWindow = std::make_unique<SourceLoadingWindow> (file, this, [this, file] (SourceLoadResult result)
                                                           {
                                                               loadingFinished (file, std::move (result));
                                                           });
    commands.commandStatusChanged();
    loadingWindow->launchThread();
}

void MainComponent::loadingFinished (juce::File file, SourceLoadResult result)
{
    // Deletes the window, and the callback that called us: only use the parameters from here on.
    loadingWindow = nullptr;
    commands.commandStatusChanged();

    if (result.source != nullptr)
    {
        // Neither the audio callback nor the analysis may touch the old Source once it is destroyed.
        deviceManager.removeAudioCallback (this);
        analyses.setSource (nullptr);
        lanesView.setSource (nullptr);
        source = std::move (result.source);
        transport.setSource (source.get());
        sourceSampleRate = source->sampleRate;
        lanesView.setSource (source.get());
        analyses.setSource (source.get());

        switchDeviceToSourceRate();
        deviceManager.addAudioCallback (this); // after the switch, so audioDeviceAboutToStart() sees the new rate
        updatePlayability();
        commands.commandStatusChanged();
        startTimerHz (30);
        updateEmptyView();

        if (playbackRefusal.has_value())
            juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                              .withIconType (juce::MessageBoxIconType::WarningIcon)
                                              .withTitle ("Can't play \"" + source->fileName + "\"")
                                              .withMessage (*playbackRefusal)
                                              .withButton ("OK", 0)
                                              .withAssociatedComponent (this),
                                          nullptr);
    }
    else if (! result.cancelled)
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                          .withIconType (juce::MessageBoxIconType::WarningIcon)
                                          .withTitle ("Can't open \"" + file.getFileName() + "\"")
                                          .withMessage (result.refusal)
                                          .withButton ("OK", 0)
                                          .withAssociatedComponent (this),
                                      nullptr);
    }
}
} // namespace diffuscore
