#pragma once

#include "Lane.h"

#include <Lanes.h>

namespace diffuscore
{
/** The Lanes, stacked top to bottom, sharing one Visible Range, Follow and Playhead (ADR-0007, core Lanes).
    Draws the Playhead across every Lane, and handles the mouse over all of them: a click reports where in the
    Source it landed through onSeek.

    Zoom and scroll become available once a Lane that makes zoom available can draw, starting from the whole Source: Ctrl/Cmd + wheel
    and pinch zoom around the mouse; horizontal scroll and Shift + wheel move the Visible Range. Until then,
    the Playhead and clicks map over the whole Source.

    On Linux, JUCE delivers neither horizontal scroll nor pinch (ADR-0005): there, Ctrl + wheel (or
    Ctrl + two-finger scroll) zooms and Shift + wheel moves; the handlers below still serve macOS and Windows.

    Follow keeps the Playhead in view as it moves, by page turn or continuous scrolling (setFollowStyle()). It is
    on for every new Source; any scroll or zoom by hand (here, or through the zoom and move functions below)
    switches it off. */
class LanesView final : public juce::Component
{
public:
    LanesView();
    ~LanesView() override;

    /** Adds a Lane below the others, under a thin divider. It must outlive this LanesView.
        heightShare: its share of the height, relative to the other Lanes' shares.
        makesZoomAvailable: whether zoom becomes available once this Lane can draw (for now, only the
        Spectrogram Lane's does, so the deepest Zoom is never reached before the Spectrogram is shown). */
    void addLane (Lane& lane, int heightShare, bool makesZoomAvailable);

    /** Shows this Source in every Lane, or clears them when nullptr. Each Lane stops its work on the previous
        Source first, so call setSource (nullptr) before destroying the Source shown. */
    void setSource (const Source* source);

    /** Moves the Playhead to this time in the Source, in seconds, or hides it.
        It is also hidden while outside the Visible Range; with Follow on, the Visible Range moves to show it. */
    void setPlayhead (std::optional<double> secondsInSource);

    /** Called on a click with the time in the Source under the mouse, in seconds. */
    std::function<void (double secondsInSource)> onSeek;

    /** The Visible Range (the whole Source until zoom is available), or none without a Source. */
    const std::optional<VisibleRange>& getVisibleRange() const noexcept { return lanes.getVisibleRange(); }

    /** Called whenever the Visible Range changes: on a new Source, zoom, scroll, Follow or resize. */
    std::function<void()> onVisibleRangeChanged;

    bool isFollowing() const noexcept { return lanes.isFollowing(); }

    /** Switches Follow on, bringing the Playhead into view at once, or off. */
    void setFollowing (bool shouldFollow);

    /** Chooses how Follow moves the Visible Range, and where the Playhead stays across the width with
        continuous scrolling; takes effect at once, even during playback. */
    void setFollowStyle (FollowStyle style, double playheadFraction);

    /** Called when Follow switches on or off, including when a scroll or zoom by hand switches it off. */
    std::function<void()> onFollowingChanged;

    bool canZoom() const noexcept { return lanes.canZoom(); }

    /** Called when zoom becomes available, or stops being available. */
    std::function<void()> onCanZoomChanged;

    /** Zooms in by this factor (below 1 zooms out) around the Playhead, or around the centre of the
        Visible Range when the Playhead is outside it. Does nothing until zoom is available. */
    void zoomAroundPlayhead (double factor);

    void zoomOutToWholeSource();

    /** Moves the Visible Range, keeping its length, so it starts at this time (stopping at the ends of the
        Source), as scrolling by hand does. Does nothing until zoom is available. */
    void moveVisibleRangeTo (double startSeconds);

    void paint (juce::Graphics& g) override;
    void paintOverChildren (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseWheelMove (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;
    void mouseMagnify (const juce::MouseEvent& event, float scaleFactor) override;

private:
    /** Applies a change to the shared state, then tells the Lanes and listeners what it changed. */
    void change (const std::function<void (Lanes&)>& changeLanes);
    void updateWidths();
    void updateCanZoom();
    double fractionAtX (float x) const noexcept;
    juce::Rectangle<int> playheadArea (std::optional<double> fraction) const;

    struct LaneInView
    {
        Lane* lane = nullptr;
        int heightShare = 1;
        bool makesZoomAvailable = false;
    };

    Lanes lanes;
    std::vector<LaneInView> laneList; // top to bottom
    // What the Lanes and listeners were last told, so they hear only of changes.
    std::optional<VisibleRange> notifiedRange;
    std::optional<double> paintedPlayhead; // as a fraction of the width
    bool notifiedFollowing = true;
    bool notifiedCanZoom = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LanesView)
};
} // namespace diffuscore
