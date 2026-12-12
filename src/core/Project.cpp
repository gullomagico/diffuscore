#include "Project.h"

#include "LayoutXml.h"

#include <algorithm>
#include <cmath>

namespace diffuscore
{
namespace
{
const juce::Identifier projectTag { "DiffuScoreProject" };
const juce::Identifier sourcesTag { "Sources" };
const juce::Identifier sourceTag { "Source" };
const juce::Identifier scoresTag { "Scores" };
const juce::Identifier scoreTag { "Score" };
const juce::Identifier layoutTag { "Layout" };
const juce::Identifier formatVersionAttribute { "formatVersion" };
const juce::Identifier pathAttribute { "path" };
const juce::Identifier channelsAttribute { "channels" };
const juce::Identifier sampleRateAttribute { "sampleRate" };
const juce::Identifier lengthInFramesAttribute { "lengthInFrames" };
const juce::Identifier nameAttribute { "name" };
const juce::Identifier scoreSourceAttribute { "source" };

const juce::String sourcesFolderName = "Sources"; // as Project::getSourcesFolder() names it, in paths

juce::String toPath (const juce::String& sourceFileName)
{
    return sourcesFolderName + "/" + sourceFileName;
}

/** The file name in Sources/ that this path names, or none for any path that is not a file directly in Sources/. */
std::optional<juce::String> sourceFileNameFromPath (const juce::String& path)
{
    if (! path.startsWith (sourcesFolderName + "/"))
        return std::nullopt;

    const auto fileName = path.fromFirstOccurrenceOf ("/", false, false);

    if (fileName.isEmpty() || fileName == "." || fileName == ".." || fileName.containsAnyOf ("/\\:"))
        return std::nullopt;

    return fileName;
}

SourceFormat readFormat (const juce::XmlElement& element)
{
    SourceFormat format;
    format.numChannels = std::max (0, element.getIntAttribute (channelsAttribute));
    format.lengthInFrames = std::max<juce::int64> (0, element.getStringAttribute (lengthInFramesAttribute).getLargeIntValue());

    if (const auto rate = element.getDoubleAttribute (sampleRateAttribute); std::isfinite (rate) && rate > 0.0)
        format.sampleRate = rate;

    return format;
}
} // namespace

juce::File Project::getSourceFile (const ProjectSource& source) const
{
    return getSourcesFolder().getChildFile (source.fileName);
}

const ProjectSource* Project::findSource (const juce::String& fileName) const
{
    const auto found = std::find_if (sources.begin(), sources.end(), [&] (const auto& source) { return source.fileName == fileName; });
    return found != sources.end() ? &*found : nullptr;
}

ProjectResult ProjectResult::opened (Project project)
{
    return { std::move (project), {}, false };
}

ProjectResult ProjectResult::refused (juce::String reason)
{
    return { std::nullopt, std::move (reason), false };
}

ProjectResult ProjectResult::cancelledCopy()
{
    return { std::nullopt, {}, true };
}

std::unique_ptr<juce::XmlElement> projectToXml (const Project& project)
{
    auto root = std::make_unique<juce::XmlElement> (projectTag);
    root->setAttribute (formatVersionAttribute, projectFormatVersion);

    auto* sources = root->createNewChildElement (sourcesTag);

    for (const auto& source : project.sources)
    {
        auto* element = sources->createNewChildElement (sourceTag);
        element->setAttribute (pathAttribute, toPath (source.fileName));
        element->setAttribute (channelsAttribute, source.format.numChannels);
        element->setAttribute (sampleRateAttribute, source.format.sampleRate);
        element->setAttribute (lengthInFramesAttribute, juce::String (source.format.lengthInFrames));
    }

    auto* scores = root->createNewChildElement (scoresTag);

    for (const auto& score : project.scores)
    {
        auto* element = scores->createNewChildElement (scoreTag);
        element->setAttribute (nameAttribute, score.name);
        element->setAttribute (scoreSourceAttribute, toPath (score.sourceFileName));
        element->addChildElement (layoutToXml (score.layout).release());
    }

    return root;
}

ProjectResult projectFromXml (const juce::XmlElement* xml, const juce::File& projectFile)
{
    if (xml == nullptr || ! xml->hasTagName (projectTag.toString()))
        return ProjectResult::refused ("\"" + projectFile.getFileName() + "\" is not a DiffuScore project file.");

    // Missing or unreadable, it can only be older than the versions that wrote it.
    if (xml->getIntAttribute (formatVersionAttribute) > projectFormatVersion)
        return ProjectResult::refused ("\"" + projectFile.getFileName() + "\" was made with a newer version of DiffuScore. "
                                       "Update DiffuScore to open it.");

    Project project;
    project.file = projectFile;

    if (const auto* sources = xml->getChildByName (sourcesTag))
        for (const auto* element : sources->getChildWithTagNameIterator (sourceTag.toString()))
            if (const auto fileName = sourceFileNameFromPath (element->getStringAttribute (pathAttribute));
                fileName.has_value() && project.findSource (*fileName) == nullptr)
                project.sources.push_back ({ *fileName, readFormat (*element) });

    if (const auto* scores = xml->getChildByName (scoresTag))
    {
        for (const auto* element : scores->getChildWithTagNameIterator (scoreTag.toString()))
        {
            const auto sourceFileName = sourceFileNameFromPath (element->getStringAttribute (scoreSourceAttribute));

            if (! sourceFileName.has_value() || project.findSource (*sourceFileName) == nullptr)
                continue;

            Score score;
            score.sourceFileName = *sourceFileName;
            score.name = element->getStringAttribute (nameAttribute, juce::File::createFileWithoutCheckingPath (*sourceFileName).getFileNameWithoutExtension());

            if (const auto* layout = element->getChildByName (layoutTag))
                score.layout = layoutFromXml (*layout);

            project.scores.push_back (std::move (score));
        }
    }

    return ProjectResult::opened (std::move (project));
}

Project withSourceAdded (const Project& project, const ProjectSource& source, const Layout& layout)
{
    auto added = project;
    added.sources.push_back (source);
    added.scores.push_back ({ juce::File::createFileWithoutCheckingPath (source.fileName).getFileNameWithoutExtension(), source.fileName, layout });
    return added;
}

Project withSourceReplaced (const Project& project, const juce::String& fileName, const ProjectSource& replacement)
{
    auto replaced = project;

    for (auto& source : replaced.sources)
        if (source.fileName == fileName)
            source = replacement;

    for (auto& score : replaced.scores)
        if (score.sourceFileName == fileName)
            score.sourceFileName = replacement.fileName;

    return replaced;
}

std::optional<juce::String> describeSourceMismatch (const SourceFormat& recorded, const SourceFormat& replacement)
{
    const auto describeChannels = [] (int numChannels) { return numChannels == 1 ? juce::String ("Mono") : juce::String ("Stereo"); };
    const auto describeRate = [] (double rate) { return juce::String (juce::roundToInt (rate)) + " Hz"; };
    juce::StringArray differences;

    if (recorded.numChannels > 0 && recorded.numChannels != replacement.numChannels)
        differences.add (describeChannels (replacement.numChannels) + " instead of " + describeChannels (recorded.numChannels));

    if (recorded.sampleRate > 0.0 && juce::roundToInt (recorded.sampleRate) != juce::roundToInt (replacement.sampleRate))
        differences.add (describeRate (replacement.sampleRate) + " instead of " + describeRate (recorded.sampleRate));

    if (recorded.lengthInFrames > 0 && recorded.lengthInFrames != replacement.lengthInFrames)
        differences.add ("a length of " + juce::String (replacement.lengthInFrames) + " frames instead of " + juce::String (recorded.lengthInFrames));

    if (differences.isEmpty())
        return std::nullopt;

    return "It differs from the Source this Project was built on: " + differences.joinIntoString ("; ") + ".";
}
} // namespace diffuscore
