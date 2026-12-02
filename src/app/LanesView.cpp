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
constexpr int dividerHeight = 2;
const juce::Colour dividerColour { 0xff3a3a44 };
} // namespace

LanesView::LanesView (SourceAnalyses& analysesToDraw)
    : analyses (analysesToDraw)
{
    analyses.addListener (*this);
    setLayout (Layout::getDefault());
}

LanesView::~LanesView()
{
    analyses.removeListener (*this);
}

void LanesView::setLayout (const Layout& newLayout)
{
    if (newLayout == layout && ! laneList.empty())
        return;

    layout = newLayout;
    laneList.clear();

    for (const auto& laneLayout : layout.getLanes())
    {
        auto& lane = *laneList.emplace_back (std::make_unique<Lane> (analyses, laneLayout));
        lane.setAmplitudeScale (amplitudeScale, decibelFloor);
        lane.setVisibleRange (lanes.getVisibleRange());
        addAndMakeVisible (lane);
    }

    resized(); // lays out the new Lanes, and updates Zoom for them
}

void LanesView::setAmplitudeScale (AmplitudeScale scale, DecibelFloor floor)
{
    amplitudeScale = scale;
    decibelFloor = floor;

    for (auto& lane : laneList)
        lane->setAmplitudeScale (scale, floor);
}

void LanesView::setSource (const Source* source)
{
    change ([source] (Lanes& shared)
            {
                // The widths come from updateWidths() as soon as the Visible Range exists.
                shared.setSource (source != nullptr ? std::optional (source->getDurationSeconds()) : std::nullopt, 0.0, 0.0);
            });
}

void LanesView::analysisResultsChanged()
{
    for (auto& lane : laneList)
        lane->analysisResultsChanged();

    change ([this] (Lanes&) { updateCanZoom(); });
}

void LanesView::analysisProgressChanged()
{
    for (auto& lane : laneList)
        lane->analysisProgressChanged();
}

void LanesView::change (const std::function<void (Lanes&)>& changeLanes)
{
    updateWidths(); // the window may have moved to another display since the last resize
    changeLanes (lanes);
    updateWidths(); // for a new Visible Range

    if (const auto& range = lanes.getVisibleRange(); range != notifiedRange)
    {
        notifiedRange = range;

        for (auto& lane : laneList)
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
    // As soon as any Lane can draw: the others may still be analysing, each showing its own progress.
    lanes.setZoomAvailable (std::any_of (laneList.begin(), laneList.end(), [] (const auto& lane)
                                         { return lane->canDraw(); }));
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

void LanesView::paint (juce::Graphics& g)
{
    // Only the dividers show between the Lanes.
    g.fillAll (dividerColour);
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
    // Stacked top to bottom with a divider between each two, sharing the rest of the height by their shares.
    auto area = getLocalBounds();
    area.removeFromBottom (dividerHeight * std::max (0, (int) laneList.size() - 1));
    juce::int64 sharesLeft = 0; // 64 bits, as the height times a share may not fit in an int

    for (const auto& laneLayout : layout.getLanes())
        sharesLeft += laneLayout.heightShare;

    for (size_t i = 0; i < laneList.size(); ++i)
    {
        const auto share = layout.getLanes()[i].heightShare;
        laneList[i]->setBounds (area.removeFromTop ((int) (area.getHeight() * share / sharesLeft)));
        sharesLeft -= share;
        area.translate (0, dividerHeight);
    }

    // Keeps the Visible Range, re-applying the deepest limit to the new width; the Playhead moves with the width.
    // Zoom is updated too, for when the Lanes were rebuilt from a new Layout.
    paintedPlayhead.reset();
    change ([this] (Lanes&) { updateCanZoom(); });
}
} // namespace diffuscore
