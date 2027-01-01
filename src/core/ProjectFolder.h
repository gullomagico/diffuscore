#pragma once

#include "Project.h"

#include <functional>

namespace diffuscore
{
/** Called while comparing or copying files with the progress so far (0 to 1). Returning false stops the work. */
using FileProgressCallback = std::function<bool (double progress)>;

/** Reads the Project in this folder, or of this project file. A folder's project file is "<folder name>.diffuscore",
    or else the one project file in it. Refused, with a message, when there is none, or it cannot be read (see
    projectFromXml()). */
ProjectResult readProject (const juce::File& folderOrProjectFile);

/** The Project folder or project file that the app's launch arguments ask to open: the first one, relative to the
    working directory unless absolute. It may not exist: readProject() refuses it then. Nothing without arguments, or
    if the first is empty. */
std::optional<juce::File> projectFromLaunchArguments (const juce::StringArray& arguments, const juce::File& workingDirectory);

/** Writes the project file, replacing the one there; nothing else in the Project folder changes. */
juce::Result writeProject (const Project& project);

/** Creates a Project at this place: the folder, named as the Project, holding an empty project file of the same name
    and an empty Sources folder. Refused, with a message, if something is there already or it cannot be created. */
ProjectResult createProject (const juce::File& folder);

/** The outcome of bringing an audio file into a Project: its file in the Sources folder, a refusal explaining why not,
    or a cancellation. */
struct SourceFileResult
{
    static SourceFileResult copied (const juce::File& newCopy);
    static SourceFileResult reused (const juce::File& alreadyInSources);
    static SourceFileResult refused (juce::String reason);
    static SourceFileResult cancelledByCaller();

    juce::File file;        // set only when copied or reused
    bool isNewCopy = false; // false when the file was in the Sources folder already
    juce::String refusal;   // set only when refused
    bool cancelled = false;
};

/** Gives the Project its own file of this audio file, chosen by the performer, in its Sources folder:
    - a file directly in the Sources folder is used as it is;
    - otherwise, a file there with the same bytes is reused under the name it has, whether or not the Project lists it.
      One that can't be read counts as different, and so does a symbolic link, as its bytes may be outside the Project;
    - otherwise, the file is copied byte for byte, keeping its name, or with " (2)", " (3)"... before the extension if a
      file there has it already.

    Refused, with a message, when a copy is needed but does not fit in the free disk space, given in bytes (see
    refusalBeforeCopying()), or the file cannot be read or written. The progress covers comparing and copying as one. No
    file already in the Sources folder is ever changed, and a refused or cancelled copy leaves nothing behind. */
SourceFileResult bringSourceIntoProject (const juce::File& chosen, const Project& project, juce::int64 freeDiskBytes,
                                         const FileProgressCallback& onProgress = {});

/** Removes what bringSourceIntoProject() added for a Source the Project won't list after all, such as one that could
    not be loaded: deletes a new copy, and leaves a reused file where it is. */
void discardUnusedSource (const SourceFileResult& result);

/** Copies the whole Project folder, Sources included, to this new folder, renaming the project file after it, and
    writes this Project there: the copy, which then carries on as the Project, while the original folder stays as it
    was. Refused, with a message, if something is at that place already, it is inside the Project folder, the copy
    would not fit in the free disk space, or it fails; a refused or cancelled copy leaves nothing behind. */
ProjectResult saveProjectAs (const Project& project, const juce::File& newFolder, const FileProgressCallback& onProgress = {});
} // namespace diffuscore
