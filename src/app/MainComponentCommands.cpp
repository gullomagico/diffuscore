#include "MainComponent.h"

#include <algorithm>

// The commands of MainComponent, each described once in the table built by describeCommands().

namespace diffuscore
{
namespace
{
constexpr double zoomPerKeyPress = 2.0;
} // namespace

std::vector<MainComponent::Command> MainComponent::describeCommands()
{
    using juce::KeyPress;
    using juce::ModifierKeys;

    constexpr auto noModifiers = ModifierKeys::noModifiers;
    constexpr auto shiftKey = ModifierKeys::shiftModifier;
    constexpr auto commandKey = ModifierKeys::commandModifier;

    const auto key = [] (int keyCode, int modifiers) { return KeyPress (keyCode, modifiers, 0); };

    const auto isIdle = [this] { return ! isBusy(); };
    const auto isProjectIdle = [this] { return project.has_value() && ! isBusy(); };
    const auto hasScore = [this] { return getScore() != nullptr; };
    const auto canPlay = [this] { return isPlayable(); };
    const auto canZoom = [this] { return lanesView.canZoom(); };

    const auto addSourceToEmptyProject = [this] {
        if (project.has_value() && getScore() == nullptr)
            chooseSourceFile (std::nullopt);
    };
    const auto locateMissingSource = [this] {
        if (const auto* missing = getScoreSource(); missing != nullptr && source == nullptr)
            chooseSourceFile (*missing);
    };
    const auto replacePresentSource = [this] {
        if (const auto* present = getScoreSource(); present != nullptr && source != nullptr)
            chooseSourceFile (*present);
    };

    const auto stepThroughHistory = [this] (bool (ScoreHistory::*step) (Score&)) {
        if (auto* score = getScore(); score != nullptr && ! isBusy() && (scoreHistory.*step) (*score))
        {
            applyScoreContent();
            projectChanged();
        }
    };

    // The scales act on the open Score's Layout, in Editor mode only: the only mode so far.
    const auto changeLayout = [this] (auto change) {
        if (const auto* score = getScore())
            setScoreLayout (change (score->content.layout));
    };
    const auto amplitudeScaleIs = [this] (AmplitudeScale scale) {
        const auto* score = getScore();
        return score != nullptr && score->content.layout.getAmplitudeScale() == scale;
    };
    const auto frequencyScaleIs = [this] (FrequencyScale scale) {
        const auto* score = getScore();
        return score != nullptr && score->content.layout.getFrequencyScale() == scale;
    };
    const auto decibelFloorIs = [this] (DecibelFloor floor) {
        const auto* score = getScore();
        return score != nullptr && score->content.layout.getDecibelFloor() == floor;
    };
    const juce::String amplitudeScaleDescription ("How the Waveform maps amplitude to height in this Score");
    const juce::String frequencyScaleDescription ("How the Spectrogram maps frequency to height in this Score");

    std::vector<Command> table {
        {
            .id = newProject,
            .name = "New Project...",
            .description = "Creates a Project folder and adds the audio file of the piece to it",
            .category = "File",
            .shortcuts = { key ('n', commandKey) },
            .perform = [this] { chooseNewProject(); },
            .isActive = isIdle,
        },
        {
            .id = openProject,
            .name = "Open Project...",
            .description = "Opens a Project from its folder or its project file",
            .category = "File",
            .shortcuts = { key ('o', commandKey) },
            .perform = [this] { chooseProjectToOpen(); },
            .isActive = isIdle,
        },
        {
            .id = saveProject,
            .name = "Save",
            .description = "Saves the changes to the Project",
            .category = "File",
            .shortcuts = { key ('s', commandKey) },
            .perform = [this] {
                if (! isBusy())
                    saveProjectFile();
            },
            .isActive = isProjectIdle,
        },
        {
            .id = saveProjectAs,
            .name = "Save Project As...",
            .description = "Copies the whole Project folder, Sources included, to a new name and place, and carries on in the copy",
            .category = "File",
            .shortcuts = { key ('s', commandKey | shiftKey) },
            .perform = [this] { chooseSaveProjectAs(); },
            .isActive = isProjectIdle,
        },
        {
            .id = closeProject,
            .name = "Close Project",
            .description = "Closes the Project",
            .category = "File",
            .shortcuts = { key ('w', commandKey) },
            .perform = [this] { askToSaveChanges ([this] { setProject (std::nullopt); }); },
            .isActive = isProjectIdle,
        },
        {
            .id = addSource,
            .name = "Add Source...",
            .description = "Copies the audio file of the piece into the empty Project",
            .category = "File",
            .perform = addSourceToEmptyProject,
            .isActive = [this] { return project.has_value() && getScore() == nullptr && ! isBusy(); },
        },
        {
            .id = locateSource,
            .name = "Locate Source...",
            .description = "Copies a replacement for the Score's missing Source into the Project",
            .category = "File",
            .perform = locateMissingSource,
            .isActive = [this] { return getScore() != nullptr && source == nullptr && ! isBusy(); },
        },
        {
            .id = replaceSource, // in Editor mode only: the only mode so far
            .name = "Replace Source...",
            .description = "Copies another audio file into the Project in place of the Score's Source, keeping the times of its Signs",
            .category = "File",
            .perform = replacePresentSource,
            .isActive = [this] { return getScore() != nullptr && source != nullptr && ! isBusy(); },
        },
        {
            .id = audioSettings,
            .name = "Audio Settings...",
            .description = "Chooses the audio device and its outputs",
            .category = "File",
            .perform = [this] { showAudioSettings(); },
        },
        {
            .id = openPreferences,
            .name = "Preferences...",
            .description = "Chooses how DiffuScore behaves, such as how Follow moves the Visible Range",
            .category = "File",
            .shortcuts = { key (',', commandKey) },
            .perform = [this] { showPreferences(); },
        },

        {
            .id = playPause,
            .name = "Play/Pause",
            .description = "Plays or pauses the Source",
            .category = "Transport",
            .shortcuts = { key (KeyPress::spaceKey, noModifiers) },
            .perform = [this] {
                if (isPlayable())
                    transport.togglePlayPause();
                updateTransportDisplay();
            },
            .isActive = canPlay,
        },
        {
            .id = stopPlayback,
            .name = "Stop",
            .description = "Stops and returns to the start of the Source",
            .category = "Transport",
            .perform = [this] {
                transport.stop();
                updateTransportDisplay();
            },
            .isActive = canPlay,
        },

        {
            .id = zoomIn,
            .name = "Zoom In",
            .description = "Zooms in around the Playhead, or the centre when the Playhead is off screen",
            .category = "View",
            .shortcuts = {
                key ('+', noModifiers),
                key ('+', shiftKey), // Shift + '=' on US layouts
                key ('=', noModifiers),
                key (KeyPress::numberPadAdd, noModifiers),
            },
            .perform = [this] { lanesView.zoomAroundPlayhead (zoomPerKeyPress); },
            .isActive = canZoom,
        },
        {
            .id = zoomOut,
            .name = "Zoom Out",
            .description = "Zooms out around the Playhead, or the centre when the Playhead is off screen",
            .category = "View",
            .shortcuts = { key ('-', noModifiers), key (KeyPress::numberPadSubtract, noModifiers) },
            .perform = [this] { lanesView.zoomAroundPlayhead (1.0 / zoomPerKeyPress); },
            .isActive = canZoom,
        },
        {
            .id = zoomOutToWholeSource,
            .name = "Zoom Out to Whole Source",
            .description = "Shows the whole Source",
            .category = "View",
            .shortcuts = { key ('0', noModifiers), key (KeyPress::numberPad0, noModifiers) },
            .perform = [this] { lanesView.zoomOutToWholeSource(); },
            .isActive = canZoom,
        },
        {
            .id = toggleFollow,
            .name = "Follow",
            .description = "Keeps the Playhead in view while the Transport plays",
            .category = "View",
            .shortcuts = { key ('f', noModifiers) },
            .perform = [this] { lanesView.setFollowing (! lanesView.isFollowing()); },
            .isActive = [this] { return source != nullptr; },
            .isTicked = [this] { return lanesView.isFollowing(); },
        },
        {
            .id = toggleLayoutEditing,
            .name = "Layout Editing",
            .description = "Shows the controls to rearrange the Lanes on the Sheet",
            .category = "View",
            .shortcuts = { key ('l', noModifiers) },
            .perform = [this] { setLayoutEditing (! layoutEditing); },
            .isActive = hasScore, // the Lanes, and the button, show only with a Score
            .isTicked = [this] { return layoutEditing; },
        },
        {
            .id = useLayoutAsDefault,
            .name = "Use this Layout as Default for New Scores",
            .description = "New Scores start from a copy of this Score's Layout",
            .category = "View",
            .perform = [this] { useLayoutAsDefaultForNewScores(); },
            .isActive = hasScore,
        },

        {
            .id = undoScoreEdit,
            .name = "Undo",
            .description = "Undoes the last Score edit",
            .category = "Edit",
            .shortcuts = { key ('z', commandKey) },
            .perform = [stepThroughHistory] { stepThroughHistory (&ScoreHistory::undo); },
            .isActive = [this] { return getScore() != nullptr && ! isBusy() && scoreHistory.canUndo(); },
        },
        {
            .id = redoScoreEdit,
            .name = "Redo",
            .description = "Redoes the last undone Score edit",
            .category = "Edit",
            .shortcuts = { key ('z', commandKey | shiftKey) },
            .perform = [stepThroughHistory] { stepThroughHistory (&ScoreHistory::redo); },
            .isActive = [this] { return getScore() != nullptr && ! isBusy() && scoreHistory.canRedo(); },
        },

        {
            .id = amplitudeScaleLinear,
            .name = "Linear",
            .description = amplitudeScaleDescription,
            .category = "View",
            .perform = [changeLayout] { changeLayout ([] (const Layout& layout) { return layout.withAmplitudeScale (AmplitudeScale::linear); }); },
            .isActive = hasScore,
            .isTicked = [amplitudeScaleIs] { return amplitudeScaleIs (AmplitudeScale::linear); },
        },
        {
            .id = amplitudeScaleDecibel,
            .name = "Decibel",
            .description = amplitudeScaleDescription,
            .category = "View",
            .perform = [changeLayout] { changeLayout ([] (const Layout& layout) { return layout.withAmplitudeScale (AmplitudeScale::decibel); }); },
            .isActive = hasScore,
            .isTicked = [amplitudeScaleIs] { return amplitudeScaleIs (AmplitudeScale::decibel); },
        },
        {
            .id = frequencyScaleMel,
            .name = "Mel",
            .description = frequencyScaleDescription,
            .category = "View",
            .perform = [changeLayout] { changeLayout ([] (const Layout& layout) { return layout.withFrequencyScale (FrequencyScale::mel); }); },
            .isActive = hasScore,
            .isTicked = [frequencyScaleIs] { return frequencyScaleIs (FrequencyScale::mel); },
        },
        {
            .id = frequencyScaleLinear,
            .name = "Linear",
            .description = frequencyScaleDescription,
            .category = "View",
            .perform = [changeLayout] { changeLayout ([] (const Layout& layout) { return layout.withFrequencyScale (FrequencyScale::linear); }); },
            .isActive = hasScore,
            .isTicked = [frequencyScaleIs] { return frequencyScaleIs (FrequencyScale::linear); },
        },
    };

    for (int i = 0; i < (int) std::size (allDecibelFloors); ++i)
    {
        const auto floor = allDecibelFloors[i];

        table.push_back ({
            .id = decibelFloorFirst + i,
            .name = juce::String::fromUTF8 ("\xe2\x88\x92") + juce::String (-static_cast<int> (floor)) + " dBFS", // a minus sign
            .description = "The quietest level the Waveform shows in this Score with the Decibel Amplitude scale",
            .category = "View",
            .perform = [changeLayout, floor] { changeLayout ([floor] (const Layout& layout) { return layout.withDecibelFloor (floor); }); },
            .isActive = [amplitudeScaleIs] { return amplitudeScaleIs (AmplitudeScale::decibel); },
            .isTicked = [decibelFloorIs, floor] { return decibelFloorIs (floor); },
        });
    }

    return table;
}

const MainComponent::Command* MainComponent::findCommand (juce::CommandID commandID) const
{
    const auto found = std::find_if (commandTable.begin(), commandTable.end(), [commandID] (const Command& c) { return c.id == commandID; });
    return found != commandTable.end() ? &*found : nullptr;
}

juce::ApplicationCommandTarget* MainComponent::getNextCommandTarget()
{
    return juce::JUCEApplication::getInstance();
}

void MainComponent::getAllCommands (juce::Array<juce::CommandID>& ids)
{
    for (const auto& command : commandTable)
        ids.add (command.id);
}

void MainComponent::getCommandInfo (juce::CommandID commandID, juce::ApplicationCommandInfo& result)
{
    const auto* command = findCommand (commandID);

    if (command == nullptr)
        return;

    result.setInfo (command->name, command->description, command->category, 0);
    result.defaultKeypresses.addArray (command->shortcuts);
    result.setTicked (command->isTicked());
    result.setActive (command->isActive());
}

bool MainComponent::perform (const InvocationInfo& info)
{
    const auto* command = findCommand (info.commandID);

    if (command == nullptr)
        return false;

    command->perform();
    return true;
}
} // namespace diffuscore
