#include "LanesView.h"

#include <algorithm>
#include <cmath>

namespace diffuscore
{
namespace
{
// One wheel notch is roughly 0.1 to 0.2 in JUCE's units, depending on the platform.
constexpr double zoomPerWheelUnit = 2.0; // 2^(wheel * this): about 1.2x to 1.3x per notch
constexpr double movePerWheelUnit = 0.5; // fraction of the Visible Range's length: about 5 to 10% per notch
} // namespace

LanesView::LanesView() = default;

LanesView::~LanesView()
{
    for (auto* lane : laneList)
        lane->onCanDrawChanged = nullptr;
}

void LanesView::addLane (Lane& lane)
{
    laneList.push_back (&lane);
    addAndMakeVisible (lane);
    lane.onCanDrawChanged = [this] { change ([this] (Lanes&) { updateCanZoom(); }); };
    lane.setVisibleRange (lanes.getVisibleRange());
    resized();
}

void LanesView::setSource (const Source* source)
{
    for (auto* lane : laneList)
        lane->setSource (nullptr); // every Lane stops its work on the previous Source before the next starts

    change ([this, source] (Lanes& shared)
            {
                // The widths come from updateWidths() as soon as the Visible Range exists.
                shared.setSource (source != nullptr ? std::optional (source->getDurationSeconds()) : std::nullopt, 0.0, 0.0);
            });

    if (source != nullptr)
        for (auto* lane : laneList)
            lane->setSource (source);
}

void LanesView::change (const std::function<void (Lanes&)>& changeLanes)
{
    updateWidths(); // the window may have moved to another display since the last resize
    changeLanes (lanes);
    updateWidths(); // for a new Visible Range

    if (const auto& range = lanes.getVisibleRange(); range != notifiedRange)
    {
        notifiedRange = range;

        for (auto* lane : laneList)
            lane->setVisibleRange (range);

        if (onVisibleRangeChanged != nullptr)
            onVisibleRangeChanged();
    }

    if (const auto playhead = lanes.getPlayheadFraction(); playhead != paintedPlayhead)
    {
        repaint (playheadArea (paintedPlayhead));
        paintedPlayhead = playhead;
        repaint (playheadArea (paintedPlayhead));
    }

    if (lanes.isFollowing() != notifiedFollowing)
    {
        notifiedFollowing = lanes.isFollowing();

        if (onFollowingChanged != nullptr)
            onFollowingChanged();
    }

    if (lanes.canZoom() != notifiedCanZoom)
    {
        notifiedCanZoom = lanes.canZoom();

        if (onCanZoomChanged != nullptr)
            onCanZoomChanged();
    }
}

void LanesView::updateCanZoom()
{
    lanes.setZoomAvailable (std::any_of (laneList.begin(), laneList.end(), [] (const Lane* lane) { return lane->canDraw(); }));
}

void LanesView::updateWidths()
{
    // The display the Lanes are (mostly) on, in the same logical pixels as their width.
    const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds());
    const auto displayWidth = display != nullptr ? display->logicalBounds.getWidth() : 0;

    if (getWidth() > 0 && displayWidth > 0)
        lanes.setWidths (getWidth(), displayWidth);
}

void LanesView::setPlayhead (std::optional<double> secondsInSource)
{
    change ([&] (Lanes& shared) { shared.setPlayhead (secondsInSource); });
}

void LanesView::setFollowing (bool shouldFollow)
{
    change ([&] (Lanes& shared) { shared.setFollowing (shouldFollow); });
}

void LanesView::setFollowStyle (FollowStyle style, double playheadFraction)
{
    change ([&] (Lanes& shared) { shared.setFollowStyle (style, playheadFraction); });
}

void LanesView::zoomAroundPlayhead (double factor)
{
    change ([&] (Lanes& shared) { shared.zoomAroundPlayhead (factor); });
}

void LanesView::zoomOutToWholeSource()
{
    change ([] (Lanes& shared) { shared.zoomOutToWholeSource(); });
}

void LanesView::moveVisibleRangeTo (double startSeconds)
{
    change ([&] (Lanes& shared) { shared.moveStartTo (startSeconds); });
}

double LanesView::fractionAtX (float x) const noexcept
{
    return getWidth() > 0 ? (double) x / getWidth() : 0.0;
}

juce::Rectangle<int> LanesView::playheadArea (std::optional<double> fraction) const
{
    if (! fraction.has_value())
        return {};

    const auto x = juce::roundToInt (*fraction * getWidth());
    return { x - 2, 0, 4, getHeight() };
}

void LanesView::mouseDown (const juce::MouseEvent& event)
{
    if (onSeek == nullptr || getWidth() <= 0)
        return;

    if (const auto time = lanes.timeAt (fractionAtX (event.position.x)))
        onSeek (*time);
}

void LanesView::mouseWheelMove (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (! canZoom())
        return;

    if (event.mods.isCommandDown())
    {
        const auto factor = std::pow (2.0, (double) wheel.deltaY * zoomPerWheelUnit);
        change ([&] (Lanes& shared) { shared.zoomAt (factor, fractionAtX (event.position.x)); });
        return;
    }

    // Scrolling right or down (negative deltas) moves later in the Source.
    const auto delta = ! juce::exactlyEqual (wheel.deltaX, 0.0f) ? wheel.deltaX : (event.mods.isShiftDown() ? wheel.deltaY : 0.0f);

    if (! juce::exactlyEqual (delta, 0.0f))
        change ([&] (Lanes& shared) { shared.scrollBy (-(double) delta * movePerWheelUnit); });
    else
        Component::mouseWheelMove (event, wheel);
}

void LanesView::mouseMagnify (const juce::MouseEvent& event, float scaleFactor)
{
    change ([&] (Lanes& shared) { shared.zoomAt (scaleFactor, fractionAtX (event.position.x)); });
}

void LanesView::paintOverChildren (juce::Graphics& g)
{
    // Across every Lane.
    if (const auto area = playheadArea (paintedPlayhead); ! area.isEmpty())
    {
        g.setColour (juce::Colours::white);
        g.fillRect (juce::Rectangle<float> ((float) area.getCentreX() - 0.75f, 0.0f, 1.5f, (float) getHeight()));
    }
}

void LanesView::resized()
{
    // Stacked top to bottom, sharing the height evenly.
    auto area = getLocalBounds();
    const auto numLanes = (int) laneList.size();

    for (int i = 0; i < numLanes; ++i)
        laneList[(size_t) i]->setBounds (area.removeFromTop (area.getHeight() / (numLanes - i)));

    // Keeps the Visible Range, re-applying the deepest limit to the new width; the Playhead moves with the width.
    paintedPlayhead.reset();
    change ([] (Lanes&) {});
}
} // namespace diffuscore
