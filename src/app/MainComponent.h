#pragma once

#include "LanesView.h"
#include "OverviewView.h"
#include "SourceAnalyses.h"
#include "TaskWindow.h"
#include "TimeRulerView.h"

#include <OpenProject.h>
#include <Preferences.h>
#include <ProjectFolder.h>
#include <RecentProjects.h>
#include <SourceLoading.h>
#include <Transport.h>

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace diffuscore
{
class RecentProjectsView;
/** The content of the main window: holds the open Project (ADR-0011), its Score and the Score's Source.

    Without a Project, it shows the start screen with New Project, Open Project, Recent Projects, and a drop hint;
    with an empty Project, an invitation to add its Source. With a Score, it
    shows the Source in Lanes, as the Score's Layout arranges them (ADR-0010), under a time ruler and the Overview,
    following the Playhead (Follow) as the Preferences say, and its details in the bottom bar; a Score whose Source is
    missing shows its Lanes empty, and DiffuScore offers to locate a replacement. A Source that is present can be
    replaced too, the Score keeping its Layout and the times of its Signs (ADR-0014).

    Sign and Layout edits share the Score's undo and redo history. The title marks a Project that differs from its
    last saved state. Zoom, the Visible Range and the Transport are not saved, and a Project always opens on the
    whole Source with the Transport at the start. New Project, Open Project, Close Project and quitting ask to save
    unsaved changes first.

    Owns the audio device, switched to the Source's sample rate on load (ADR-0002), and plays the Source to it
    through the Transport. */
class MainComponent final : public juce::Component,
                            public juce::ApplicationCommandTarget,
                            public juce::FileDragAndDropTarget,
                            private juce::AudioIODeviceCallback,
                            private juce::ChangeListener,
                            private SourceAnalyses::Listener,
                            private juce::Timer
{
public:
    enum CommandIDs
    {
        newProject = 0x2000,
        audioSettings,
        playPause,
        stopPlayback,
        zoomIn,
        zoomOut,
        zoomOutToWholeSource,
        toggleFollow,
        toggleLayoutEditing,
        openPreferences,
        openProject,
        saveProject,
        saveProjectAs,
        closeProject,
        addSource,
        locateSource,
        replaceSource,
        useLayoutAsDefault,
        undoScoreEdit,
        redoScoreEdit,
        amplitudeScaleLinear,
        amplitudeScaleDecibel,
        frequencyScaleMel,
        frequencyScaleLinear,
        decibelFloorFirst // one command per Decibel floor, in the order of allDecibelFloors: keep last
    };

    explicit MainComponent (juce::ApplicationCommandManager& commandManager);
    ~MainComponent() override;

    /** Calls thenContinue at once without unsaved changes; with them, asks whether to save them first (Save, Don't
        Save, Cancel), and calls it once saved, or not saved by choice; never on Cancel, or if saving fails. Does
        nothing while a task or a question is under way. */
    void askToSaveChanges (std::function<void()> thenContinue);

    /** Opens this Project in place of the open one, or shows a message saying why it can't. Unsaved changes are lost:
        call it through askToSaveChanges() unless there can be none, as at launch. */
    void openProjectAt (const juce::File& folderOrProjectFile);

    /** The window's title: the Project's name, marked while it has unsaved changes. */
    juce::String getTitle() const;

    /** Called whenever getTitle() changes. */
    std::function<void()> onTitleChanged;

    void paint (juce::Graphics& g) override;
    void paintOverChildren (juce::Graphics& g) override;
    void resized() override;

    // ApplicationCommandTarget
    juce::ApplicationCommandTarget* getNextCommandTarget() override;
    void getAllCommands (juce::Array<juce::CommandID>& ids) override;
    void getCommandInfo (juce::CommandID commandID, juce::ApplicationCommandInfo& result) override;
    bool perform (const InvocationInfo& info) override;

    // FileDragAndDropTarget
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void fileDragExit (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    /** Everything there is to know about one command, except its place in the menus, which MainWindow decides. */
    struct Command
    {
        juce::CommandID id;
        juce::String name, description, category;
        juce::Array<juce::KeyPress> shortcuts = {}; // the defaults, if any
        std::function<void()> perform;
        std::function<bool()> isActive = [] { return true; };
        std::function<bool()> isTicked = [] { return false; }; // for toggles and choices
    };

    /** Builds the command table, from which the ApplicationCommandTarget methods are derived. */
    std::vector<Command> describeCommands();
    /** The command with this ID; nullptr if this component does not handle it. */
    const Command* findCommand (juce::CommandID commandID) const;

    // AudioIODeviceCallback: render() on the audio thread; never allocates, locks or touches the disk.
    void audioDeviceIOCallbackWithContext (const float* const* inputChannelData,
                                           int numInputChannels,
                                           float* const* outputChannelData,
                                           int numOutputChannels,
                                           int numSamples,
                                           const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceAboutToStart (juce::AudioIODevice* device) override;
    void audioDeviceStopped() override {}

    // ChangeListener: the audio device changed
    void changeListenerCallback (juce::ChangeBroadcaster* source) override;

    // SourceAnalyses::Listener: gives the Overview the Waveform and the Spectrogram
    void analysisResultsChanged() override;

    // Timer: follows the Transport with the playhead, the elapsed time and the Play/Pause button
    void timerCallback() override;
    void updateTransportDisplay();

    void initialiseAudioDevice();
    void saveAudioDeviceSettings();
    void showAudioSettings();
    void showPreferences();
    void applyPreferences();
    void savePreferences();
    /** The one place that decides whether the performer may arrange the Lanes and Layers on the Sheet: under Layout
        editing. The scales can be changed without it (ADR-0010). */
    bool isLayoutEditable() const noexcept;
    /** Switches Layout editing on or off, updating the Lanes, the button and the menu tick. */
    void setLayoutEditing (bool shouldEdit);
    void switchDeviceToSourceRate();
    void updatePlayability();
    bool isPlayable() const noexcept { return source != nullptr && ! playbackRefusal.has_value(); }
    void seekToTime (double secondsInSource);
    juce::String describeElapsedAndTotal() const;
    juce::Rectangle<int> getBottomBarArea() const;
    void updateEmptyView();
    void recordRecentProject (const juce::File& folder);
    void removeRecentProject (const juce::File& folder);
    void persistRecentProjects();
    void showWarning (const juce::String& title, const juce::String& message);
    void showPlaybackRefusal();

    /** The open Score: for now, the Project's only one. nullptr without a Project, or in an empty Project. */
    const Score* getScore() const noexcept;
    bool hasUnsavedChanges() const { return project.has_value() && project->hasUnsavedChanges(); }
    /** Whether a task (copying, decoding) or a question is under way: no other Project action starts meanwhile. */
    bool isBusy() const noexcept { return taskWindow != nullptr || isAskingToSave; }

    /** Puts this Project in place of the open one (none to close it), without its Source loaded yet. */
    void setProject (std::optional<OpenProject> replacement);
    /** Puts this Source in place of the loaded one (nullptr to unload it), at its start, on the whole of it. */
    void setSource (std::unique_ptr<Source> newSource);
    /** Updates everything that shows the Project: the title, the commands and the views. */
    void projectChanged();
    /** Shows the open Score's Layout and Signs, or the default Layout without one. */
    void applyScoreContent();
    /** Changes the open Score's Layout, keeping its Signs; the Lanes must stay as they are, as the Signs refer to them. */
    void setScoreLayout (const Layout& layout);
    /** Changes the open Score's Layout and Signs as one edit in its history, leaving the Project with unsaved changes. */
    void setScoreContent (const ScoreContent& content);
    void useLayoutAsDefaultForNewScores();

    /** Asks for a file with this title and starting place, then calls onChosen with it, unless cancelled. */
    void chooseFile (const juce::String& title, const juce::File& startingPlace, const juce::String& wildcard, int chooserFlags,
                     std::function<void (const juce::File&)> onChosen);
    void chooseNewProject();
    /** Creates a Project in this folder in place of the open one, then asks for its Source, or shows a message saying
        why it can't. Unsaved changes are lost: call it through askToSaveChanges(). */
    void createProjectAt (const juce::File& folder);
    void chooseProjectToOpen();
    /** Asks for an audio file, then adds it to the empty Project, or puts it in place of the Source replaced,
        whose own copy stays in the Sources folder: it may be the performer's only one. */
    void chooseSourceFile (std::optional<ProjectSource> replaced);
    void startAddingSource (const juce::File& original, std::optional<ProjectSource> replaced);
    void sourceAdded (juce::File original, SourceFileResult file, SourceLoadResult load, bool cancelled, std::optional<ProjectSource> replaced);
    void startLoadingScoreSource();
    void scoreSourceLoaded (juce::File file, SourceLoadResult result, bool cancelled);
    void offerToLocateSource();
    /** The Source of the open Score, as the Project lists it; nullptr without a Score. */
    const ProjectSource* getScoreSource() const;
    bool saveProjectFile();
    void chooseSaveProjectAs();
    void startSavingProjectAs (const juce::File& newFolder);
    void savedProjectAs (ProjectResult result);
    void startTask (const juce::String& title, TaskWindow::Task task, TaskWindow::FinishedCallback onFinished);

    juce::ApplicationCommandManager& commands;
    const std::vector<Command> commandTable = describeCommands();
    juce::ApplicationProperties settings;
    Preferences preferences; // as read from settings, then as changed in the Preferences window
    RecentProjects recentProjects;
    juce::AudioDeviceManager deviceManager;
    std::optional<OpenProject> project;
    std::unique_ptr<Source> source;    // the open Score's, once loaded
    Transport transport;                         // plays source; the audio callback is removed whenever source changes
    std::atomic<double> sourceSampleRate { 0.0 }; // for audioDeviceAboutToStart(), whichever thread calls it
    std::optional<juce::String> playbackRefusal;  // why the loaded Source can't play on the current device
    SourceAnalyses analyses; // after source: destroyed first, so the analyses stop before the Source goes
    LanesView lanesView { analyses }; // after the analyses its Lanes draw from, so destroyed before them
    TimeRulerView timeRuler;          // above the Lanes, spanning the same x range
    OverviewView overview;            // above the time ruler; after analyses, so destroyed before the analyses it shows
    std::unique_ptr<TaskWindow> taskWindow;
    std::unique_ptr<juce::FileChooser> fileChooser;
    juce::Component::SafePointer<juce::DialogWindow> preferencesWindow; // at most one; closed with this component
    juce::TextButton playPauseButton { "Play" };
    juce::TextButton stopButton { "Stop" };
    juce::TextButton followButton { "Follow" }; // lit while Follow is on
    juce::TextButton layoutEditingButton { "Layout" }; // lit under Layout editing
    // Only in the empty views: New and Open without a Project, Add Source in an empty Project.
    juce::TextButton newProjectButton { "New Project..." };
    juce::TextButton openProjectButton { "Open Project..." };
    juce::TextButton addSourceButton { "Add Source..." };
    std::unique_ptr<RecentProjectsView> recentProjectsView;
    juce::String elapsedAndTotal;
    bool isDraggingFileOver = false;
    bool isAskingToSave = false;
    bool layoutEditing = false; // off at every launch: not a Preference

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
} // namespace diffuscore
