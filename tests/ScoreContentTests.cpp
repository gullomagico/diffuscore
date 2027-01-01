#include <catch2/catch_test_macros.hpp>

#include <ScoreContent.h>

using namespace diffuscore;

namespace
{
Sign makeSign (size_t laneIndex, const juce::String& text)
{
    return { laneIndex, { 1.0 }, 0.5, 0xffffffff, TextSign { text } };
}

/** Three different Lanes, with Signs in each, not in the order of their Lanes. */
ScoreContent makeContent()
{
    const auto layout = Layout::make ({ { 2, { LayerKind::waveform } }, { 2, { LayerKind::spectrogram } }, { 2, {} } });
    REQUIRE (layout.has_value());
    return { *layout, { makeSign (2, "bottom"), makeSign (0, "top"), makeSign (1, "middle"), makeSign (1, "middle too") } };
}
} // namespace

TEST_CASE ("Adding a Lane above another keeps every Sign in its own Lane", "[score]")
{
    const auto content = makeContent();
    const auto added = content.withLaneAdded (1, LanePosition::above, LayerKind::waveformLeft);

    REQUIRE (added.layout.getLanes().size() == 4);
    CHECK (added.layout.getLanes()[1].getKinds() == std::vector { LayerKind::waveformLeft });
    CHECK (added.signs == std::vector { makeSign (3, "bottom"), makeSign (0, "top"), makeSign (2, "middle"), makeSign (2, "middle too") });
}

TEST_CASE ("Adding a Lane below another keeps every Sign in its own Lane", "[score]")
{
    const auto content = makeContent();
    const auto added = content.withLaneAdded (1, LanePosition::below, std::nullopt);

    REQUIRE (added.layout.getLanes().size() == 4);
    CHECK (added.layout.getLanes()[2].layers.empty());
    CHECK (added.signs == std::vector { makeSign (3, "bottom"), makeSign (0, "top"), makeSign (1, "middle"), makeSign (1, "middle too") });
}

TEST_CASE ("Adding a Lane next to one that is not there leaves the Layout and the Signs unchanged", "[score]")
{
    const auto content = makeContent();

    CHECK (content.withLaneAdded (3, LanePosition::above, std::nullopt) == content);
    CHECK (content.withLaneAdded (3, LanePosition::below, std::nullopt) == content);
}

TEST_CASE ("Moving a Lane up or down takes its Signs with it, and the Signs of the Lane it swaps with", "[score]")
{
    const auto content = makeContent();
    const auto& lanes = content.layout.getLanes();

    const auto movedUp = content.withLaneMovedUp (1);
    CHECK (movedUp.layout.getLanes() == std::vector { lanes[1], lanes[0], lanes[2] });
    CHECK (movedUp.signs == std::vector { makeSign (2, "bottom"), makeSign (1, "top"), makeSign (0, "middle"), makeSign (0, "middle too") });

    const auto movedDown = content.withLaneMovedDown (1);
    CHECK (movedDown.layout.getLanes() == std::vector { lanes[0], lanes[2], lanes[1] });
    CHECK (movedDown.signs == std::vector { makeSign (1, "bottom"), makeSign (0, "top"), makeSign (2, "middle"), makeSign (2, "middle too") });
}

TEST_CASE ("Moving a Lane past an identical one still swaps their Signs", "[score]")
{
    const auto layout = Layout::make ({ { 1, { LayerKind::waveform } }, { 1, { LayerKind::waveform } } });
    REQUIRE (layout.has_value());
    const ScoreContent content { *layout, { makeSign (0, "first"), makeSign (1, "second") } };
    const ScoreContent swapped { *layout, { makeSign (1, "first"), makeSign (0, "second") } };

    CHECK (content.withLaneMovedUp (1) == swapped);
    CHECK (content.withLaneMovedDown (0) == swapped);
}

TEST_CASE ("A Lane that cannot move leaves the Layout and the Signs unchanged", "[score]")
{
    const auto content = makeContent();

    CHECK (content.withLaneMovedUp (0) == content);
    CHECK (content.withLaneMovedUp (3) == content);
    CHECK (content.withLaneMovedDown (2) == content);
    CHECK (content.withLaneMovedDown (3) == content);
}

TEST_CASE ("Removing a Lane removes its Signs, and keeps every other Sign in its own Lane", "[score]")
{
    const auto content = makeContent();
    const auto& lanes = content.layout.getLanes();
    const auto removed = content.withLaneRemoved (1);

    REQUIRE (removed.layout.getLanes().size() == 2);
    CHECK (removed.layout.getLanes()[0].layers == lanes[0].layers);
    CHECK (removed.layout.getLanes()[1].layers == lanes[2].layers);
    CHECK (removed.signs == std::vector { makeSign (1, "bottom"), makeSign (0, "top") });
}

TEST_CASE ("A Lane that cannot be removed keeps its Signs", "[score]")
{
    const auto content = makeContent();
    CHECK (content.withLaneRemoved (3) == content);

    const auto onlyLane = Layout::make ({ { 1, { LayerKind::waveform } } });
    REQUIRE (onlyLane.has_value());
    const ScoreContent single { *onlyLane, { makeSign (0, "kept") } };
    CHECK (single.withLaneRemoved (0) == single);

    const auto onlyLaneWithLayers = Layout::make ({ { 1, { LayerKind::waveform } }, { 1, {} } });
    REQUIRE (onlyLaneWithLayers.has_value());
    const ScoreContent withBlankLane { *onlyLaneWithLayers, { makeSign (0, "kept"), makeSign (1, "kept too") } };
    CHECK (withBlankLane.withLaneRemoved (0) == withBlankLane);
}

TEST_CASE ("The Signs of a Lane are counted apart from those of the other Lanes", "[score]")
{
    const auto content = makeContent();

    CHECK (content.countSignsInLane (0) == 1);
    CHECK (content.countSignsInLane (1) == 2);
    CHECK (content.countSignsInLane (3) == 0);
}

TEST_CASE ("A Sign is added in front of the others", "[score]")
{
    const auto content = makeContent();
    const auto added = content.withSignAdded (makeSign (0, "new"));

    CHECK (added.layout == content.layout);
    CHECK (added.signs == std::vector { makeSign (2, "bottom"), makeSign (0, "top"), makeSign (1, "middle"), makeSign (1, "middle too"), makeSign (0, "new") });
}

TEST_CASE ("A Sign is replaced at its place in the order", "[score]")
{
    const auto content = makeContent();
    const auto replaced = content.withSignReplaced (1, makeSign (2, "new"));

    CHECK (replaced.layout == content.layout);
    CHECK (replaced.signs == std::vector { makeSign (2, "bottom"), makeSign (2, "new"), makeSign (1, "middle"), makeSign (1, "middle too") });
}

TEST_CASE ("Removing a Sign keeps the others in order", "[score]")
{
    const auto content = makeContent();
    const auto removed = content.withSignRemoved (1);

    CHECK (removed.layout == content.layout);
    CHECK (removed.signs == std::vector { makeSign (2, "bottom"), makeSign (1, "middle"), makeSign (1, "middle too") });
}

TEST_CASE ("Bringing a Sign to the front keeps the others in order", "[score]")
{
    const auto content = makeContent();
    const auto reordered = content.withSignBroughtToFront (1);

    CHECK (reordered.layout == content.layout);
    CHECK (reordered.signs == std::vector { makeSign (2, "bottom"), makeSign (1, "middle"), makeSign (1, "middle too"), makeSign (0, "top") });
    CHECK (content.withSignBroughtToFront (3) == content);
}

TEST_CASE ("Sending a Sign to the back keeps the others in order", "[score]")
{
    const auto content = makeContent();
    const auto reordered = content.withSignSentToBack (2);

    CHECK (reordered.layout == content.layout);
    CHECK (reordered.signs == std::vector { makeSign (1, "middle"), makeSign (2, "bottom"), makeSign (0, "top"), makeSign (1, "middle too") });
    CHECK (content.withSignSentToBack (0) == content);
}

TEST_CASE ("Editing a Sign that is not there changes nothing", "[score]")
{
    const auto content = makeContent();

    CHECK (content.withSignReplaced (4, makeSign (0, "new")) == content);
    CHECK (content.withSignRemoved (4) == content);
    CHECK (content.withSignBroughtToFront (4) == content);
    CHECK (content.withSignSentToBack (4) == content);
}
