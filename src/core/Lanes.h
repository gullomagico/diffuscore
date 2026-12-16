#pragma once

#include "Follow.h"
#include "VisibleRange.h"

#include <functional>
#include <optional>

namespace diffuscore
{
/** What the Lanes share (ADR-0007): one Visible Range, Follow and the Playhead, so every Lane shows the same
    stretch of the Source with the Playhead at the same position across the width.

    Every Source opens zoomed out to the whole Source with Follow on. Zoom and scroll stay unavailable until
    setZoomAvailable (true), when a Lane has something to draw; until then the Visible Range is the whole Source
    and Follow leaves it there. Any scroll or zoom by hand switches Follow off; only setFollowing (true) switches
    it back on, bringing the Playhead into view at once.

    Positions across the width are fractions of it: 0 = left edge, 1 = right edge. */
class Lanes
{
public:
    /** A new Source of this duration in seconds, or none. viewWidth and displayWidth are the width of the
        Lanes and of the display they are on, in the same units (see VisibleRange). */
    void setSource (std::optional<double> durationSeconds, double viewWidth, double displayWidth);

    /** The Visible Range, or none without a Source. */
    const std::optional<VisibleRange>& getVisibleRange() const noexcept { return visibleRange; }

    /** After a resize or a move to another display (see VisibleRange::setWidths()). */
    void setWidths (double viewWidth, double displayWidth);

    /** Whether a Lane has something to draw, which makes zoom and scroll available. Reset by setSource(). */
    void setZoomAvailable (bool available);
    bool canZoom() const noexcept { return visibleRange.has_value() && zoomAvailable; }

    /** The time in the Source at this position across the width (kept within it), or none without a Source. */
    std::optional<double> timeAt (double fractionOfWidth) const noexcept;

    // Scrolls and zooms by hand: each switches Follow off, and does nothing until zoom is available.

    /** Zooms in by this factor (below 1 zooms out), keeping the time at this position across the width
        (kept within it) in place. */
    void zoomAt (double factor, double fractionOfWidth);
    /** Zooms around the Playhead, or around the centre when the Playhead is outside the Visible Range. */
    void zoomAroundPlayhead (double factor);
    void zoomOutToWholeSource();
    /** Moves by this fraction of the Visible Range's length (negative = towards the start). */
    void scrollBy (double fractionOfLength);
    /** Moves so the Visible Range starts at this time, keeping its length. */
    void moveStartTo (double startSeconds);

    bool isFollowing() const noexcept { return follow.isOn(); }
    /** Switches Follow on, bringing the Playhead into view at once, or off. */
    void setFollowing (bool shouldFollow);
    /** Keeps the Visible Range still during a gesture while the Playhead continues to move. */
    void setFollowSuspended (bool suspended);
    /** Takes effect at once, even during playback. */
    void setFollowStyle (FollowStyle style, double playheadFraction);

    /** Moves the Playhead to this time in the Source, in seconds, or hides it; with Follow on, the Visible
        Range moves to keep it in view. */
    void setPlayhead (std::optional<double> secondsInSource);
    /** Where the Playhead lies across the width, or none while it is hidden or outside the Visible Range. */
    std::optional<double> getPlayheadFraction() const noexcept;

private:
    void followPlayhead();
    void changeByHand (const std::function<void (VisibleRange&)>& change);

    std::optional<VisibleRange> visibleRange;
    Follow follow { FollowStyle::pageTurn };
    bool followSuspended = false;
    bool zoomAvailable = false;
    std::optional<double> playhead;
};
} // namespace diffuscore
