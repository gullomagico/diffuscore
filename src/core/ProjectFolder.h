#pragma once

#include "Project.h"

#include <functional>

namespace diffuscore
{
/** Called while copying with the progress so far (0 to 1). Returning false stops the copy. */
using CopyProgressCallback = std::function<bool (double progress)>;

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

/** The outcome of copying an original audio file into a Project: the copy, a refusal explaining why not, or a
    cancelled copy. */
struct SourceCopyResult
{
    juce::File copy;      // set only when copied
    juce::String refusal; // set only when refused
    bool cancelled = false;
};

/** Copies the original audio file as it is, byte for byte, into the Project's Sources folder, keeping its name, or
    with " (2)", " (3)"... before the extension if a file there has it already. Refused, with a message, when the copy
    would not fit in the free disk space (see refusalBeforeCopying()) or the file cannot be read or written; a
    refused or cancelled copy leaves nothing behind. */
SourceCopyResult copySourceIntoProject (const juce::File& original, const Project& project, const CopyProgressCallback& onProgress = {});

/** Copies the whole Project folder, Sources included, to this new folder, renaming the project file after it, and
    writes this Project there: the copy, which then carries on as the Project, while the original folder stays as it
    was. Refused, with a message, if something is at that place already, it is inside the Project folder, the copy
    would not fit in the free disk space, or it fails; a refused or cancelled copy leaves nothing behind. */
ProjectResult saveProjectAs (const Project& project, const juce::File& newFolder, const CopyProgressCallback& onProgress = {});
} // namespace diffuscore
