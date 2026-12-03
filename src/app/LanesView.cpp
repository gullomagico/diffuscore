#include "LanesView.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace diffuscore
{
namespace
{
// One wheel notch is roughly 0.1 to 0.2 in JUCE's units, depending on the platform.
constexpr double zoomPerWheelUnit = 2.0; // 2^(wheel * this): about 1.2x to 1.3x per notch
constexpr double movePerWheelUnit = 0.5; // fraction of the Visible Range's length: about 5 to 10% per notch
constexpr int dividerHeight = 2;
constexpr int dividerGrabMargin = 3; // around the divider, which is too thin to grab alone
constexpr int minimumLaneHeight = 32; // when dragging a divider
const juce::Colour dividerColour { 0xff3a3a44 };
// In the order the Lane menu lists them.
constexpr std::array allLayerKinds { LayerKind::waveform, LayerKind::waveformLeft, LayerKind::waveformRight, LayerKind::spectrogram };

juce::String describeLayer (LayerKind kind)
{
    switch (kind)
    {
        case LayerKind::waveform: return "Waveform";
        case LayerKind::waveformLeft: return "Waveform L";
        case LayerKind::waveformRight: return "Waveform R";
        case LayerKind::spectrogram: return "Spectrogram";
    }

    jassertfalse;
    return {};
}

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
    dividerDrag.reset();
    applyLayout (newLayout);
}

void LanesView::applyLayout (const Layout& newLayout)
{
    if (newLayout == layout && ! laneList.empty())
        return;

    const auto sameLayers = std::equal (newLayout.getLanes().begin(), newLayout.getLanes().end(),
                                        layout.getLanes().begin(), layout.getLanes().end(),
                                        [] (const auto& a, const auto& b) { return a.layers == b.layers; });
    layout = newLayout;

    if (sameLayers && ! laneList.empty())
    {
        resized(); // only the heights changed, as while dragging a divider
        return;
    }

    laneList.clear();

    for (const auto& laneLayout : layout.getLanes())
    {
        auto& lane = *laneList.emplace_back (std::make_unique<Lane> (analyses, laneLayout));
        lane.setAmplitudeScale (amplitudeScale, decibelFloor);
        lane.setVisibleRange (lanes.getVisibleRange());
        lane.setMenuButtonVisible (layoutEditable);
        lane.onMenuButtonClicked = [this, lanePtr = &lane] (juce::Component& button)
        {
            // Looked up at the click, as Lanes may have been rebuilt or moved since this one was.
            const auto found = std::find_if (laneList.begin(), laneList.end(), [lanePtr] (const auto& l) { return l.get() == lanePtr; });

            if (layoutEditable && found != laneList.end())
                showLaneMenu ((size_t) std::distance (laneList.begin(), found), button);
        };
        addAndMakeVisible (lane);
    }

    resized(); // lays out the new Lanes, and updates Zoom for them
}

void LanesView::setLayoutEditable (bool shouldBeEditable)
{
    layoutEditable = shouldBeEditable;

    if (! layoutEditable)
        endDividerDrag();

    for (auto& lane : laneList)
        lane->setMenuButtonVisible (layoutEditable);

    setMouseCursor (juce::MouseCursor::NormalCursor);
}

void LanesView::endDividerDrag()
{
    if (! dividerDrag.has_value())
        return;

    const auto changed = layout != dividerDrag->layoutAtStart;
    dividerDrag.reset();

    // Once per drag, not on every mouse move.
    if (changed)
        notifyLayoutChanged();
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
    sourceIsStereo = source != nullptr && source->getNumChannels() == 2;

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

int LanesView::getLanesHeight() const noexcept
{
    return std::max (0, getHeight() - dividerHeight * std::max (0, (int) laneList.size() - 1));
}

std::optional<size_t> LanesView::dividerAt (float y) const
{
    if (! layoutEditable)
        return std::nullopt;

    // Each divider lies just below the Lane above it.
    for (size_t i = 0; i + 1 < laneList.size(); ++i)
        if (const auto top = laneList[i]->getBottom(); y >= (float) (top - dividerGrabMargin) && y < (float) (top + dividerHeight + dividerGrabMargin))
            return i;

    return std::nullopt;
}

void LanesView::showLaneMenu (size_t laneIndex, juce::Component& menuButton)
{
    const auto& lane = layout.getLanes()[laneIndex];
    const auto isOffered = [this] (LayerKind kind) { return sourceIsStereo || ! getSingleChannel (kind, 2).has_value(); };

    // What each item does to the Layout, by item ID - 1 (0 is no choice).
    std::vector<std::function<Layout (const Layout&)>> choices;
    const auto addChoice = [&choices] (std::function<Layout (const Layout&)> choice)
    {
        choices.push_back (std::move (choice));
        return (int) choices.size();
    };

    juce::PopupMenu addAbove, addBelow;

    for (const auto kind : allLayerKinds)
    {
        if (! isOffered (kind))
            continue;

        addAbove.addItem (addChoice ([=] (const Layout& l) { return l.withLaneAdded (laneIndex, LanePosition::above, kind); }), describeLayer (kind));
        addBelow.addItem (addChoice ([=] (const Layout& l) { return l.withLaneAdded (laneIndex, LanePosition::below, kind); }), describeLayer (kind));
    }

    const auto numLanes = layout.getLanes().size();
    juce::PopupMenu menu;
    menu.addSectionHeader ("Layers");

    for (const auto kind : allLayerKinds)
    {
        const auto ticked = lane.has (kind);

        // Waveform L and R are for a stereo Source, though a Lane that has one can always drop it.
        if (! isOffered (kind) && ! ticked)
            continue;

        // The last Layer stays: a Lane is never empty.
        const auto enabled = ! ticked || lane.layers.size() > 1;
        menu.addItem (addChoice ([=] (const Layout& l)
                                 { return ticked ? l.withLayerRemoved (laneIndex, kind) : l.withLayerAdded (laneIndex, kind); }),
                      describeLayer (kind), enabled, ticked);
    }

    menu.addSeparator();
    menu.addSubMenu ("Add Lane above", addAbove);
    menu.addSubMenu ("Add Lane below", addBelow);
    menu.addSeparator();
    menu.addItem (addChoice ([=] (const Layout& l) { return l.withLaneMovedUp (laneIndex); }), "Move up", laneIndex > 0);
    menu.addItem (addChoice ([=] (const Layout& l) { return l.withLaneMovedDown (laneIndex); }), "Move down", laneIndex + 1 < numLanes);
    menu.addSeparator();
    menu.addItem (addChoice ([=] (const Layout& l) { return l.withLaneRemoved (laneIndex); }), "Remove Lane", numLanes > 1);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuButton), [safeThis = juce::Component::SafePointer (this), choices, layoutAtOpen = layout] (int result)
                        {
                            if (result > 0 && safeThis != nullptr)
                                safeThis->applyLaneMenuChoice (layoutAtOpen, choices[(size_t) result - 1] (layoutAtOpen));
                        });
}

void LanesView::applyLaneMenuChoice (const Layout& layoutAtOpen, const Layout& newLayout)
{
    // The Layout may have changed while the menu was open (Reset Layout, say), and the choice was made for the
    // Lanes the performer saw.
    if (layout != layoutAtOpen || ! layoutEditable || newLayout == layoutAtOpen)
        return;

    setLayout (newLayout);
    notifyLayoutChanged();
}

void LanesView::notifyLayoutChanged()
{
    if (onLayoutChanged != nullptr)
        onLayoutChanged (layout);
}

void LanesView::mouseMove (const juce::MouseEvent& event)
{
    setMouseCursor (dividerAt (event.position.y).has_value() ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
}

void LanesView::mouseDown (const juce::MouseEvent& event)
{
    if (event.mods.isPopupMenu())
        return; // a context click does nothing: the Lane menu opens only from its menu button (ADR-0009)

    if (const auto divider = dividerAt (event.position.y))
    {
        dividerDrag = DividerDrag { *divider, layout, event.position.y };
        return; // never seeks
    }

    if (onSeek == nullptr || getWidth() <= 0)
        return;

    if (const auto time = lanes.timeAt (fractionAtX (event.position.x)))
        onSeek (*time);
}

void LanesView::mouseDrag (const juce::MouseEvent& event)
{
    if (! dividerDrag.has_value())
        return;

    applyLayout (dividerDrag->layoutAtStart.withDividerDragged (getLanesHeight(), dividerDrag->dividerIndex,
                                                                juce::roundToInt (event.position.y - dividerDrag->startY), minimumLaneHeight));
}

void LanesView::mouseUp (const juce::MouseEvent& event)
{
    if (! dividerDrag.has_value())
        return;

    endDividerDrag();
    mouseMove (event); // the mouse may have left the divider's grab area, held back by the minimum height
}

void LanesView::mouseWheelMove (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (! canZoom() || dividerDrag.has_value()) // dragging a divider never zooms or scrolls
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
    if (dividerDrag.has_value())
        return;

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
    const auto heights = layout.getLaneHeights (getLanesHeight());

    for (size_t i = 0; i < laneList.size(); ++i)
    {
        laneList[i]->setBounds (area.removeFromTop (heights[i]));
        area.removeFromTop (dividerHeight);
    }

    // Keeps the Visible Range, re-applying the deepest limit to the new width; the Playhead moves with the width.
    // Zoom is updated too, for when the Lanes were rebuilt from a new Layout.
    paintedPlayhead.reset();
    change ([this] (Lanes&) { updateCanZoom(); });
}
} // namespace diffuscore
