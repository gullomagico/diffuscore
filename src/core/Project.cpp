#include "Project.h"

#include "LayoutText.h"
#include "LayoutXml.h"

#include <algorithm>
#include <charconv>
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
const juce::Identifier signsTag { "Signs" };
const juce::Identifier textSignTag { "TextSign" };
const juce::Identifier shapeSignTag { "ShapeSign" };
const juce::Identifier formAttribute { "form" };
const juce::Identifier strokePercentAttribute { "strokePercent" };
const juce::Identifier heightPercentAttribute { "heightPercent" };
const juce::Identifier slopePercentAttribute { "slopePercent" };
const juce::Identifier arrowheadAttribute { "arrowhead" };

constexpr std::pair<ShapeSign::Form, const char*> shapeForms[] {
    { ShapeSign::Form::line, "line" },
    { ShapeSign::Form::arrow, "arrow" },
    { ShapeSign::Form::rectangle, "rectangle" },
    { ShapeSign::Form::ellipse, "ellipse" },
};
const juce::Identifier laneAttribute { "lane" };
const juce::Identifier startAttribute { "start" };
const juce::Identifier endAttribute { "end" };
const juce::Identifier heightShareAttribute { "heightShare" };
const juce::Identifier colourAttribute { "colour" };
const juce::Identifier sizePercentAttribute { "sizePercent" };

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

void writeSigns (juce::XmlElement& score, const std::vector<Sign>& signs)
{
    if (signs.empty())
        return;

    auto* container = score.createNewChildElement (signsTag);

    for (const auto& sign : signs)
    {
        const auto* text = std::get_if<TextSign> (&sign.appearance);
        auto* element = container->createNewChildElement (text != nullptr ? textSignTag : shapeSignTag);
        element->setAttribute (laneAttribute, juce::String (sign.laneIndex));
        element->setAttribute (startAttribute, layoutText::fromShare (sign.timing.startSeconds));
        if (sign.timing.endSeconds)
            element->setAttribute (endAttribute, layoutText::fromShare (*sign.timing.endSeconds));
        element->setAttribute (heightShareAttribute, layoutText::fromShare (sign.heightShare));
        element->setAttribute (colourAttribute, layoutText::fromColour (sign.colour));

        if (text != nullptr)
        {
            element->setAttribute (sizePercentAttribute, text->sizePercent);
            element->addTextElement (text->text);
        }
        else
        {
            const auto& shape = std::get<ShapeSign> (sign.appearance);
            for (const auto& [form, name] : shapeForms)
                if (shape.form == form)
                    element->setAttribute (formAttribute, name);

            element->setAttribute (strokePercentAttribute, shape.strokePercent);
            if (shape.isClosed())
                element->setAttribute (heightPercentAttribute, shape.heightPercent);
            else
                element->setAttribute (slopePercentAttribute, shape.risePercent);
            if (shape.form == ShapeSign::Form::arrow)
                element->setAttribute (arrowheadAttribute, shape.arrowhead == SignTiming::Endpoint::start ? "start" : "end");
        }
    }
}

int readSignPercent (const juce::XmlElement& element, const juce::Identifier& attribute, int fallback, int minimum, int maximum)
{
    const auto text = element.getStringAttribute (attribute).toStdString();
    const auto end = text.data() + text.size();
    int value = 0;
    const auto parsed = std::from_chars (text.data(), end, value);
    return parsed.ec == std::errc {} && parsed.ptr == end && value >= minimum && value <= maximum ? value : fallback;
}

std::optional<ShapeSign> readShapeSign (const juce::XmlElement& element)
{
    const auto formName = element.getStringAttribute (formAttribute);
    const auto form = std::find_if (std::begin (shapeForms), std::end (shapeForms),
                                    [&] (const auto& entry) { return formName == entry.second; });
    if (form == std::end (shapeForms))
        return std::nullopt;

    ShapeSign shape { form->first };
    shape.strokePercent = readSignPercent (element, strokePercentAttribute, shape.strokePercent,
                                           ShapeSign::minimumStrokePercent, ShapeSign::maximumStrokePercent);
    if (shape.isClosed())
        shape.heightPercent = readSignPercent (element, heightPercentAttribute, shape.heightPercent,
                                               ShapeSign::minimumHeightPercent, ShapeSign::maximumHeightPercent);
    else
        shape.risePercent = readSignPercent (element, slopePercentAttribute, shape.risePercent,
                                             -ShapeSign::maximumSlopePercent, ShapeSign::maximumSlopePercent);
    if (shape.form == ShapeSign::Form::arrow && element.getStringAttribute (arrowheadAttribute) == "start")
        shape.arrowhead = SignTiming::Endpoint::start;

    return shape;
}

std::optional<Sign> readSign (const juce::XmlElement& element, size_t numLanes, int version)
{
    const auto laneText = element.getStringAttribute (laneAttribute).toStdString();
    const auto laneEnd = laneText.data() + laneText.size();
    size_t lane = 0;
    const auto parsedLane = std::from_chars (laneText.data(), laneEnd, lane);
    const auto start = layoutText::toShare (element.getStringAttribute (startAttribute));
    const auto height = layoutText::toShare (element.getStringAttribute (heightShareAttribute));

    if (parsedLane.ec != std::errc {} || parsedLane.ptr != laneEnd || lane >= numLanes
        || ! start || ! std::isfinite (*start) || *start < 0.0
        || ! height || ! (*height >= 0.0 && *height <= 1.0))
        return std::nullopt;

    Sign sign;
    sign.laneIndex = lane;
    sign.timing.startSeconds = *start;
    if (version >= 3)
        if (const auto end = layoutText::toShare (element.getStringAttribute (endAttribute));
            end && std::isfinite (*end) && *end > *start)
            sign.timing.endSeconds = *end;

    sign.heightShare = *height;
    if (const auto colour = layoutText::toColour (element.getStringAttribute (colourAttribute)); colour && (*colour >> 24) == 0xff)
        sign.colour = *colour;

    if (element.hasTagName (textSignTag))
    {
        auto text = element.getAllSubText();
        if (text.trim().isEmpty())
            return std::nullopt;
        TextSign appearance { std::move (text) };
        const auto size = element.getIntAttribute (sizePercentAttribute, appearance.sizePercent);
        if (size >= TextSign::minimumSizePercent && size <= TextSign::maximumSizePercent)
            appearance.sizePercent = size;
        sign.appearance = std::move (appearance);
    }
    else if (version >= 4 && element.hasTagName (shapeSignTag))
    {
        const auto shape = readShapeSign (element);
        if (! shape)
            return std::nullopt;
        sign.appearance = *shape;
    }
    else
        return std::nullopt;

    return sign;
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
    auto version = 1;
    for (const auto& score : project.scores)
    {
        for (const auto& sign : score.content.signs)
        {
            if (std::holds_alternative<ShapeSign> (sign.appearance))
                version = 4;
            else
                version = std::max (version, sign.timing.endSeconds ? 3 : 2);
        }
    }
    root->setAttribute (formatVersionAttribute, version);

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
        element->addChildElement (layoutToXml (score.content.layout).release());
        writeSigns (*element, score.content.signs);
    }

    return root;
}

ProjectResult projectFromXml (const juce::XmlElement* xml, const juce::File& projectFile)
{
    if (xml == nullptr || ! xml->hasTagName (projectTag.toString()))
        return ProjectResult::refused ("\"" + projectFile.getFileName() + "\" is not a DiffuScore project file.");

    // Missing or unreadable, it can only be older than the versions that wrote it.
    const auto version = xml->getIntAttribute (formatVersionAttribute);
    if (version > projectFormatVersion)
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
                score.content.layout = layoutFromXml (*layout);

            if (const auto* signs = element->getChildByName (signsTag); version >= 2 && signs != nullptr)
                for (const auto* sign : signs->getChildIterator())
                    if (auto read = readSign (*sign, score.content.layout.getLanes().size(), version))
                        score.content.signs.push_back (std::move (*read));

            project.scores.push_back (std::move (score));
        }
    }

    return ProjectResult::opened (std::move (project));
}

Project withSourceAdded (const Project& project, const ProjectSource& source, const Layout& layout)
{
    auto added = project;
    added.sources.push_back (source);
    added.scores.push_back ({ juce::File::createFileWithoutCheckingPath (source.fileName).getFileNameWithoutExtension(), source.fileName, { layout } });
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

    return "It differs from the Source it replaces: " + differences.joinIntoString ("; ") + ".";
}

std::optional<juce::String> describeSignsBeyondSource (const Project& project, const juce::String& fileName)
{
    const auto* source = project.findSource (fileName);

    if (source == nullptr || source->format.getDurationSeconds() <= 0.0)
        return std::nullopt;

    const auto duration = source->format.getDurationSeconds();
    std::ptrdiff_t count = 0;

    for (const auto& score : project.scores)
        if (score.sourceFileName == fileName)
            count += std::count_if (score.content.signs.begin(), score.content.signs.end(), [duration] (const auto& sign) { return sign.timing.getEnd() > duration; });

    if (count == 0)
        return std::nullopt;

    return juce::String (count) + (count == 1 ? " Sign extends" : " Signs extend")
         + " beyond the end of this Source. The Sheet shows only what falls within it, but the Score keeps the original times:"
           " replace this Source with a longer one to see the rest.";
}
} // namespace diffuscore
