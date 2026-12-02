#pragma once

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

/** One Lane of a Layout: its share of the height, relative to the other Lanes', and its Layers in drawing order:
    the first is drawn first, at the bottom, and each next one over it. */
struct LaneLayout
{
    int heightShare = 1;
    std::vector<LayerKind> layers;

    /** Whether this Lane draws a Layer of this kind. */
    bool has (LayerKind kind) const;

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
        in each Lane, a positive height share and at least one Layer, each kind at most once, with the
        Spectrogram (opaque), if there, as the bottom Layer. The same kind may appear in several Lanes. */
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

    /** This Layout with a Layer of this kind added to the Lane at laneIndex: a Waveform Layer on top of the Lane's
        Layers, the Spectrogram at the bottom (it is opaque). Unchanged if the Lane already has it, or if there is
        no Lane at laneIndex. */
    Layout withLayerAdded (size_t laneIndex, LayerKind kind) const;

    /** This Layout without the Layer of this kind in the Lane at laneIndex, its other Layers keeping their order.
        Unchanged when it is the Lane's only Layer (a Lane always has one), when the Lane does not have it, or if
        there is no Lane at laneIndex. */
    Layout withLayerRemoved (size_t laneIndex, LayerKind kind) const;

    bool operator== (const Layout&) const = default;

private:
    explicit Layout (std::vector<LaneLayout> lanesTopToBottom);

    std::vector<LaneLayout> lanes;
};
} // namespace diffuscore
