#include <catch2/catch_test_macros.hpp>

#include <RecentProjects.h>

using namespace diffuscore;

namespace
{
juce::File folder (int number)
{
    return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("recent-" + juce::String (number));
}
} // namespace

TEST_CASE ("Recording a Project moves it to the top without duplicates and keeps the newest ten", "[recent-projects]")
{
    RecentProjects recent;

    for (int i = 0; i < 12; ++i)
        recent.record (folder (i));

    REQUIRE (recent.paths().size() == 10);
    CHECK (recent.paths()[0] == folder (11).getFullPathName());
    CHECK (recent.paths()[9] == folder (2).getFullPathName());

    recent.record (folder (5));
    REQUIRE (recent.paths().size() == 10);
    CHECK (recent.paths()[0] == folder (5).getFullPathName());
    CHECK (recent.paths()[1] == folder (11).getFullPathName());
}

TEST_CASE ("Recent Projects round trip through app settings without losing missing entries or removals", "[recent-projects]")
{
    RecentProjects recent;
    recent.record (folder (1)); // folders need not exist to be retained
    recent.record (folder (2));
    recent.remove (folder (2));

    const auto restored = RecentProjects::fromJson (recent.toJson());
    REQUIRE (restored.paths().size() == 1);
    CHECK (restored.paths()[0] == folder (1).getFullPathName());
}
