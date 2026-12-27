#pragma once

#include "Layout.h"
#include "SourceLoading.h"
#include "Sign.h"

#include <juce_core/juce_core.h>

#include <memory>
#include <optional>
#include <vector>

namespace diffuscore
{
/** One of a Project's Sources: its copy of the original audio file, by name in the Project's Sources folder, and the
    format it had when added, so a replacement can be compared with it. */
struct ProjectSource
{
    juce::String fileName;
    SourceFormat format; // all zero when not recorded

    bool operator== (const ProjectSource&) const = default;
};

/** What a performer builds in a Project for one piece (ADR-0010): built on one of the Project's Sources, by its
    file name in the Sources folder, with its own Layout and Signs. Its name is its Source's for now, and not shown. */
struct Score
{
    juce::String name;
    juce::String sourceFileName;
    Layout layout = Layout::getDefault();
    std::vector<Sign> signs {}; // back to front, stored in the same order in the Project file

    bool operator== (const Score&) const = default;
};

/** A self-contained folder (ADR-0011) holding a copy of each of its Sources in Sources/, and one project file,
    "<Project name>.diffuscore", with its Scores; for now, at most one Source and one Score. */
struct Project
{
    /** The project file, in the Project folder. */
    juce::File file;
    std::vector<ProjectSource> sources;
    std::vector<Score> scores;

    /** The Project folder, holding the project file and Sources/. */
    juce::File getFolder() const { return file.getParentDirectory(); }

    /** The Project folder's name. */
    juce::String getName() const { return getFolder().getFileName(); }

    /** The folder holding the Project's copies of its Sources. */
    juce::File getSourcesFolder() const { return getFolder().getChildFile ("Sources"); }

    /** The Project's copy of this Source, in Sources/; it may be missing. */
    juce::File getSourceFile (const ProjectSource& source) const;

    /** The Source of this file name, or nullptr if the Project has none. */
    const ProjectSource* findSource (const juce::String& fileName) const;

    bool operator== (const Project&) const = default;
};

/** The newest format this version opens. Version 1 has no Signs, 2 adds point Signs, 3 adds intervals, and 4 adds shapes. */
constexpr int projectFormatVersion = 4;

/** The extension of project files, with its dot. */
inline const juce::String projectFileExtension = ".diffuscore";

/** The outcome of reading, creating or copying a Project: the Project, or a refusal explaining why not. */
struct ProjectResult
{
    static ProjectResult opened (Project project);
    static ProjectResult refused (juce::String reason);
    static ProjectResult cancelledCopy();

    std::optional<Project> project; // set only when opened
    juce::String refusal;           // set only when refused
    bool cancelled = false;
};

/** The Project as the XML of its project file: a <DiffuScoreProject formatVersion="..."> root with <Sources>, each
    <Source path="Sources/<file name>" channels=".." sampleRate=".." lengthInFrames="..">, and <Scores>, each
    <Score name=".." source="Sources/<file name>"> holding its <Layout> (see layoutToXml()) and any <Signs>. Paths are relative to the
    Project folder, so the folder can be copied anywhere. */
std::unique_ptr<juce::XmlElement> projectToXml (const Project& project);

/** The Project this XML describes, as the project file projectFile, as projectToXml() writes it in this or any
    earlier format version, using defaults for anything missing or not valid; elements not known, such as those of
    later versions, are ignored. Refused when there is no such XML (nullptr) or it is not a project file, and when its
    format version is newer than this version opens, rather than opening it partly. A Source whose path is not a file
    directly in Sources/ is left out, as is a Score not built on one of the Sources. */
ProjectResult projectFromXml (const juce::XmlElement* xml, const juce::File& projectFile);

/** This Project with this Source added, and a Score on it starting from this Layout, named after the Source. */
Project withSourceAdded (const Project& project, const ProjectSource& source, const Layout& layout);

/** This Project with the Source of this file name replaced by this one, under every Score built on it, which keeps
    its Layout and its Signs at their elapsed times (ADR-0014). Unchanged if there is no such Source. */
Project withSourceReplaced (const Project& project, const juce::String& fileName, const ProjectSource& replacement);

/** How a replacement Source differs from the format recorded for it, for a warning: its Channels,
    sample rate or length; nothing if it does not, or if nothing was recorded. */
std::optional<juce::String> describeSourceMismatch (const SourceFormat& recorded, const SourceFormat& replacement);

/** How many Signs extend beyond the end of the Source of this file name, over every Score built on it, for a warning
    once it has replaced a longer one (ADR-0014); nothing if none does, or the Source's length is not recorded. */
std::optional<juce::String> describeSignsBeyondSource (const Project& project, const juce::String& fileName);
} // namespace diffuscore
