#pragma once

#include "Project.h"

#include <optional>
#include <vector>

namespace diffuscore
{
struct OpenProjectResult;

/** The open Project: as it is now, as its project file holds it, and its Score's edit history (ADR-0013). Closing it or
    opening another replaces this object, so the history never outlives its Project.

    It reads and writes the project file itself: what counts as saved is always what a write that succeeded put there.
    Score edits stay unsaved until save(), but a Source added or replaced is written at once (ADR-0011). Every write
    that fails leaves the file as it was, and whatever the file does not hold counts as unsaved. */
class OpenProject
{
public:
    /** Opens the Project in this folder, or of this project file, as readProject() does. */
    static OpenProjectResult open (const juce::File& folderOrProjectFile);

    /** Creates an empty Project at this place, as createProject() does, and opens it. */
    static OpenProjectResult create (const juce::File& folder);

    const Project& getProject() const noexcept { return current; }

    /** The open Score: for now, the Project's only one. nullptr in an empty Project. */
    const Score* getScore() const noexcept { return current.scores.empty() ? nullptr : &current.scores.front(); }

    /** Whether the Project differs from what its project file holds. */
    bool hasUnsavedChanges() const { return current != onDisk; }

    /** Changes the Score's Layout and Signs as one edit in its history. False, with the history as it was, if that
        changes nothing or there is no Score. */
    bool editScore (const ScoreContent& content);

    bool canUndo() const noexcept { return ! past.empty(); }
    bool canRedo() const noexcept { return ! future.empty(); }

    /** Each returns false if there is nothing to undo or redo. */
    bool undo();
    bool redo();

    /** Writes the Project as it is now. */
    juce::Result save();

    /** Adds this Source to the empty Project, with a Score on it starting from this Layout, and writes it to the
        project file. If that fails, the Source is still added here. */
    juce::Result addSource (const ProjectSource& source, const Layout& layout);

    /** Replaces the Source of this file name, as withSourceReplaced() does, and writes the change to the project file
        without the Score's unsaved edits. If that fails, the Source is still replaced here. */
    juce::Result replaceSource (const juce::String& fileName, const ProjectSource& replacement);

    /** Carries on in the copy that saveProjectAs() made, and wrote, of this Project as it is now, keeping the history. */
    void continueInCopy (const Project& copy);

private:
    explicit OpenProject (Project asOnDisk);
    static OpenProjectResult fromResult (ProjectResult result);

    bool step (std::vector<ScoreContent>& from, std::vector<ScoreContent>& to);
    juce::Result writeSourceChange();

    Project current;
    Project onDisk;          // what the project file holds
    Project savedWithSource; // the last saved Score on the current Source: what a Source change writes
    std::vector<ScoreContent> past, future; // each entry holds the Layout and its Signs together
};

/** The outcome of opening or creating a Project: the open Project, or a refusal explaining why not. */
struct OpenProjectResult
{
    std::optional<OpenProject> project; // set only when opened
    juce::String refusal;               // set only when refused
};
} // namespace diffuscore
