#include "MainComponent.h"

#include <AvailableMemory.h>

#include <functional>
#include <memory>
#include <optional>
#include <utility>

// The Project workflow of MainComponent: saving, creating, opening and copying Projects, and adding or replacing Sources.

namespace diffuscore
{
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
                             .withTitle ("Save the changes to \"" + project->getProject().getName() + "\"?")
                             .withMessage ("Your changes to the Score will be lost if you don't save them.")
                             .withButton (juce::MessageBoxButtonOptions ("Save", 1).withPreferredAction())
                             .withButton (juce::MessageBoxButtonOptions ("Don't Save", 2))
                             .withButton (juce::MessageBoxButtonOptions ("Cancel", 0).withRole (juce::MessageBoxButtonRole::cancel))
                             .withAssociatedComponent (this);

    isAskingToSave = true;
    commands.commandStatusChanged();
    juce::AlertWindow::showAsync (options, [safeThis = SafePointer (this), thenContinue = std::move (thenContinue)] (int result) {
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

    if (const auto written = project->save(); written.failed())
    {
        showWarning ("Can't save \"" + project->getProject().getName() + "\"", written.getErrorMessage());
        return false;
    }

    projectChanged();
    return true;
}

void MainComponent::chooseFile (const juce::String& title, const juce::File& startingPlace, const juce::String& wildcard, int chooserFlags,
                                std::function<void (const juce::File&)> onChosen)
{
    fileChooser = std::make_unique<juce::FileChooser> (title, startingPlace, wildcard);
    fileChooser->launchAsync (chooserFlags, [safeThis = SafePointer (this), onChosen = std::move (onChosen)] (const juce::FileChooser& chooser) {
        if (safeThis != nullptr && chooser.getResult() != juce::File() && ! safeThis->isBusy())
            onChosen (chooser.getResult());
    });
}

void MainComponent::chooseNewProject()
{
    if (isBusy())
        return;

    // Asks to save only after the choice: the Score can still be edited while the file chooser is open.
    chooseFile ("New Project: its name and place", getDefaultProjectPlace(), "*",
                juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                [this] (const juce::File& chosen) {
                    askToSaveChanges ([this, folder = projectFolderFromChoice (chosen)] { createProjectAt (folder); });
                });
}

void MainComponent::createProjectAt (const juce::File& folder)
{
    auto created = OpenProject::create (folder);

    if (! created.project.has_value())
    {
        showWarning ("Can't create the Project", created.refusal);
        return;
    }

    setProject (std::move (created.project));
    recordRecentProject (project->getProject().getFolder());
    chooseSourceFile (std::nullopt);
}

void MainComponent::chooseProjectToOpen()
{
    if (isBusy())
        return;

    // Asks to save only after the choice, as chooseNewProject() does.
    chooseFile ("Open a Project: its folder or its project file", getDefaultProjectPlace(), "*" + projectFileExtension,
                juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                    | juce::FileBrowserComponent::canSelectDirectories,
                [this] (const juce::File& chosen) { askToSaveChanges ([this, chosen] { openProjectAt (chosen); }); });
}

void MainComponent::openProjectAt (const juce::File& folderOrProjectFile)
{
    auto result = OpenProject::open (folderOrProjectFile);

    if (! result.project.has_value())
    {
        showWarning ("Can't open \"" + folderOrProjectFile.getFileName() + "\"", result.refusal);
        return;
    }

    setProject (std::move (result.project));
    recordRecentProject (project->getProject().getFolder());
    startLoadingScoreSource(); // an empty Project shows its invitation to add a Source instead
}

void MainComponent::chooseSourceFile (std::optional<ProjectSource> replaced)
{
    const auto title = replaced.has_value() ? (source != nullptr ? "Replace \"" : "Locate a replacement for \"") + replaced->fileName + "\""
                                            : juce::String ("Add the audio file of the piece");

    chooseFile (title, {}, supportedFileWildcard(), juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [this, replaced, projectFile = project->getProject().file] (const juce::File& chosen) {
                    // Only for the same Source of the same Project: another may have been opened meanwhile.
                    const auto* current = getScoreSource();
                    const auto isSameSource = replaced.has_value() ? current != nullptr && *current == *replaced : current == nullptr;

                    if (project.has_value() && project->getProject().file == projectFile && isSameSource)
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
        SourceFileResult file;
        SourceLoadResult load;
    };

    auto outcome = std::make_shared<Outcome>();

    // First the Project's own file, then that file decoded, so the Source is what the Project holds (ADR-0011).
    auto bringAndLoad = [outcome, original, openProject = project->getProject()] (const TaskWindow::ProgressCallback& onProgress) {
        outcome->file = bringSourceIntoProject (original, openProject, openProject.getSourcesFolder().getBytesFreeOnVolume(),
                                                [&] (double progress) { return onProgress (0.5 * progress); });

        if (outcome->file.file != juce::File())
            outcome->load = loadSourceFile (outcome->file.file, availableRamBytes(),
                                            [&] (double progress) { return onProgress (0.5 + 0.5 * progress); });
    };
    auto onFinished = [this, outcome, original, replaced] (bool cancelled) {
        sourceAdded (original, std::move (outcome->file), std::move (outcome->load), cancelled, replaced);
    };
    startTask ("Adding " + original.getFileName(), std::move (bringAndLoad), std::move (onFinished));
}

void MainComponent::sourceAdded (juce::File original, SourceFileResult file, SourceLoadResult load, bool cancelled,
                                 std::optional<ProjectSource> replaced)
{
    // Deletes the window, and the callback that called us: only use the parameters from here on.
    taskWindow = nullptr;
    commands.commandStatusChanged();
    repaint();

    if (load.source == nullptr || cancelled)
    {
        discardUnusedSource (file);

        const auto refusal = file.refusal.isNotEmpty() ? file.refusal : load.refusal;

        if (! cancelled && refusal.isNotEmpty())
            showWarning ("Can't add \"" + original.getFileName() + "\"", refusal);

        return;
    }

    const ProjectSource added { file.file.getFileName(), { load.source->getNumChannels(), load.source->getLengthInFrames(), load.source->sampleRate } };

    // The project file lists the Source at once, so it never misses one its Score needs (ADR-0011); a Source
    // just replaced keeps its copy, no longer listed (ADR-0014). A change to the Score not yet saved stays unsaved.
    const auto written = replaced.has_value() ? project->replaceSource (replaced->fileName, added)
                                              : project->addSource (added, preferences.defaultLayout);

    if (written.failed())
        showWarning ("Can't save \"" + project->getProject().getName() + "\"", "The project file could not be written. Save the Project to keep \"" + added.fileName + "\" in it.");

    applyScoreContent();
    setSource (std::move (load.source));
    projectChanged();

    if (replaced.has_value())
    {
        juce::StringArray warnings;

        for (const auto& warning : { describeSourceMismatch (replaced->format, added.format), describeSignsBeyondSource (project->getProject(), added.fileName) })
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

    const auto file = project->getProject().getSourceFile (*projectSource);

    if (! file.existsAsFile())
    {
        offerToLocateSource();
        return;
    }

    auto outcome = std::make_shared<SourceLoadResult>();

    auto load = [outcome, file] (const TaskWindow::ProgressCallback& onProgress) { *outcome = loadSourceFile (file, availableRamBytes(), onProgress); };
    auto onFinished = [this, outcome, file] (bool cancelled) { scoreSourceLoaded (file, std::move (*outcome), cancelled); };
    startTask ("Opening " + file.getFileName(), std::move (load), std::move (onFinished));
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
                             .withMessage ("The Source \"" + missing->fileName + "\" is no longer in the Sources folder of \"" + project->getProject().getName()
                                           + "\". The Score opens without it.\n\nLocate a replacement? The Project will keep its own copy.")
                             .withButton (juce::MessageBoxButtonOptions ("Locate...", 1).withPreferredAction())
                             .withButton (juce::MessageBoxButtonOptions ("Not Now", 0).withRole (juce::MessageBoxButtonRole::cancel))
                             .withAssociatedComponent (this);

    // Only for the same Source still missing: the Project may have changed meanwhile.
    juce::AlertWindow::showAsync (options, [safeThis = SafePointer (this), expected = *missing] (int result) {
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

    chooseFile ("Save Project As: the copy's name and place", project->getProject().getFolder().getParentDirectory(), "*",
                juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                [this, projectFile = project->getProject().file] (const juce::File& chosen) {
                    // Only for the same Project: another may have been opened meanwhile.
                    if (project.has_value() && project->getProject().file == projectFile)
                        startSavingProjectAs (projectFolderFromChoice (chosen));
                });
}

void MainComponent::startSavingProjectAs (const juce::File& newFolder)
{
    if (! project.has_value())
        return;

    auto outcome = std::make_shared<ProjectResult>();

    auto copyProject = [outcome, newFolder, toCopy = project->getProject()] (const TaskWindow::ProgressCallback& onProgress) {
        *outcome = diffuscore::saveProjectAs (toCopy, newFolder, onProgress);
    };
    auto onFinished = [this, outcome] (bool) { savedProjectAs (std::move (*outcome)); };
    startTask ("Copying the Project to " + newFolder.getFileName(), std::move (copyProject), std::move (onFinished));
}

void MainComponent::savedProjectAs (ProjectResult result)
{
    // Deletes the window, and the callback that called us: only use the parameters from here on.
    taskWindow = nullptr;
    commands.commandStatusChanged();

    if (result.project.has_value())
    {
        // Carries on in the copy: the same Score, and the same Source, now the copy's.
        project->continueInCopy (*result.project);
        recordRecentProject (project->getProject().getFolder());
        projectChanged();
    }
    else if (! result.cancelled)
    {
        showWarning ("Can't save a copy of the Project", result.refusal);
    }
}
} // namespace diffuscore
