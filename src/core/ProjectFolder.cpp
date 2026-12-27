#include "ProjectFolder.h"

namespace diffuscore
{
namespace
{
/** Copies the bytes of one file to a new file, reporting progress over all the bytes being copied as one. */
class ChunkedCopy
{
public:
    ChunkedCopy (juce::int64 totalBytesToCopy, const CopyProgressCallback& progressCallback)
        : totalBytes (std::max<juce::int64> (1, totalBytesToCopy)), onProgress (progressCallback)
    {
    }

    enum class Outcome
    {
        copied,
        failed,
        cancelled
    };

    Outcome copy (const juce::File& from, const juce::File& to)
    {
        juce::FileInputStream input (from);
        juce::FileOutputStream output (to);

        if (! input.openedOk() || ! output.openedOk() || ! output.setPosition (0) || output.truncate().failed())
            return Outcome::failed;

        juce::HeapBlock<char> buffer (chunkBytes);

        for (;;)
        {
            const auto read = input.read (buffer, chunkBytes);

            if (read < 0)
                return Outcome::failed;

            if (read == 0)
                break;

            if (! output.write (buffer, (size_t) read))
                return Outcome::failed;

            bytesCopied += read;

            if (onProgress && ! onProgress (std::min (1.0, (double) bytesCopied / (double) totalBytes)))
                return Outcome::cancelled;
        }

        output.flush();
        return input.isExhausted() && output.getStatus().wasOk() ? Outcome::copied : Outcome::failed;
    }

private:
    static constexpr int chunkBytes = 1 << 20;

    const juce::int64 totalBytes;
    const CopyProgressCallback& onProgress;
    juce::int64 bytesCopied = 0;
};

/** Where a copy of a file of this name goes in this folder: under that name, or with " (2)", " (3)"... before the
    extension if the name is taken. */
juce::File getFreeFile (const juce::File& folder, const juce::String& fileName)
{
    const auto wanted = folder.getChildFile (fileName);

    if (! wanted.exists())
        return wanted;

    const auto stem = wanted.getFileNameWithoutExtension();
    const auto extension = wanted.getFileExtension();

    for (int suffix = 2;; ++suffix)
        if (const auto candidate = folder.getChildFile (stem + " (" + juce::String (suffix) + ")" + extension); ! candidate.exists())
            return candidate;
}

juce::File getProjectFileFor (const juce::File& folder)
{
    return folder.getChildFile (folder.getFileName() + projectFileExtension);
}
} // namespace

ProjectResult readProject (const juce::File& folderOrProjectFile)
{
    auto file = folderOrProjectFile;

    if (folderOrProjectFile.isDirectory())
    {
        file = getProjectFileFor (folderOrProjectFile);

        if (! file.existsAsFile())
        {
            const auto found = folderOrProjectFile.findChildFiles (juce::File::findFiles, false, "*" + projectFileExtension);

            if (found.size() != 1)
                return ProjectResult::refused ("\"" + folderOrProjectFile.getFileName() + "\" is not a DiffuScore Project: it holds no project file ("
                                               + folderOrProjectFile.getFileName() + projectFileExtension + ").");

            file = found.getFirst();
        }
    }

    if (! file.existsAsFile())
        return ProjectResult::refused ("\"" + file.getFileName() + "\" does not exist.");

    const auto xml = juce::parseXML (file);
    return projectFromXml (xml.get(), file);
}

std::optional<juce::File> projectFromLaunchArguments (const juce::StringArray& arguments, const juce::File& workingDirectory)
{
    if (arguments.isEmpty() || arguments[0].isEmpty())
        return std::nullopt;

    return workingDirectory.getChildFile (arguments[0]);
}

juce::Result writeProject (const Project& project)
{
    const auto xml = projectToXml (project);

    // Through a temporary file, so a failure never leaves half a project file.
    if (! xml->writeTo (project.file))
        return juce::Result::fail ("The project file \"" + project.file.getFullPathName() + "\" could not be written.");

    return juce::Result::ok();
}

ProjectResult createProject (const juce::File& folder)
{
    if (folder.exists())
        return ProjectResult::refused ("\"" + folder.getFullPathName() + "\" already exists. Choose another name or place for the Project.");

    if (folder.createDirectory().failed())
        return ProjectResult::refused ("The folder \"" + folder.getFullPathName() + "\" could not be created.");

    Project project;
    project.file = getProjectFileFor (folder);
    (void) project.getSourcesFolder().createDirectory();

    if (const auto written = writeProject (project); written.failed())
    {
        folder.deleteRecursively(); // created just now: only what this function put there
        return ProjectResult::refused (written.getErrorMessage());
    }

    return ProjectResult::opened (std::move (project));
}

SourceCopyResult copySourceIntoProject (const juce::File& original, const Project& project, const CopyProgressCallback& onProgress)
{
    if (! original.existsAsFile())
        return { {}, "\"" + original.getFileName() + "\" does not exist, or is not a file.", false };

    const auto sources = project.getSourcesFolder();

    if (sources.createDirectory().failed())
        return { {}, "The folder \"" + sources.getFullPathName() + "\" could not be created.", false };

    if (const auto refusal = refusalBeforeCopying (original.getSize(), sources.getBytesFreeOnVolume()))
        return { {}, *refusal, false };

    const auto copy = getFreeFile (sources, original.getFileName());

    switch (ChunkedCopy (original.getSize(), onProgress).copy (original, copy))
    {
        case ChunkedCopy::Outcome::copied:
            return { copy, {}, false };
        case ChunkedCopy::Outcome::cancelled:
            copy.deleteFile();
            return { {}, {}, true };
        case ChunkedCopy::Outcome::failed:
            break;
    }

    copy.deleteFile();
    return { {}, "\"" + original.getFileName() + "\" could not be copied into the Project.", false };
}

ProjectResult saveProjectAs (const Project& project, const juce::File& newFolder, const CopyProgressCallback& onProgress)
{
    const auto folder = project.getFolder();

    if (newFolder.exists())
        return ProjectResult::refused ("\"" + newFolder.getFullPathName() + "\" already exists. Choose another name or place for the Project.");

    if (newFolder.isAChildOf (folder))
        return ProjectResult::refused ("A copy of the Project can't go inside the Project's own folder.");

    const auto files = folder.findChildFiles (juce::File::findFiles, true, "*", juce::File::FollowSymlinks::no);
    juce::int64 totalBytes = 0;

    for (const auto& file : files)
        totalBytes += file.getSize();

    if (const auto freeBytes = newFolder.getParentDirectory().getBytesFreeOnVolume(); totalBytes > freeBytes)
        return ProjectResult::refused ("Not enough free disk space to copy the Project: it takes " + juce::File::descriptionOfSizeInBytes (totalBytes)
                                       + ", but only " + juce::File::descriptionOfSizeInBytes (std::max<juce::int64> (freeBytes, 0)) + " is free.");

    if (newFolder.createDirectory().failed())
        return ProjectResult::refused ("The folder \"" + newFolder.getFullPathName() + "\" could not be created.");

    // From here on, a failure removes the new folder: created just now, it holds only what this function put there.
    ChunkedCopy copier (totalBytes, onProgress);

    for (const auto& file : files)
    {
        if (file == project.file)
            continue; // written below, under the new name

        const auto copy = newFolder.getChildFile (file.getRelativePathFrom (folder));

        const auto outcome = copy.getParentDirectory().createDirectory().wasOk() ? copier.copy (file, copy) : ChunkedCopy::Outcome::failed;

        if (outcome != ChunkedCopy::Outcome::copied)
        {
            newFolder.deleteRecursively();

            if (outcome == ChunkedCopy::Outcome::cancelled)
                return ProjectResult::cancelledCopy();

            return ProjectResult::refused ("\"" + file.getFileName() + "\" could not be copied to \"" + newFolder.getFullPathName() + "\".");
        }
    }

    auto copied = project;
    copied.file = getProjectFileFor (newFolder);
    (void) copied.getSourcesFolder().createDirectory();

    if (const auto written = writeProject (copied); written.failed())
    {
        newFolder.deleteRecursively();
        return ProjectResult::refused (written.getErrorMessage());
    }

    return ProjectResult::opened (std::move (copied));
}
} // namespace diffuscore
