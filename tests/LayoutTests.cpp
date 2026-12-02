#include <catch2/catch_test_macros.hpp>

#include <Layout.h>

#include <limits>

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

Layout layoutOf (std::vector<LaneLayout> lanes)
{
    return *Layout::make (std::move (lanes));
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

TEST_CASE ("Adding a Lane next to another puts it above or below with the chosen Layer, at half that Lane's height", "[layout]")
{
    const auto layout = threeLanes (1, 1, 2); // 100, 100, 200 in 400

    const auto below = layout.withLaneAdded (2, LanePosition::below, LayerKind::spectrogram);
    REQUIRE (below.getLanes().size() == 4);
    CHECK (below.getLanes()[3].layers == std::vector { LayerKind::spectrogram });
    CHECK (below.getLanes()[2].layers == std::vector { LayerKind::waveformLeft });
    CHECK (below.getLaneHeights (400) == std::vector { 100, 100, 100, 100 });
}

TEST_CASE ("Adding a Lane above another puts it on top of that Lane", "[layout]")
{
    const auto above = threeLanes (1, 1, 2).withLaneAdded (1, LanePosition::above, LayerKind::waveformRight);

    REQUIRE (above.getLanes().size() == 4);
    CHECK (above.getLanes()[1].layers == std::vector { LayerKind::waveformRight });
    CHECK (above.getLanes()[2].layers == std::vector { LayerKind::spectrogram });
    CHECK (above.getLaneHeights (400) == std::vector { 100, 50, 50, 200 });
}

TEST_CASE ("A Lane with an odd or the smallest height share still splits into exact halves", "[layout]")
{
    const auto belowSpectrogram = Layout::getDefault().withLaneAdded (1, LanePosition::below, LayerKind::waveform);
    CHECK (belowSpectrogram.getLaneHeights (800) == std::vector { 200, 300, 300 });

    const auto aboveWaveform = Layout::getDefault().withLaneAdded (0, LanePosition::above, LayerKind::spectrogram);
    CHECK (aboveWaveform.getLaneHeights (800) == std::vector { 100, 100, 600 });
    CHECK (Layout::make (aboveWaveform.getLanes()) == aboveWaveform);
}

TEST_CASE ("Moving a Lane up or down swaps it with its neighbour, each keeping its own height and Layers", "[layout]")
{
    const auto layout = threeLanes (1, 1, 2);

    CHECK (layout.withLaneMovedUp (2) == layoutOf ({ layout.getLanes()[0], layout.getLanes()[2], layout.getLanes()[1] }));
    CHECK (layout.withLaneMovedDown (0) == layoutOf ({ layout.getLanes()[1], layout.getLanes()[0], layout.getLanes()[2] }));
    CHECK (layout.withLaneMovedDown (0).getLaneHeights (400) == std::vector { 100, 100, 200 });
    CHECK (layout.withLaneMovedUp (2).getLaneHeights (400) == std::vector { 100, 200, 100 });
}

TEST_CASE ("The top Lane cannot move up, nor the bottom Lane down", "[layout]")
{
    const auto layout = threeLanes (1, 1, 2);

    CHECK (layout.withLaneMovedUp (0) == layout);
    CHECK (layout.withLaneMovedDown (2) == layout);
    CHECK (layout.withLaneMovedUp (3) == layout);
    CHECK (layout.withLaneMovedDown (3) == layout);
}

TEST_CASE ("Removing a Lane leaves the others in order, sharing its height by their own shares", "[layout]")
{
    const auto removed = threeLanes (1, 1, 2).withLaneRemoved (1);

    REQUIRE (removed.getLanes().size() == 2);
    CHECK (removed.getLanes()[0].layers == std::vector { LayerKind::waveform });
    CHECK (removed.getLanes()[1].layers == std::vector { LayerKind::waveformLeft });
    CHECK (removed.getLaneHeights (300) == std::vector { 100, 200 });
}

TEST_CASE ("The only Lane cannot be removed", "[layout]")
{
    const auto one = *Layout::make ({ { 1, { LayerKind::spectrogram } } });

    CHECK (one.withLaneRemoved (0) == one);
    CHECK (Layout::getDefault().withLaneRemoved (1).withLaneRemoved (0).getLanes().size() == 1);
    CHECK (Layout::getDefault().withLaneRemoved (2) == Layout::getDefault());
}

TEST_CASE ("Adding a Lane next to one that is not there leaves the Layout unchanged", "[layout]")
{
    CHECK (Layout::getDefault().withLaneAdded (2, LanePosition::above, LayerKind::waveform) == Layout::getDefault());
}

TEST_CASE ("Shares too large to double split into halves one share apart", "[layout]")
{
    const auto huge = layoutOf ({ { std::numeric_limits<int>::max(), { LayerKind::waveform } }, { 2, { LayerKind::spectrogram } } });
    const auto added = huge.withLaneAdded (0, LanePosition::below, LayerKind::spectrogram);

    REQUIRE (added.getLanes().size() == 3);
    CHECK (added.getLanes()[0].heightShare == std::numeric_limits<int>::max() / 2 + 1);
    CHECK (added.getLanes()[1].heightShare == std::numeric_limits<int>::max() / 2);
    CHECK (added.getLanes()[2].heightShare == 2);
}

TEST_CASE ("Waveform L and Waveform R each show one Channel; the Waveform and the Spectrogram show no single one", "[layout]")
{
    CHECK (getSingleChannel (LayerKind::waveformLeft, 2) == 0);
    CHECK (getSingleChannel (LayerKind::waveformRight, 2) == 1);
    CHECK_FALSE (getSingleChannel (LayerKind::waveform, 2).has_value());
    CHECK_FALSE (getSingleChannel (LayerKind::spectrogram, 2).has_value());
}

TEST_CASE ("On a mono Source, Waveform L and Waveform R both show the Mono Channel", "[layout]")
{
    CHECK (getSingleChannel (LayerKind::waveformLeft, 1) == 0);
    CHECK (getSingleChannel (LayerKind::waveformRight, 1) == 0);
    CHECK_FALSE (getSingleChannel (LayerKind::waveform, 1).has_value());
}

TEST_CASE ("Adding a Waveform Layer to a Lane draws it on top of the Lane's Layers", "[layout]")
{
    const auto layout = Layout::make ({ { 1, { LayerKind::waveform } }, { 3, { LayerKind::spectrogram, LayerKind::waveformLeft } } });
    REQUIRE (layout.has_value());

    const auto added = layout->withLayerAdded (1, LayerKind::waveformRight);

    REQUIRE (added.getLanes().size() == 2);
    CHECK (added.getLanes()[0] == layout->getLanes()[0]);
    CHECK (added.getLanes()[1].heightShare == 3);
    CHECK (added.getLanes()[1].layers == std::vector { LayerKind::spectrogram, LayerKind::waveformLeft, LayerKind::waveformRight });
}

TEST_CASE ("Adding the Spectrogram to a Lane puts it underneath the Lane's other Layers", "[layout]")
{
    const auto layout = Layout::make ({ { 1, { LayerKind::waveformLeft, LayerKind::waveformRight } } });
    REQUIRE (layout.has_value());

    CHECK (layout->withLayerAdded (0, LayerKind::spectrogram).getLanes()[0].layers
           == std::vector { LayerKind::spectrogram, LayerKind::waveformLeft, LayerKind::waveformRight });
}

TEST_CASE ("Adding a Layer a Lane already has, or to a Lane that is not there, leaves the Layout unchanged", "[layout]")
{
    const auto layout = Layout::make ({ { 1, { LayerKind::spectrogram, LayerKind::waveform } } });
    REQUIRE (layout.has_value());

    CHECK (layout->withLayerAdded (0, LayerKind::waveform) == *layout);
    CHECK (layout->withLayerAdded (0, LayerKind::spectrogram) == *layout);
    CHECK (layout->withLayerAdded (1, LayerKind::waveformLeft) == *layout);
}

TEST_CASE ("Removing a Layer from a Lane leaves its other Layers in order", "[layout]")
{
    const auto layout = Layout::make ({ { 1, { LayerKind::waveform } },
                                        { 3, { LayerKind::spectrogram, LayerKind::waveformLeft, LayerKind::waveformRight } } });
    REQUIRE (layout.has_value());

    const auto withoutLeft = layout->withLayerRemoved (1, LayerKind::waveformLeft);
    CHECK (withoutLeft.getLanes()[0] == layout->getLanes()[0]);
    CHECK (withoutLeft.getLanes()[1].heightShare == 3);
    CHECK (withoutLeft.getLanes()[1].layers == std::vector { LayerKind::spectrogram, LayerKind::waveformRight });

    CHECK (layout->withLayerRemoved (1, LayerKind::spectrogram).getLanes()[1].layers
           == std::vector { LayerKind::waveformLeft, LayerKind::waveformRight });
}

TEST_CASE ("A Lane's only Layer cannot be removed", "[layout]")
{
    const auto layout = Layout::make ({ { 1, { LayerKind::waveform } }, { 1, { LayerKind::spectrogram, LayerKind::waveform } } });
    REQUIRE (layout.has_value());

    CHECK (layout->withLayerRemoved (0, LayerKind::waveform) == *layout);

    const auto onlySpectrogram = layout->withLayerRemoved (1, LayerKind::waveform);
    CHECK (onlySpectrogram.getLanes()[1].layers == std::vector { LayerKind::spectrogram });
    CHECK (onlySpectrogram.withLayerRemoved (1, LayerKind::spectrogram) == onlySpectrogram);
}

TEST_CASE ("Removing a Layer a Lane does not have, or from a Lane that is not there, leaves the Layout unchanged", "[layout]")
{
    const auto layout = Layout::make ({ { 1, { LayerKind::spectrogram, LayerKind::waveform } } });
    REQUIRE (layout.has_value());

    CHECK (layout->withLayerRemoved (0, LayerKind::waveformLeft) == *layout);
    CHECK (layout->withLayerRemoved (1, LayerKind::waveform) == *layout);
}
