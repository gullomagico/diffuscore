#include "Lanes.h"

#include <algorithm>

namespace diffuscore
{
void Lanes::setSource (std::optional<double> durationSeconds, double viewWidth, double displayWidth)
{
    visibleRange.reset();
    zoomAvailable = false;
    followSuspended = false;
    follow.switchOn(); // before the new Visible Range exists, so nothing moves

    if (durationSeconds.has_value())
        visibleRange.emplace (*durationSeconds, viewWidth, displayWidth);
}

void Lanes::setZoomAvailable (bool available)
{
    zoomAvailable = available;
}

void Lanes::setWidths (double viewWidth, double displayWidth)
{
    if (visibleRange.has_value())
        visibleRange->setWidths (viewWidth, displayWidth);
}

std::optional<double> Lanes::timeAt (double fractionOfWidth) const noexcept
{
    if (! visibleRange.has_value())
        return std::nullopt;

    return visibleRange->timeAt (std::clamp (fractionOfWidth, 0.0, 1.0));
}

void Lanes::zoomAt (double factor, double fractionOfWidth)
{
    changeByHand ([&] (VisibleRange& range) { range.zoom (factor, range.timeAt (std::clamp (fractionOfWidth, 0.0, 1.0))); });
}

void Lanes::zoomAroundPlayhead (double factor)
{
    changeByHand ([&] (VisibleRange& range) { range.zoomAroundPlayhead (factor, playhead); });
}

void Lanes::zoomOutToWholeSource()
{
    changeByHand ([] (VisibleRange& range) { range.zoomOutToWholeSource(); });
}

void Lanes::scrollBy (double fractionOfLength)
{
    changeByHand ([&] (VisibleRange& range) { range.move (fractionOfLength * range.getLength()); });
}

void Lanes::moveStartTo (double startSeconds)
{
    changeByHand ([&] (VisibleRange& range) { range.moveStartTo (startSeconds); });
}

void Lanes::changeByHand (const std::function<void (VisibleRange&)>& change)
{
    if (! canZoom())
        return; // zoom and scroll are unavailable until a Lane can draw

    follow.switchOff(); // the Visible Range stays where the performer puts it
    change (*visibleRange);
}

void Lanes::setFollowing (bool shouldFollow)
{
    if (shouldFollow)
        follow.switchOn();
    else
        follow.switchOff();

    followPlayhead(); // brings the Playhead into view at once
}

void Lanes::setFollowStyle (FollowStyle style, double playheadFraction)
{
    follow.setStyle (style);
    follow.setPlayheadFraction (playheadFraction);
    followPlayhead();
}

void Lanes::setFollowSuspended (bool suspended)
{
    followSuspended = suspended;
    if (! suspended)
        followPlayhead();
}

void Lanes::setPlayhead (std::optional<double> secondsInSource)
{
    playhead = secondsInSource;
    followPlayhead();
}

void Lanes::followPlayhead()
{
    if (! followSuspended && canZoom() && playhead.has_value())
        follow.followPlayhead (*visibleRange, *playhead);
}

std::optional<double> Lanes::getPlayheadFraction() const noexcept
{
    if (! playhead.has_value() || ! visibleRange.has_value() || ! visibleRange->contains (*playhead))
        return std::nullopt;

    return visibleRange->fractionOf (*playhead);
}
} // namespace diffuscore
