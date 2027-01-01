#include "OpenProject.h"

#include "ProjectFolder.h"

#include <utility>

namespace diffuscore
{
OpenProject::OpenProject (Project asOnDisk)
    : current (std::move (asOnDisk)), onDisk (current), savedWithSource (current)
{
}

OpenProjectResult OpenProject::open (const juce::File& folderOrProjectFile)
{
    return fromResult (readProject (folderOrProjectFile));
}

OpenProjectResult OpenProject::create (const juce::File& folder)
{
    return fromResult (createProject (folder));
}

OpenProjectResult OpenProject::fromResult (ProjectResult result)
{
    if (! result.project.has_value())
        return { std::nullopt, std::move (result.refusal) };

    return { OpenProject (std::move (*result.project)), {} };
}

bool OpenProject::editScore (const ScoreContent& content)
{
    if (current.scores.empty() || current.scores.front().content == content)
        return false;

    past.push_back (std::exchange (current.scores.front().content, content));
    future.clear();
    return true;
}

bool OpenProject::undo()
{
    return step (past, future);
}

bool OpenProject::redo()
{
    return step (future, past);
}

bool OpenProject::step (std::vector<ScoreContent>& from, std::vector<ScoreContent>& to)
{
    if (from.empty())
        return false;

    // Only a Score's edits make entries, so there is one.
    to.push_back (std::exchange (current.scores.front().content, std::move (from.back())));
    from.pop_back();
    return true;
}

juce::Result OpenProject::save()
{
    const auto written = writeProject (current);

    if (written.wasOk())
        onDisk = savedWithSource = current;

    return written;
}

juce::Result OpenProject::addSource (const ProjectSource& source, const Layout& layout)
{
    current = withSourceAdded (current, source, layout);
    savedWithSource = withSourceAdded (savedWithSource, source, layout);
    return writeSourceChange();
}

juce::Result OpenProject::replaceSource (const juce::String& fileName, const ProjectSource& replacement)
{
    current = withSourceReplaced (current, fileName, replacement);
    savedWithSource = withSourceReplaced (savedWithSource, fileName, replacement);
    return writeSourceChange();
}

juce::Result OpenProject::writeSourceChange()
{
    const auto written = writeProject (savedWithSource);

    if (written.wasOk())
        onDisk = savedWithSource;

    return written;
}

void OpenProject::continueInCopy (const Project& copy)
{
    current = onDisk = savedWithSource = copy;
}
} // namespace diffuscore
