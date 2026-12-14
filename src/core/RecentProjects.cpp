#include "RecentProjects.h"

namespace diffuscore
{
void RecentProjects::record (const juce::File& folder)
{
    const auto path = folder.getFullPathName();
    folders.removeString (path);
    folders.insert (0, path);

    while (folders.size() > limit)
        folders.remove (folders.size() - 1);
}

void RecentProjects::remove (const juce::File& folder)
{
    folders.removeString (folder.getFullPathName());
}

juce::String RecentProjects::toJson() const
{
    juce::Array<juce::var> values;

    for (const auto& path : folders)
        values.add (path);

    return juce::JSON::toString (juce::var (values), true);
}

RecentProjects RecentProjects::fromJson (const juce::String& json)
{
    RecentProjects recent;
    const auto parsed = juce::JSON::parse (json);

    if (const auto* values = parsed.getArray())
        for (const auto& value : *values)
            if (value.isString() && juce::File::isAbsolutePath (value.toString()))
            {
                const auto path = value.toString();

                if (! recent.folders.contains (path) && recent.folders.size() < limit)
                    recent.folders.add (path);
            }

    return recent;
}
} // namespace diffuscore
