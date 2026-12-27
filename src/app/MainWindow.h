#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace diffuscore
{
class MainComponent;

/** The resizable main window, titled after the open Project, with the menu bar (File → New Project, Open Project,
    Save, Save Project As, Close Project, Add Source, Locate Source, Replace Source, Audio Settings, Preferences, Quit; Transport →
    Play/Pause, Stop; View → Zoom, Follow, Layout Editing, the Score's scales, Use this Layout as Default for New
    Scores). */
class MainWindow final : public juce::DocumentWindow,
                         private juce::MenuBarModel
{
public:
    explicit MainWindow (const juce::String& name);
    ~MainWindow() override;

    void closeButtonPressed() override;

    /** Opens the Project named at launch (see MainComponent::openProjectAt()). */
    void openProjectAt (const juce::File& folderOrProjectFile);

    /** Quits, after asking to save the open Project's unsaved changes, if any. */
    void quitAfterAskingToSave();

private:
    juce::StringArray getMenuBarNames() override;
    juce::PopupMenu getMenuForIndex (int topLevelMenuIndex, const juce::String& menuName) override;
    void menuItemSelected (int menuItemID, int topLevelMenuIndex) override;

    juce::ApplicationCommandManager commandManager;
    MainComponent* mainComponent = nullptr; // the content, owned by the window

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
};
} // namespace diffuscore
