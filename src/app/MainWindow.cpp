#include "MainWindow.h"

#include "MainComponent.h"

namespace diffuscore
{
MainWindow::MainWindow (const juce::String& name)
    : DocumentWindow (name,
                      juce::Desktop::getInstance().getDefaultLookAndFeel().findColour (backgroundColourId),
                      allButtons)
{
    mainComponent = new MainComponent (commandManager);
    setContentOwned (mainComponent, true);
    mainComponent->onTitleChanged = [this] { setName (mainComponent->getTitle()); };
    setName (mainComponent->getTitle());

    // The main component handles the File menu's Project commands, Audio Settings, Preferences (Ctrl+,), the
    // Transport (Space), Zoom (+, −, 0) and the View menu,
    // then passes other commands on to the application, which handles
    // StandardApplicationCommandIDs::quit (Ctrl+Q).
    commandManager.registerAllCommandsForTarget (mainComponent);
    commandManager.registerAllCommandsForTarget (juce::JUCEApplication::getInstance());
    commandManager.setFirstCommandTarget (mainComponent);
    addKeyListener (commandManager.getKeyMappings());

    setUsingNativeTitleBar (true);
    setApplicationCommandManagerToWatch (&commandManager);
    setMenuBar (this);
    setResizable (true, true);
    setResizeLimits (800, 500, 1 << 20, 1 << 20); // no maximum
    centreWithSize (getWidth(), getHeight());
    setVisible (true);
}

MainWindow::~MainWindow()
{
    setMenuBar (nullptr);
    commandManager.setFirstCommandTarget (nullptr);
}

void MainWindow::closeButtonPressed()
{
    juce::JUCEApplication::getInstance()->systemRequestedQuit();
}

void MainWindow::openProjectAt (const juce::File& folderOrProjectFile)
{
    mainComponent->openProjectAt (folderOrProjectFile);
}

void MainWindow::quitAfterAskingToSave()
{
    mainComponent->askToSaveChanges ([] { juce::JUCEApplication::getInstance()->quit(); });
}

juce::StringArray MainWindow::getMenuBarNames()
{
    return { "File", "Edit", "Transport", "View" };
}

juce::PopupMenu MainWindow::getMenuForIndex (int topLevelMenuIndex, const juce::String&)
{
    juce::PopupMenu menu;

    if (topLevelMenuIndex == 0)
    {
        for (const auto command : { MainComponent::newProject, MainComponent::openProject, MainComponent::saveProject, MainComponent::saveProjectAs,
                                    MainComponent::closeProject })
            menu.addCommandItem (&commandManager, command);

        menu.addSeparator();
        menu.addCommandItem (&commandManager, MainComponent::addSource);
        menu.addCommandItem (&commandManager, MainComponent::locateSource);
        menu.addCommandItem (&commandManager, MainComponent::replaceSource);
        menu.addSeparator();
        menu.addCommandItem (&commandManager, MainComponent::audioSettings);
        menu.addCommandItem (&commandManager, MainComponent::openPreferences);
        menu.addSeparator();
        menu.addCommandItem (&commandManager, juce::StandardApplicationCommandIDs::quit);
    }
    else if (topLevelMenuIndex == 1)
    {
        menu.addCommandItem (&commandManager, MainComponent::undoScoreEdit);
        menu.addCommandItem (&commandManager, MainComponent::redoScoreEdit);
    }
    else if (topLevelMenuIndex == 2)
    {
        menu.addCommandItem (&commandManager, MainComponent::playPause);
        menu.addCommandItem (&commandManager, MainComponent::stopPlayback);
    }
    else if (topLevelMenuIndex == 3)
    {
        menu.addCommandItem (&commandManager, MainComponent::zoomIn);
        menu.addCommandItem (&commandManager, MainComponent::zoomOut);
        menu.addCommandItem (&commandManager, MainComponent::zoomOutToWholeSource);
        menu.addSeparator();
        menu.addCommandItem (&commandManager, MainComponent::toggleFollow);
        menu.addCommandItem (&commandManager, MainComponent::toggleLayoutEditing);
        menu.addSeparator();

        // The open Score's scales, part of its Layout.
        juce::PopupMenu amplitudeScale, decibelFloor, frequencyScale;
        amplitudeScale.addCommandItem (&commandManager, MainComponent::amplitudeScaleLinear);
        amplitudeScale.addCommandItem (&commandManager, MainComponent::amplitudeScaleDecibel);

        for (int i = 0; i < (int) std::size (allDecibelFloors); ++i)
            decibelFloor.addCommandItem (&commandManager, MainComponent::decibelFloorFirst + i);

        frequencyScale.addCommandItem (&commandManager, MainComponent::frequencyScaleMel);
        frequencyScale.addCommandItem (&commandManager, MainComponent::frequencyScaleLinear);

        menu.addSubMenu ("Amplitude Scale", amplitudeScale);
        menu.addSubMenu ("Decibel Floor", decibelFloor);
        menu.addSubMenu ("Frequency Scale", frequencyScale);
        menu.addSeparator();
        menu.addCommandItem (&commandManager, MainComponent::useLayoutAsDefault);
    }

    return menu;
}

void MainWindow::menuItemSelected (int, int)
{
}
} // namespace diffuscore
