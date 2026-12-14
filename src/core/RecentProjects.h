#pragma once

#include <juce_core/juce_core.h>

namespace diffuscore
{
/** Folder paths in most-recently-used order. Missing folders are deliberately retained. */
class RecentProjects
{
public:
    static constexpr int limit = 10;

    void record (const juce::File& folder);
    void remove (const juce::File& folder);
    const juce::StringArray& paths() const noexcept { return folders; }

    juce::String toJson() const;
    static RecentProjects fromJson (const juce::String& json);

private:
    juce::StringArray folders;
};
} // namespace diffuscore
