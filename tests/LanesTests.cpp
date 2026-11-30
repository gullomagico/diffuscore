#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <Lanes.h>

using namespace diffuscore;
using Catch::Matchers::WithinAbs;

namespace
{
// A 960 px view on a 1920 px display: the deepest Zoom shows 5 s.
constexpr double viewWidth = 960.0;
constexpr double displayWidth = 1920.0;
} // namespace

TEST_CASE ("A new Source opens zoomed out to the whole Source, with Follow on and Zoom not yet available", "[lanes]")
{
    Lanes lanes;
    lanes.setSource (600.0, viewWidth, displayWidth);

    REQUIRE (lanes.getVisibleRange().has_value());
    CHECK_THAT (lanes.getVisibleRange()->getStart(), WithinAbs (0.0, 1e-9));
    CHECK_THAT (lanes.getVisibleRange()->getEnd(), WithinAbs (600.0, 1e-9));
    CHECK (lanes.isFollowing());
    CHECK_FALSE (lanes.canZoom());
}

TEST_CASE ("Without a Source there is no Visible Range", "[lanes]")
{
    Lanes lanes;
    lanes.setSource (600.0, viewWidth, displayWidth);
    lanes.setSource (std::nullopt, viewWidth, displayWidth);

    CHECK_FALSE (lanes.getVisibleRange().has_value());
}

TEST_CASE ("Zooming by hand does nothing until Zoom is available", "[lanes]")
{
    Lanes lanes;
    lanes.setSource (600.0, viewWidth, displayWidth);

    lanes.zoomAt (2.0, 0.25);

    CHECK_THAT (lanes.getVisibleRange()->getStart(), WithinAbs (0.0, 1e-9));
    CHECK_THAT (lanes.getVisibleRange()->getEnd(), WithinAbs (600.0, 1e-9));
    CHECK (lanes.isFollowing());
}

TEST_CASE ("Once Zoom is available, zooming by hand keeps the time under the mouse in place and switches Follow off", "[lanes]")
{
    Lanes lanes;
    lanes.setSource (600.0, viewWidth, displayWidth);
    lanes.setZoomAvailable (true);
    REQUIRE (lanes.canZoom());

    // A quarter of the way across is 150 s; zooming in 2x around it shows 75 s to 375 s.
    lanes.zoomAt (2.0, 0.25);

    CHECK_THAT (lanes.getVisibleRange()->getStart(), WithinAbs (75.0, 1e-9));
    CHECK_THAT (lanes.getVisibleRange()->getEnd(), WithinAbs (375.0, 1e-9));
    CHECK_FALSE (lanes.isFollowing());
}

TEST_CASE ("A new Source switches Follow back on and waits again for Zoom to be available", "[lanes]")
{
    Lanes lanes;
    lanes.setSource (600.0, viewWidth, displayWidth);
    lanes.setZoomAvailable (true);
    lanes.zoomAt (2.0, 0.25);

    lanes.setSource (300.0, viewWidth, displayWidth);

    CHECK_THAT (lanes.getVisibleRange()->getEnd(), WithinAbs (300.0, 1e-9));
    CHECK (lanes.isFollowing());
    CHECK_FALSE (lanes.canZoom());
}

TEST_CASE ("The Playhead is shown where it lies across the width, and hidden outside the Visible Range", "[lanes]")
{
    Lanes lanes;
    lanes.setSource (600.0, viewWidth, displayWidth);
    lanes.setZoomAvailable (true);
    lanes.setFollowing (false);
    lanes.zoomAt (2.0, 0.25); // 75 s to 375 s

    CHECK_FALSE (lanes.getPlayheadFraction().has_value()); // no Playhead yet

    lanes.setPlayhead (150.0);
    REQUIRE (lanes.getPlayheadFraction().has_value());
    CHECK_THAT (*lanes.getPlayheadFraction(), WithinAbs (0.25, 1e-9));

    lanes.setPlayhead (400.0);
    CHECK_FALSE (lanes.getPlayheadFraction().has_value());

    lanes.setPlayhead (std::nullopt);
    CHECK_FALSE (lanes.getPlayheadFraction().has_value());
}

TEST_CASE ("With Follow on, the Visible Range keeps the Playhead in view once Zoom is available", "[lanes]")
{
    Lanes lanes;
    lanes.setSource (600.0, viewWidth, displayWidth);
    lanes.setZoomAvailable (true);
    lanes.zoomAt (10.0, 0.0); // 0 s to 60 s
    lanes.setFollowing (true);

    // Page turn, the default: reaching the right edge turns the page.
    lanes.setPlayhead (60.0);
    CHECK_THAT (lanes.getVisibleRange()->getStart(), WithinAbs (60.0, 1e-9));
    CHECK_THAT (lanes.getVisibleRange()->getEnd(), WithinAbs (120.0, 1e-9));
    CHECK (lanes.isFollowing());
}

TEST_CASE ("Before Zoom is available, Follow leaves the whole Source in view", "[lanes]")
{
    Lanes lanes;
    lanes.setSource (600.0, viewWidth, displayWidth);
    lanes.setFollowStyle (FollowStyle::continuousScrolling, 0.5);

    lanes.setPlayhead (300.0);

    CHECK_THAT (lanes.getVisibleRange()->getStart(), WithinAbs (0.0, 1e-9));
    CHECK_THAT (lanes.getVisibleRange()->getEnd(), WithinAbs (600.0, 1e-9));
    CHECK (lanes.isFollowing());
}

TEST_CASE ("Switching Follow back on brings the Playhead into view at once", "[lanes]")
{
    Lanes lanes;
    lanes.setSource (600.0, viewWidth, displayWidth);
    lanes.setZoomAvailable (true);
    lanes.zoomAt (10.0, 0.0); // 0 s to 60 s, Follow off
    lanes.setPlayhead (400.0);
    REQUIRE_THAT (lanes.getVisibleRange()->getStart(), WithinAbs (0.0, 1e-9));

    lanes.setFollowing (true);

    CHECK_THAT (lanes.getVisibleRange()->getStart(), WithinAbs (400.0, 1e-9));
    CHECK_THAT (lanes.getVisibleRange()->getEnd(), WithinAbs (460.0, 1e-9));
}

TEST_CASE ("Every scroll or zoom by hand acts on the shared Visible Range and switches Follow off", "[lanes]")
{
    Lanes lanes;
    lanes.setSource (600.0, viewWidth, displayWidth);
    lanes.setZoomAvailable (true);
    lanes.zoomAt (10.0, 0.0); // 0 s to 60 s
    lanes.setPlayhead (30.0);
    lanes.setFollowing (true);
    REQUIRE (lanes.isFollowing());

    SECTION ("Zooming around the Playhead")
    {
        lanes.zoomAroundPlayhead (2.0);
        CHECK_THAT (lanes.getVisibleRange()->getStart(), WithinAbs (15.0, 1e-9));
        CHECK_THAT (lanes.getVisibleRange()->getEnd(), WithinAbs (45.0, 1e-9));
    }

    SECTION ("Scrolling by a fraction of the Visible Range's length")
    {
        lanes.scrollBy (0.5);
        CHECK_THAT (lanes.getVisibleRange()->getStart(), WithinAbs (30.0, 1e-9));
        CHECK_THAT (lanes.getVisibleRange()->getEnd(), WithinAbs (90.0, 1e-9));
    }

    SECTION ("Moving to start at a time, as the Overview does")
    {
        lanes.moveStartTo (200.0);
        CHECK_THAT (lanes.getVisibleRange()->getStart(), WithinAbs (200.0, 1e-9));
        CHECK_THAT (lanes.getVisibleRange()->getEnd(), WithinAbs (260.0, 1e-9));
    }

    SECTION ("Zooming out to the whole Source")
    {
        lanes.zoomOutToWholeSource();
        CHECK_THAT (lanes.getVisibleRange()->getStart(), WithinAbs (0.0, 1e-9));
        CHECK_THAT (lanes.getVisibleRange()->getEnd(), WithinAbs (600.0, 1e-9));
    }

    CHECK_FALSE (lanes.isFollowing());
}

TEST_CASE ("Before Zoom is available, scrolling and zooming by hand change nothing", "[lanes]")
{
    Lanes lanes;
    lanes.setSource (600.0, viewWidth, displayWidth);
    lanes.setPlayhead (30.0);

    lanes.zoomAroundPlayhead (2.0);
    lanes.scrollBy (0.5);
    lanes.moveStartTo (200.0);
    lanes.zoomOutToWholeSource();

    CHECK_THAT (lanes.getVisibleRange()->getStart(), WithinAbs (0.0, 1e-9));
    CHECK_THAT (lanes.getVisibleRange()->getEnd(), WithinAbs (600.0, 1e-9));
    CHECK (lanes.isFollowing());
}

TEST_CASE ("A click maps to the time under it in the Visible Range, kept within the width", "[lanes]")
{
    Lanes lanes;
    CHECK_FALSE (lanes.timeAt (0.5).has_value()); // no Source

    lanes.setSource (600.0, viewWidth, displayWidth);
    CHECK_THAT (*lanes.timeAt (0.5), WithinAbs (300.0, 1e-9)); // the whole Source before Zoom is available

    lanes.setZoomAvailable (true);
    lanes.zoomAt (2.0, 0.25); // 75 s to 375 s
    CHECK_THAT (*lanes.timeAt (0.5), WithinAbs (225.0, 1e-9));
    CHECK_THAT (*lanes.timeAt (-0.1), WithinAbs (75.0, 1e-9));
    CHECK_THAT (*lanes.timeAt (1.2), WithinAbs (375.0, 1e-9));
}

TEST_CASE ("A resize keeps the Visible Range, widening it to the deepest Zoom for the new width", "[lanes]")
{
    Lanes lanes;
    lanes.setSource (600.0, viewWidth, displayWidth);
    lanes.setZoomAvailable (true);
    lanes.zoomAt (1000.0, 0.5); // as deep as it goes: 5 s around 300 s

    REQUIRE_THAT (lanes.getVisibleRange()->getLength(), WithinAbs (5.0, 1e-9));

    lanes.setWidths (displayWidth, displayWidth); // full width: the deepest Zoom shows 10 s
    CHECK_THAT (lanes.getVisibleRange()->getStart(), WithinAbs (295.0, 1e-9));
    CHECK_THAT (lanes.getVisibleRange()->getEnd(), WithinAbs (305.0, 1e-9));
}
