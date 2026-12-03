#pragma once

#include <functional>
#include <optional>
#include <vector>

namespace diffuscore
{
/** One display a Lane can draw. */
enum class LayerKind
{
    /** The Waveform of every Channel. */
    waveform,
    /** The Waveform of L alone, drawn like mono (the Mono Channel for a mono Source). */
    waveformLeft,
    /** The Waveform of R alone, drawn like mono (the Mono Channel for a mono Source). */
    waveformRight,
    /** The Spectrogram, both Channels added. */
    spectrogram
};

/** The one Channel a Layer of this kind shows, for a Source of this many Channels: L (0) or R (1) for the
    Waveform of L or of R, or the Mono Channel (0) for either on a mono Source; none for a Layer that does not
    show a single Channel. */
std::optional<int> getSingleChannel (LayerKind kind, int numChannels);

/** A span of pixel rows, from the top of the area it lies in. */
struct PixelSpan
{
    int top = 0;
    int height = 0;

    bool operator== (const PixelSpan&) const = default;
};

/** One Layer of a Lane: its kind, and its place in the Lane as shares of the Lane's height, from 0 at the Lane's top
    to 1 at its bottom, so it scales with the Lane. It always spans the Lane's full width (ADR-0009). */
struct LayerLayout
{
    /** A Layer of this kind at this place; by default, the Lane's full height. */
    LayerLayout (LayerKind kindToDraw, double topShare = 0.0, double heightShare = 1.0)
        : kind (kindToDraw), top (topShare), height (heightShare)
    {
    }

    LayerKind kind;
    double top;
    double height;

    /** The rows this Layer covers in a Lane of this height in pixels: always inside the Lane, and the same rows
        for the same place, however it was reached. */
    PixelSpan getPixelSpan (int laneHeight) const;

    bool operator== (const LayerLayout&) const = default;
};

/** One Lane of a Layout: its share of the height, relative to the other Lanes', and its Layers in drawing order:
    the first is drawn first, at the bottom, and each next one over it. */
struct LaneLayout
{
    int heightShare = 1;
    std::vector<LayerLayout> layers;

    /** Whether this Lane draws a Layer of this kind. */
    bool has (LayerKind kind) const;

    /** The kinds of its Layers, in drawing order. */
    std::vector<LayerKind> getKinds() const;

    bool operator== (const LaneLayout&) const = default;
};

/** Where a new Lane goes, next to the Lane it is added beside. */
enum class LanePosition
{
    above,
    below
};

/** The performer's arrangement of the Lanes, top to bottom (ADR-0008). Always valid: see make(). */
class Layout
{
public:
    /** A Waveform Lane above a Spectrogram Lane, at 1:3. */
    static const Layout& getDefault();

    /** A Layout of these Lanes, top to bottom, or none if they break a rule of every Layout: at least one Lane;
        in each Lane, a positive height share and at least one Layer, each kind at most once, in any order, each
        inside the Lane with a positive height. The same kind may appear in several Lanes. */
    static std::optional<Layout> make (std::vector<LaneLayout> lanesTopToBottom);

    /** The Lanes, top to bottom. */
    const std::vector<LaneLayout>& getLanes() const noexcept { return lanes; }

    /** The height of each Lane, top to bottom, when they share this total height (in pixels, not counting the
        dividers) by their height shares. Adds up to the total height exactly. */
    std::vector<int> getLaneHeights (int totalHeight) const;

    /** This Layout after dragging the divider below the Lane at dividerIndex (top is 0) by this distance, down
        when positive, with the Lanes sharing this total height as in getLaneHeights(). Height moves only between
        the two Lanes beside the divider, and stops where either would be shorter than minimumHeight; the
        other Lanes keep their heights. The heights stay proportions: they scale with the total height. */
    Layout withDividerDragged (int totalHeight, size_t dividerIndex, int distance, int minimumHeight) const;

    /** This Layout with a new Lane of this one Layer added above or below the Lane at neighbourIndex (top is 0),
        taking half that Lane's height, which keeps the other half; the other Lanes keep theirs. Unchanged if there
        is no Lane at neighbourIndex. */
    Layout withLaneAdded (size_t neighbourIndex, LanePosition position, LayerKind layer) const;

    /** This Layout with the Lane at laneIndex swapped with the one above it, each keeping its height and Layers;
        unchanged for the top Lane, or if there is no Lane at laneIndex. */
    Layout withLaneMovedUp (size_t laneIndex) const;

    /** This Layout with the Lane at laneIndex swapped with the one below it, each keeping its height and Layers;
        unchanged for the bottom Lane, or if there is no Lane at laneIndex. */
    Layout withLaneMovedDown (size_t laneIndex) const;

    /** This Layout without the Lane at laneIndex, the others sharing its height by their own shares; unchanged
        when it is the only Lane (a Layout always has one), or if there is no Lane at laneIndex. */
    Layout withLaneRemoved (size_t laneIndex) const;

    /** This Layout with a Layer of this kind added to the Lane at laneIndex, at the Lane's full height, drawn on top
        of the Lane's Layers. Unchanged if the Lane already has it, or if there is no Lane at laneIndex. */
    Layout withLayerAdded (size_t laneIndex, LayerKind kind) const;

    /** This Layout without the Layer of this kind in the Lane at laneIndex, its other Layers keeping their order.
        Unchanged when it is the Lane's only Layer (a Lane always has one), when the Lane does not have it, or if
        there is no Lane at laneIndex. */
    Layout withLayerRemoved (size_t laneIndex, LayerKind kind) const;

    /** This Layout after moving the Layer of this kind in the Lane at laneIndex by this distance in pixels, down
        when positive, in a Lane this many pixels high; its height stays, and it stops at the Lane's edges.
        Unchanged if there is no such Layer, or the Lane has no height. */
    Layout withLayerMoved (size_t laneIndex, LayerKind kind, int laneHeight, int distance) const;

    /** This Layout after resizing the Layer of this kind in the Lane at laneIndex by this distance in pixels, taller
        when positive, in a Lane this many pixels high; its top stays, and it stops where it would be shorter than
        minimumHeight or reach past the Lane's bottom. A Layer already shorter than minimumHeight (in a small
        window) may grow but not shrink. Unchanged if there is no such Layer, or the Lane has no height. */
    Layout withLayerResized (size_t laneIndex, LayerKind kind, int laneHeight, int distance, int minimumHeight) const;

    /** This Layout with the Layer of this kind in the Lane at laneIndex drawn one step later, over the Layer that
        was drawn after it, each keeping its place. Unchanged for the top Layer, or if there is no such Layer. */
    Layout withLayerBroughtForward (size_t laneIndex, LayerKind kind) const;

    /** This Layout with the Layer of this kind in the Lane at laneIndex drawn one step earlier, under the Layer that
        was drawn before it, each keeping its place. Unchanged for the bottom Layer, or if there is no such Layer. */
    Layout withLayerSentBackward (size_t laneIndex, LayerKind kind) const;

    bool operator== (const Layout&) const = default;

private:
    explicit Layout (std::vector<LaneLayout> lanesTopToBottom);

    /** This Layout after this change to the Layer of this kind in the Lane at laneIndex, or unchanged if there is
        no such Layer. The change must leave the Layer valid. */
    Layout withLayerChanged (size_t laneIndex, LayerKind kind, const std::function<void (LayerLayout&)>& change) const;

    std::vector<LaneLayout> lanes;
};
} // namespace diffuscore
