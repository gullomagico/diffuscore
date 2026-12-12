#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <Layout.h>

#include <cmath>
#include <cstdint>
#include <limits>

using namespace diffuscore;
using Catch::Matchers::WithinAbs;

TEST_CASE ("The default Layout: a Waveform Lane above a Spectrogram Lane, at 1:3", "[layout]")
{
    const auto& lanes = Layout::getDefault().getLanes();

    REQUIRE (lanes.size() == 2);
    CHECK (lanes[0].heightShare == 1);
    CHECK (lanes[0].getKinds() == std::vector { LayerKind::waveform });
    CHECK (lanes[1].heightShare == 3);
    CHECK (lanes[1].getKinds() == std::vector { LayerKind::spectrogram });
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

TEST_CASE ("A Lane may hold no Layers, as long as another Lane has one", "[layout]")
{
    const std::vector<LaneLayout> lanes { { 1, {} }, { 3, { LayerKind::spectrogram } }, { 2, {} } };

    const auto layout = Layout::make (lanes);

    REQUIRE (layout.has_value());
    CHECK (layout->getLanes() == lanes);
}

TEST_CASE ("An arrangement that breaks a rule of every Layout makes no Layout", "[layout]")
{
    SECTION ("No Lanes")
    {
        CHECK_FALSE (Layout::make ({}).has_value());
    }

    SECTION ("No Layer in any Lane")
    {
        CHECK_FALSE (Layout::make ({ { 1, {} } }).has_value());
        CHECK_FALSE (Layout::make ({ { 1, {} }, { 3, {} } }).has_value());
    }

    SECTION ("The same Layer twice in one Lane")
    {
        CHECK_FALSE (Layout::make ({ { 1, { LayerKind::waveformLeft, LayerKind::waveformLeft } } }).has_value());
        CHECK_FALSE (Layout::make ({ { 1, { LayerKind::spectrogram, LayerKind::waveform, LayerKind::spectrogram } } }).has_value());
    }

    SECTION ("A Layer reaching outside its Lane")
    {
        CHECK_FALSE (Layout::make ({ { 1, { { LayerKind::waveform, -0.1, 0.5 } } } }).has_value());
        CHECK_FALSE (Layout::make ({ { 1, { { LayerKind::waveform, 0.6, 0.5 } } } }).has_value());
        CHECK_FALSE (Layout::make ({ { 1, { { LayerKind::waveform, 0.0, 1.5 } } } }).has_value());
        CHECK_FALSE (Layout::make ({ { 1, { { LayerKind::waveform, std::nan (""), 0.5 } } } }).has_value());
        CHECK_FALSE (Layout::make ({ { 1, { { LayerKind::waveform, 0.0, std::numeric_limits<double>::infinity() } } } }).has_value());
    }

    SECTION ("A Layer whose height is not positive")
    {
        CHECK_FALSE (Layout::make ({ { 1, { { LayerKind::waveform, 0.5, 0.0 } } } }).has_value());
        CHECK_FALSE (Layout::make ({ { 1, { { LayerKind::waveform, 0.5, -0.2 } } } }).has_value());
    }

    SECTION ("A Layer whose opacity is outside 0 to 1")
    {
        for (const auto opacity : { -0.1, 1.5, std::nan ("") })
        {
            LayerLayout layer { LayerKind::spectrogram };
            layer.opacity = opacity;
            CHECK_FALSE (Layout::make ({ { 1, { layer } } }).has_value());
        }
    }

    SECTION ("A Layer with more or fewer colours than its kind has")
    {
        LayerLayout waveform { LayerKind::waveform };
        waveform.colours.pop_back();
        LayerLayout waveformLeft { LayerKind::waveformLeft };
        waveformLeft.colours.push_back (0xff000000);
        LayerLayout spectrogram { LayerKind::spectrogram };
        spectrogram.colours.push_back (0xff000000);

        CHECK_FALSE (Layout::make ({ { 1, { waveform } } }).has_value());
        CHECK_FALSE (Layout::make ({ { 1, { waveformLeft } } }).has_value());
        CHECK_FALSE (Layout::make ({ { 1, { spectrogram } } }).has_value());
    }

    SECTION ("A Layer with a colour that is not opaque")
    {
        LayerLayout waveform { LayerKind::waveform };
        waveform.colours[1] = 0x80f0a35e;
        CHECK_FALSE (Layout::make ({ { 1, { waveform } } }).has_value());
    }

    SECTION ("A height share that is not positive")
    {
        CHECK_FALSE (Layout::make ({ { 0, { LayerKind::waveform } } }).has_value());
        CHECK_FALSE (Layout::make ({ { 1, { LayerKind::waveform } }, { -3, { LayerKind::spectrogram } } }).has_value());
    }
}

TEST_CASE ("A Lane's Layers may be in any order, each at its own place inside the Lane", "[layout]")
{
    const std::vector<LaneLayout> lanes {
        { 1, { LayerKind::waveform, LayerKind::spectrogram } },
        { 2, { { LayerKind::spectrogram, 0.25, 0.75 }, { LayerKind::waveformLeft, 0.0, 0.25 }, { LayerKind::waveformRight, 0.1, 0.2 } } },
    };

    const auto layout = Layout::make (lanes);

    REQUIRE (layout.has_value());
    CHECK (layout->getLanes() == lanes);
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
    CHECK (below.getLanes()[3].getKinds() == std::vector { LayerKind::spectrogram });
    CHECK (below.getLanes()[2].getKinds() == std::vector { LayerKind::waveformLeft });
    CHECK (below.getLaneHeights (400) == std::vector { 100, 100, 100, 100 });
}

TEST_CASE ("Adding a Lane above another puts it on top of that Lane", "[layout]")
{
    const auto above = threeLanes (1, 1, 2).withLaneAdded (1, LanePosition::above, LayerKind::waveformRight);

    REQUIRE (above.getLanes().size() == 4);
    CHECK (above.getLanes()[1].getKinds() == std::vector { LayerKind::waveformRight });
    CHECK (above.getLanes()[2].getKinds() == std::vector { LayerKind::spectrogram });
    CHECK (above.getLaneHeights (400) == std::vector { 100, 50, 50, 200 });
}

TEST_CASE ("Adding a Lane with no Layer adds an empty Lane, at half its neighbour's height", "[layout]")
{
    const auto below = threeLanes (1, 1, 2).withLaneAdded (2, LanePosition::below, std::nullopt);

    REQUIRE (below.getLanes().size() == 4);
    CHECK (below.getLanes()[3].layers.empty());
    CHECK (below.getLanes()[2].getKinds() == std::vector { LayerKind::waveformLeft });
    CHECK (below.getLaneHeights (400) == std::vector { 100, 100, 100, 100 });
    CHECK (Layout::make (below.getLanes()) == below);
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
    CHECK (removed.getLanes()[0].getKinds() == std::vector { LayerKind::waveform });
    CHECK (removed.getLanes()[1].getKinds() == std::vector { LayerKind::waveformLeft });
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

TEST_CASE ("The only Lane with Layers cannot be removed, leaving only empty Lanes", "[layout]")
{
    const auto layout = *Layout::make ({ { 1, {} }, { 3, { LayerKind::spectrogram } }, { 2, {} } });

    CHECK (layout.withLaneRemoved (1) == layout);
    CHECK (layout.withLaneRemoved (0).getLanes() == std::vector<LaneLayout> { { 3, { LayerKind::spectrogram } }, { 2, {} } });
}

TEST_CASE ("Adding a Layer to a Lane draws it on top of the Lane's Layers, at the Lane's full height", "[layout]")
{
    const auto layout = Layout::make ({ { 1, { LayerKind::waveform } }, { 3, { LayerKind::spectrogram, { LayerKind::waveformLeft, 0.0, 0.25 } } } });
    REQUIRE (layout.has_value());

    const auto added = layout->withLayerAdded (1, LayerKind::waveformRight);

    REQUIRE (added.getLanes().size() == 2);
    CHECK (added.getLanes()[0] == layout->getLanes()[0]);
    CHECK (added.getLanes()[1].heightShare == 3);
    CHECK (added.getLanes()[1].layers
           == std::vector<LayerLayout> { LayerKind::spectrogram, { LayerKind::waveformLeft, 0.0, 0.25 }, { LayerKind::waveformRight, 0.0, 1.0 } });
}

TEST_CASE ("The Spectrogram added to a Waveform Lane goes on top too", "[layout]")
{
    const auto layout = Layout::make ({ { 1, { LayerKind::waveformLeft, LayerKind::waveformRight } } });
    REQUIRE (layout.has_value());

    CHECK (layout->withLayerAdded (0, LayerKind::spectrogram).getLanes()[0].getKinds()
           == std::vector { LayerKind::waveformLeft, LayerKind::waveformRight, LayerKind::spectrogram });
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
    CHECK (withoutLeft.getLanes()[1].getKinds() == std::vector { LayerKind::spectrogram, LayerKind::waveformRight });

    CHECK (layout->withLayerRemoved (1, LayerKind::spectrogram).getLanes()[1].getKinds()
           == std::vector { LayerKind::waveformLeft, LayerKind::waveformRight });
}

TEST_CASE ("Removing a Lane's only Layer leaves the Lane empty, at its height", "[layout]")
{
    const auto layout = Layout::make ({ { 1, { LayerKind::waveform } }, { 3, { LayerKind::spectrogram, LayerKind::waveform } } });
    REQUIRE (layout.has_value());

    const auto removed = layout->withLayerRemoved (0, LayerKind::waveform);

    REQUIRE (removed.getLanes().size() == 2);
    CHECK (removed.getLanes()[0] == LaneLayout { 1, {} });
    CHECK (removed.getLanes()[1] == layout->getLanes()[1]);
    CHECK (removed.getLaneHeights (400) == std::vector { 100, 300 });
}

TEST_CASE ("The last Layer of the whole Layout cannot be removed", "[layout]")
{
    const auto layout = Layout::make ({ { 1, {} }, { 1, { LayerKind::spectrogram, LayerKind::waveform } } });
    REQUIRE (layout.has_value());

    const auto onlySpectrogram = layout->withLayerRemoved (1, LayerKind::waveform);
    CHECK (onlySpectrogram.getLanes()[1].getKinds() == std::vector { LayerKind::spectrogram });
    CHECK (onlySpectrogram.withLayerRemoved (1, LayerKind::spectrogram) == onlySpectrogram);

    const auto one = *Layout::make ({ { 1, { LayerKind::waveformLeft } } });
    CHECK (one.withLayerRemoved (0, LayerKind::waveformLeft) == one);
}

TEST_CASE ("Removing a Layer a Lane does not have, or from a Lane that is not there, leaves the Layout unchanged", "[layout]")
{
    const auto layout = Layout::make ({ { 1, { LayerKind::spectrogram, LayerKind::waveform } } });
    REQUIRE (layout.has_value());

    CHECK (layout->withLayerRemoved (0, LayerKind::waveformLeft) == *layout);
    CHECK (layout->withLayerRemoved (1, LayerKind::waveform) == *layout);
}

TEST_CASE ("A Layer covers the rows of its place in its Lane, scaling with the Lane's height", "[layout]")
{
    CHECK (LayerLayout { LayerKind::waveform }.getPixelSpan (400) == PixelSpan { 0, 400 });
    CHECK (LayerLayout (LayerKind::waveform, 0.25, 0.5).getPixelSpan (400) == PixelSpan { 100, 200 });
    CHECK (LayerLayout (LayerKind::waveform, 0.25, 0.5).getPixelSpan (800) == PixelSpan { 200, 400 });
    CHECK (LayerLayout (LayerKind::waveform, 0.25, 0.5).getPixelSpan (0) == PixelSpan { 0, 0 });

    // Its edges round to the nearest row, so Layers that meet in shares meet in rows.
    CHECK (LayerLayout (LayerKind::waveform, 0.0, 1.0 / 3.0).getPixelSpan (100) == PixelSpan { 0, 33 });
    CHECK (LayerLayout (LayerKind::waveform, 1.0 / 3.0, 1.0 / 3.0).getPixelSpan (100) == PixelSpan { 33, 34 });
    CHECK (LayerLayout (LayerKind::waveform, 2.0 / 3.0, 1.0 / 3.0).getPixelSpan (100) == PixelSpan { 67, 33 });
}

namespace
{
/** A full-height Spectrogram under a Waveform across the top quarter, in one Lane, below a Waveform Lane. */
Layout smallWaveformOverSpectrogram()
{
    return layoutOf ({ { 1, { LayerKind::waveform } }, { 3, { LayerKind::spectrogram, { LayerKind::waveform, 0.0, 0.25 } } } });
}

PixelSpan spanOf (const Layout& layout, size_t laneIndex, size_t layerIndex, int laneHeight)
{
    return layout.getLanes()[laneIndex].layers[layerIndex].getPixelSpan (laneHeight);
}
} // namespace

TEST_CASE ("Moving a Layer moves it up or down within its Lane by the distance dragged, its height unchanged", "[layout]")
{
    const auto layout = smallWaveformOverSpectrogram(); // the Waveform at rows 0 to 100 of 400

    const auto down = layout.withLayerMoved (1, LayerKind::waveform, 400, 120);
    CHECK (spanOf (down, 1, 1, 400) == PixelSpan { 120, 100 });
    CHECK (spanOf (down.withLayerMoved (1, LayerKind::waveform, 400, -20), 1, 1, 400) == PixelSpan { 100, 100 });

    // Nothing else moves.
    CHECK (down.getLanes()[0] == layout.getLanes()[0]);
    CHECK (down.getLanes()[1].layers[0] == layout.getLanes()[1].layers[0]);
    CHECK (Layout::make (down.getLanes()) == down);
}

TEST_CASE ("Moving a Layer stops at its Lane's edges", "[layout]")
{
    const auto layout = smallWaveformOverSpectrogram();

    CHECK (spanOf (layout.withLayerMoved (1, LayerKind::waveform, 400, 1000), 1, 1, 400) == PixelSpan { 300, 100 });
    CHECK (spanOf (layout.withLayerMoved (1, LayerKind::waveform, 400, 1000).withLayerMoved (1, LayerKind::waveform, 400, -1000), 1, 1, 400)
           == PixelSpan { 0, 100 });
    CHECK (layout.withLayerMoved (1, LayerKind::waveform, 400, -10) == layout);
    CHECK (layout.withLayerMoved (1, LayerKind::spectrogram, 400, 50) == layout); // at the full height, it cannot move

    const auto atBottom = layout.withLayerMoved (1, LayerKind::waveform, 400, 1000);
    CHECK (Layout::make (atBottom.getLanes()) == atBottom);
}

TEST_CASE ("Moving a Layer that is not there, or in a Lane with no height, leaves the Layout unchanged", "[layout]")
{
    const auto layout = smallWaveformOverSpectrogram();

    CHECK (layout.withLayerMoved (1, LayerKind::waveformLeft, 400, 50) == layout);
    CHECK (layout.withLayerMoved (2, LayerKind::waveform, 400, 50) == layout);
    CHECK (layout.withLayerMoved (1, LayerKind::waveform, 0, 50) == layout);
}

TEST_CASE ("Resizing a Layer changes its height by the distance dragged, its top fixed", "[layout]")
{
    const auto layout = smallWaveformOverSpectrogram(); // the Waveform at rows 0 to 100 of 400

    const auto taller = layout.withLayerResized (1, LayerKind::waveform, 400, 50, 16);
    CHECK (spanOf (taller, 1, 1, 400) == PixelSpan { 0, 150 });
    CHECK (spanOf (layout.withLayerMoved (1, LayerKind::waveform, 400, 100).withLayerResized (1, LayerKind::waveform, 400, -30, 16), 1, 1, 400)
           == PixelSpan { 100, 70 });

    CHECK (taller.getLanes()[0] == layout.getLanes()[0]);
    CHECK (taller.getLanes()[1].layers[0] == layout.getLanes()[1].layers[0]);
    CHECK (Layout::make (taller.getLanes()) == taller);
}

TEST_CASE ("Resizing a Layer stops at the minimum height and at its Lane's bottom edge", "[layout]")
{
    const auto layout = smallWaveformOverSpectrogram();

    CHECK (spanOf (layout.withLayerResized (1, LayerKind::waveform, 400, -1000, 16), 1, 1, 400) == PixelSpan { 0, 16 });
    CHECK (spanOf (layout.withLayerResized (1, LayerKind::waveform, 400, 1000, 16), 1, 1, 400) == PixelSpan { 0, 400 });

    const auto lowered = layout.withLayerMoved (1, LayerKind::waveform, 400, 250); // rows 250 to 350
    const auto toBottom = lowered.withLayerResized (1, LayerKind::waveform, 400, 1000, 16);
    CHECK (spanOf (toBottom, 1, 1, 400) == PixelSpan { 250, 150 });
    CHECK (Layout::make (toBottom.getLanes()) == toBottom);
}

TEST_CASE ("A Layer already below the minimum height, in a small window, may grow but not shrink", "[layout]")
{
    const auto layout = smallWaveformOverSpectrogram(); // the Waveform at rows 0 to 10 of 40

    CHECK (layout.withLayerResized (1, LayerKind::waveform, 40, -5, 16) == layout);
    CHECK (spanOf (layout.withLayerResized (1, LayerKind::waveform, 40, 4, 16), 1, 1, 40) == PixelSpan { 0, 14 });
}

TEST_CASE ("Resizing a Layer that is not there, or in a Lane with no height, leaves the Layout unchanged", "[layout]")
{
    const auto layout = smallWaveformOverSpectrogram();

    CHECK (layout.withLayerResized (0, LayerKind::spectrogram, 400, 50, 16) == layout);
    CHECK (layout.withLayerResized (2, LayerKind::waveform, 400, 50, 16) == layout);
    CHECK (layout.withLayerResized (1, LayerKind::waveform, 0, 50, 16) == layout);
}

TEST_CASE ("Layers keep their places as shares, so they scale with their Lane", "[layout]")
{
    const auto arranged = smallWaveformOverSpectrogram()
                              .withLayerResized (1, LayerKind::waveform, 400, -40, 16) // rows 0 to 60
                              .withLayerMoved (1, LayerKind::waveform, 400, 20); // rows 20 to 80

    CHECK (spanOf (arranged, 1, 1, 800) == PixelSpan { 40, 120 });
    CHECK (spanOf (arranged, 1, 1, 200) == PixelSpan { 10, 30 });
    CHECK (spanOf (arranged, 1, 0, 200) == PixelSpan { 0, 200 });
}

TEST_CASE ("Bringing a Layer forward draws it after the next one; sending it backward, before the previous one", "[layout]")
{
    const auto layout = layoutOf ({ { 1, { LayerKind::waveform } },
                                    { 3, { LayerKind::waveformLeft, { LayerKind::spectrogram, 0.5, 0.5 }, LayerKind::waveformRight } } });

    const auto forward = layout.withLayerBroughtForward (1, LayerKind::waveformLeft);
    CHECK (forward.getLanes()[1].layers
           == std::vector<LayerLayout> { { LayerKind::spectrogram, 0.5, 0.5 }, LayerKind::waveformLeft, LayerKind::waveformRight });
    CHECK (forward.getLanes()[0] == layout.getLanes()[0]);

    CHECK (layout.withLayerSentBackward (1, LayerKind::waveformRight).getLanes()[1].getKinds()
           == std::vector { LayerKind::waveformLeft, LayerKind::waveformRight, LayerKind::spectrogram });
}

TEST_CASE ("A Spectrogram added on top of a Waveform Lane goes under it when sent backward", "[layout]")
{
    const auto added = layoutOf ({ { 1, { LayerKind::waveform } } }).withLayerAdded (0, LayerKind::spectrogram);

    CHECK (added.withLayerSentBackward (0, LayerKind::spectrogram).getLanes()[0].getKinds()
           == std::vector { LayerKind::spectrogram, LayerKind::waveform });
}

TEST_CASE ("The top Layer cannot come forward, nor the bottom one go backward", "[layout]")
{
    const auto layout = layoutOf ({ { 1, { LayerKind::spectrogram, LayerKind::waveform } } });

    CHECK (layout.withLayerBroughtForward (0, LayerKind::waveform) == layout);
    CHECK (layout.withLayerSentBackward (0, LayerKind::spectrogram) == layout);
    CHECK (layout.withLayerBroughtForward (0, LayerKind::waveformLeft) == layout);
    CHECK (layout.withLayerSentBackward (1, LayerKind::waveform) == layout);
}

TEST_CASE ("A new Layer is opaque, the Waveform in L's and R's colours, Waveform L or R in that Channel's", "[layout]")
{
    constexpr ArgbColour blue = 0xff5ec8f0, orange = 0xfff0a35e;

    const LayerLayout waveform { LayerKind::waveform };
    CHECK_THAT (waveform.opacity, WithinAbs (1.0, 0.0));
    CHECK (waveform.getChannelColour (0) == blue);
    CHECK (waveform.getChannelColour (1) == orange);

    // Waveform L or R shows one Channel, the Mono Channel of a mono Source included, in its one colour.
    CHECK (LayerLayout { LayerKind::waveformLeft }.getChannelColour (0) == blue);
    CHECK (LayerLayout { LayerKind::waveformRight }.getChannelColour (1) == orange);
    CHECK (LayerLayout { LayerKind::waveformRight }.getChannelColour (0) == orange);

    const LayerLayout spectrogram { LayerKind::spectrogram };
    CHECK_THAT (spectrogram.opacity, WithinAbs (1.0, 0.0));
    CHECK (spectrogram.colours.empty());
}

TEST_CASE ("A Layer's opacity can be set from 0 to 1, leaving everything else as it was", "[layout]")
{
    const auto layout = layoutOf ({ { 1, { LayerKind::waveform } }, { 3, { LayerKind::spectrogram, { LayerKind::waveform, 0.0, 0.25 } } } });

    const auto translucent = layout.withLayerOpacity (1, LayerKind::waveform, 0.4);
    CHECK_THAT (translucent.getLanes()[1].layers[1].opacity, WithinAbs (0.4, 1e-12));
    CHECK_THAT (translucent.getLanes()[1].layers[0].opacity, WithinAbs (1.0, 0.0));
    CHECK_THAT (translucent.getLanes()[0].layers[0].opacity, WithinAbs (1.0, 0.0)); // the same kind, another Lane
    CHECK (translucent.withLayerOpacity (1, LayerKind::waveform, 1.0) == layout);

    // The Spectrogram too.
    CHECK_THAT (layout.withLayerOpacity (1, LayerKind::spectrogram, 0.0).getLanes()[1].layers[0].opacity, WithinAbs (0.0, 0.0));

    SECTION ("Beyond 0 or 1, it stops there")
    {
        CHECK_THAT (layout.withLayerOpacity (0, LayerKind::waveform, 1.7).getLanes()[0].layers[0].opacity, WithinAbs (1.0, 0.0));
        CHECK_THAT (layout.withLayerOpacity (0, LayerKind::waveform, -0.3).getLanes()[0].layers[0].opacity, WithinAbs (0.0, 0.0));
    }

    SECTION ("Not a number, or a Layer that is not there: unchanged")
    {
        CHECK (layout.withLayerOpacity (0, LayerKind::waveform, std::nan ("")) == layout);
        CHECK (layout.withLayerOpacity (0, LayerKind::spectrogram, 0.5) == layout);
        CHECK (layout.withLayerOpacity (2, LayerKind::waveform, 0.5) == layout);
    }
}

TEST_CASE ("A Waveform Layer's colours can be set one by one, each Layer's on its own", "[layout]")
{
    constexpr ArgbColour blue = 0xff5ec8f0, orange = 0xfff0a35e, green = 0xff20c040, red = 0xffe02020;
    const auto layout = layoutOf ({ { 1, { LayerKind::waveform } }, { 3, { LayerKind::spectrogram, LayerKind::waveform, LayerKind::waveformRight } } });

    const auto coloured = layout.withLayerColour (1, LayerKind::waveform, 1, green).withLayerColour (1, LayerKind::waveformRight, 0, red);
    const auto& layers = coloured.getLanes()[1].layers;
    CHECK (layers[1].getChannelColour (0) == blue);
    CHECK (layers[1].getChannelColour (1) == green);
    CHECK (layers[2].getChannelColour (1) == red);
    CHECK (coloured.getLanes()[0] == layout.getLanes()[0]); // the same kind, another Lane, keeps its own

    SECTION ("A colour is always opaque: the Layer's opacity is its own")
    {
        CHECK (layout.withLayerColour (0, LayerKind::waveform, 0, 0x8020c040).getLanes()[0].layers[0].getChannelColour (0) == green);
    }

    SECTION ("A colour the Layer does not have, or a Layer that is not there: unchanged")
    {
        CHECK (layout.withLayerColour (1, LayerKind::waveformRight, 1, green) == layout);
        CHECK (layout.withLayerColour (1, LayerKind::spectrogram, 0, green) == layout);
        CHECK (layout.withLayerColour (0, LayerKind::waveformLeft, 0, green) == layout);
        CHECK (layout.withLayerColour (2, LayerKind::waveform, 0, green) == layout);
    }

    CHECK (coloured.withLayerColour (1, LayerKind::waveform, 1, orange).getLanes()[1].layers[1] == layout.getLanes()[1].layers[1]);
}

TEST_CASE ("Changing the Lanes or Layers of a Layout keeps its scales", "[layout]")
{
    const auto scaled = Layout::make ({ { 1, { LayerKind::waveform } }, { 1, { LayerKind::spectrogram } } })
                            ->withAmplitudeScale (AmplitudeScale::decibel)
                            .withDecibelFloor (DecibelFloor::minus90)
                            .withFrequencyScale (FrequencyScale::linear);

    for (const auto& changed : { scaled.withDividerDragged (100, 0, 10, 10),
                                 scaled.withLaneAdded (0, LanePosition::below, std::nullopt),
                                 scaled.withLaneMovedUp (1),
                                 scaled.withLaneRemoved (0),
                                 scaled.withLayerAdded (0, LayerKind::spectrogram),
                                 scaled.withLayerAdded (0, LayerKind::spectrogram).withLayerRemoved (0, LayerKind::waveform),
                                 scaled.withLayerResized (0, LayerKind::waveform, 100, -50, 10),
                                 scaled.withLayerOpacity (0, LayerKind::waveform, 0.5),
                                 scaled.withLayerColour (0, LayerKind::waveform, 0, 0xff102030) })
    {
        CHECK (changed != scaled);
        CHECK (changed.getAmplitudeScale() == AmplitudeScale::decibel);
        CHECK (changed.getDecibelFloor() == DecibelFloor::minus90);
        CHECK (changed.getFrequencyScale() == FrequencyScale::linear);
    }
}

TEST_CASE ("A Layout with another scale is another Layout, with the same Lanes", "[layout]")
{
    const auto& factory = Layout::getDefault();

    for (const auto& changed : { factory.withAmplitudeScale (AmplitudeScale::decibel),
                                 factory.withDecibelFloor (DecibelFloor::minus48),
                                 factory.withFrequencyScale (FrequencyScale::linear) })
    {
        CHECK (changed != factory);
        CHECK (changed.getLanes() == factory.getLanes());
    }
}
