#include <catch2/catch_test_macros.hpp>

#include <Layout.h>

using namespace diffuscore;

TEST_CASE ("The default Layout: a Waveform Lane above a Spectrogram Lane, at 1:3", "[layout]")
{
    const auto& lanes = Layout::getDefault().getLanes();

    REQUIRE (lanes.size() == 2);
    CHECK (lanes[0].heightShare == 1);
    CHECK (lanes[0].layers == std::vector { LayerKind::waveform });
    CHECK (lanes[1].heightShare == 3);
    CHECK (lanes[1].layers == std::vector { LayerKind::spectrogram });
}

TEST_CASE ("A valid arrangement of Lanes makes a Layout with exactly those Lanes", "[layout]")
{
    const std::vector<LaneLayout> lanes {
        { 2, { LayerKind::waveformLeft, LayerKind::waveformRight } },
        { 1, { LayerKind::spectrogram } },
        { 5, { LayerKind::spectrogram, LayerKind::waveform } },
    };

    const auto layout = Layout::make (lanes);

    REQUIRE (layout.has_value());
    CHECK (layout->getLanes() == lanes);
    CHECK (*layout != Layout::getDefault());
    CHECK (Layout::make (Layout::getDefault().getLanes()) == Layout::getDefault());
}

TEST_CASE ("An arrangement that breaks a rule of every Layout makes no Layout", "[layout]")
{
    SECTION ("No Lanes")
    {
        CHECK_FALSE (Layout::make ({}).has_value());
    }

    SECTION ("A Lane with no Layers")
    {
        CHECK_FALSE (Layout::make ({ { 1, { LayerKind::waveform } }, { 1, {} } }).has_value());
    }

    SECTION ("The same Layer twice in one Lane")
    {
        CHECK_FALSE (Layout::make ({ { 1, { LayerKind::waveformLeft, LayerKind::waveformLeft } } }).has_value());
        CHECK_FALSE (Layout::make ({ { 1, { LayerKind::spectrogram, LayerKind::waveform, LayerKind::spectrogram } } }).has_value());
    }

    SECTION ("The Spectrogram drawn over another Layer in its Lane, so not the bottom Layer")
    {
        CHECK_FALSE (Layout::make ({ { 1, { LayerKind::waveform, LayerKind::spectrogram } } }).has_value());
        CHECK_FALSE (Layout::make ({ { 1, { LayerKind::waveformLeft, LayerKind::spectrogram, LayerKind::waveformRight } } }).has_value());
    }

    SECTION ("A height share that is not positive")
    {
        CHECK_FALSE (Layout::make ({ { 0, { LayerKind::waveform } } }).has_value());
        CHECK_FALSE (Layout::make ({ { 1, { LayerKind::waveform } }, { -3, { LayerKind::spectrogram } } }).has_value());
    }
}

TEST_CASE ("The same Layer may appear in several Lanes", "[layout]")
{
    CHECK (Layout::make ({ { 1, { LayerKind::spectrogram } }, { 1, { LayerKind::spectrogram } } }).has_value());
}

TEST_CASE ("The Lanes share the height by their height shares, filling it exactly", "[layout]")
{
    CHECK (Layout::getDefault().getLaneHeights (400) == std::vector { 100, 300 });

    const auto thirds = Layout::make ({ { 1, { LayerKind::waveform } }, { 1, { LayerKind::waveform } }, { 1, { LayerKind::waveform } } });
    REQUIRE (thirds.has_value());
    CHECK (thirds->getLaneHeights (100) == std::vector { 33, 33, 34 });
    CHECK (thirds->getLaneHeights (0) == std::vector { 0, 0, 0 });
}

namespace
{
Layout threeLanes (int top, int middle, int bottom)
{
    return *Layout::make ({ { top, { LayerKind::waveform } }, { middle, { LayerKind::spectrogram } }, { bottom, { LayerKind::waveformLeft } } });
}
} // namespace

TEST_CASE ("Dragging a divider moves height between the two Lanes beside it, and no others", "[layout]")
{
    const auto layout = threeLanes (1, 1, 2); // 100, 100, 200 in 400

    CHECK (layout.withDividerDragged (400, 0, 30, 32).getLaneHeights (400) == std::vector { 130, 70, 200 });
    CHECK (layout.withDividerDragged (400, 0, -30, 32).getLaneHeights (400) == std::vector { 70, 130, 200 });
    CHECK (layout.withDividerDragged (400, 1, 50, 32).getLaneHeights (400) == std::vector { 100, 150, 150 });
    CHECK (layout.withDividerDragged (400, 1, -45, 32).getLaneHeights (400) == std::vector { 100, 55, 245 });
}

TEST_CASE ("Dragging a divider stops where either Lane beside it would be shorter than the minimum height", "[layout]")
{
    const auto layout = threeLanes (1, 1, 2); // 100, 100, 200 in 400

    CHECK (layout.withDividerDragged (400, 0, 90, 32).getLaneHeights (400) == std::vector { 168, 32, 200 });
    CHECK (layout.withDividerDragged (400, 0, -1000, 32).getLaneHeights (400) == std::vector { 32, 168, 200 });
    CHECK (layout.withDividerDragged (400, 1, 1000, 32).getLaneHeights (400) == std::vector { 100, 268, 32 });
}

TEST_CASE ("The heights a drag leaves are proportions, so they scale with the window", "[layout]")
{
    const auto dragged = threeLanes (1, 1, 2).withDividerDragged (400, 0, 30, 32);

    CHECK (dragged.getLaneHeights (800) == std::vector { 260, 140, 400 });
    CHECK (dragged.getLaneHeights (40) == std::vector { 13, 7, 20 });
}

TEST_CASE ("In a window too small for every Lane to have the minimum height, no Lane shrinks further", "[layout]")
{
    const auto layout = threeLanes (1, 1, 2); // 10, 10, 20 in 40

    CHECK (layout.withDividerDragged (40, 0, 5, 32) == layout);
    CHECK (layout.withDividerDragged (40, 1, -5, 32) == layout);
    CHECK (layout.withDividerDragged (2, 0, 1, 32) == layout); // 0, 0, 2: no Lane is left without a share

    SECTION ("A Lane below the minimum may still grow, but no Lane is left without a share")
    {
        const auto tiny = *Layout::make ({ { 1, { LayerKind::waveform } }, { 1000, { LayerKind::spectrogram } }, { 1000, { LayerKind::waveformLeft } } });
        const auto dragged = tiny.withDividerDragged (100, 1, 10, 32); // 0, 50, 50 in 100

        CHECK (dragged.getLaneHeights (100) == std::vector { 0, 60, 40 });
        CHECK (Layout::make (dragged.getLanes()) == dragged);
    }
}

TEST_CASE ("Dragging a divider that is not there leaves the Layout unchanged", "[layout]")
{
    const auto layout = threeLanes (1, 1, 2);

    CHECK (layout.withDividerDragged (400, 2, 10, 32) == layout);
    CHECK (Layout::getDefault().withDividerDragged (400, 1, 10, 32) == Layout::getDefault());
}
