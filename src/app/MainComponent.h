#pragma once

#include "LanesView.h"
#include "OverviewView.h"
#include "SourceAnalyses.h"
#include "TimeRulerView.h"

#include <Preferences.h>
#include <SourceLoading.h>
#include <Transport.h>

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace diffuscore
{
class SourceLoadingWindow;

/** The content of the main window: holds the Source, opens files by menu or drag-and-drop,
    shows only an invitation to open one until a Source is loaded, then shows the Source in Lanes (as the Layout Preference arranges them) under a time ruler and the Overview, following the Playhead (Follow) as the Preferences say, and its details in the bottom bar. Owns the audio device,
    switched to the Source's sample rate on load (ADR-0002), and plays the Source to it through the Transport. */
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
        openFile = 0x2000,
        audioSettings,
        playPause,
        stopPlayback,
        zoomIn,
        zoomOut,
        zoomOutToWholeSource,
        toggleFollow,
        toggleLayoutEditing,
        openPreferences
    };

    explicit MainComponent (juce::ApplicationCommandManager& commandManager);
    ~MainComponent() override;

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
    /** The one place that decides whether the performer may change the Layout: under Layout editing. */
    bool isLayoutEditable() const noexcept;
    /** Switches Layout editing on or off, updating the Lanes, the button and the menu tick. */
    void setLayoutEditing (bool shouldEdit);
    void layoutChanged (const Layout& layout);
    void switchDeviceToSourceRate();
    void updatePlayability();
    bool isPlayable() const noexcept { return source != nullptr && ! playbackRefusal.has_value(); }
    void seekToTime (double secondsInSource);
    juce::String describeElapsedAndTotal() const;
    juce::Rectangle<int> getBottomBarArea() const;
    void updateEmptyView();
    juce::String describeOpenFileShortcut() const;

    void chooseFileToOpen();
    void requestOpen (const juce::File& file);
    void startLoading (const juce::File& file);
    void loadingFinished (juce::File file, SourceLoadResult result);
    bool isLoading() const noexcept { return loadingWindow != nullptr; }

    juce::ApplicationCommandManager& commands;
    juce::ApplicationProperties settings;
    Preferences preferences; // as read from settings, then as changed in the Preferences window
    juce::AudioDeviceManager deviceManager;
    std::unique_ptr<Source> source;
    Transport transport;                         // plays source; the audio callback is removed whenever source changes
    std::atomic<double> sourceSampleRate { 0.0 }; // for audioDeviceAboutToStart(), whichever thread calls it
    std::optional<juce::String> playbackRefusal;  // why the loaded Source can't play on the current device
    SourceAnalyses analyses; // after source: destroyed first, so the analyses stop before the Source goes
    LanesView lanesView { analyses }; // after the analyses its Lanes draw from, so destroyed before them
    TimeRulerView timeRuler;          // above the Lanes, spanning the same x range
    OverviewView overview;            // above the time ruler; after analyses, so destroyed before the analyses it shows
    std::unique_ptr<SourceLoadingWindow> loadingWindow;
    std::unique_ptr<juce::FileChooser> fileChooser;
    juce::Component::SafePointer<juce::DialogWindow> preferencesWindow; // at most one; closed with this component
    juce::TextButton playPauseButton { "Play" };
    juce::TextButton stopButton { "Stop" };
    juce::TextButton followButton { "Follow" }; // lit while Follow is on
    juce::TextButton layoutEditingButton { "Layout" }; // lit under Layout editing
    juce::TextButton openButton { "Open..." };  // only in the empty view, before a Source is loaded
    juce::String elapsedAndTotal;
    bool isDraggingFileOver = false;
    bool isConfirmingReplace = false;
    bool layoutEditing = false; // off at every launch: not a Preference

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
} // namespace diffuscore
