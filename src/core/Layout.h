#pragma once

#include "AmplitudeScale.h"
#include "FrequencyScale.h"

#include <cstdint>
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

/** A colour as 0xAARRGGBB, as juce::Colour takes it. A Layer's colours are opaque; its opacity is its own. */
using ArgbColour = std::uint32_t;

/** The colours a Layer of this kind starts with, as LayerLayout::colours holds them: for the Waveform of every
    Channel, L's (also the Mono Channel's) then R's; for Waveform L or R, that Channel's; none for the Spectrogram. */
std::vector<ArgbColour> getDefaultColours (LayerKind kind);

/** One Layer of a Lane: its kind; its place in the Lane as shares of the Lane's height, from 0 at the Lane's top
    to 1 at its bottom, so it scales with the Lane (it always spans the Lane's full width, ADR-0009); its opacity; and
    its colours. */
struct LayerLayout
{
    /** A Layer of this kind at this place, opaque, in its default colours; by default, at the Lane's full height. */
    LayerLayout (LayerKind kindToDraw, double topShare = 0.0, double heightShare = 1.0)
        : kind (kindToDraw), top (topShare), height (heightShare), colours (getDefaultColours (kindToDraw))
    {
    }

    LayerKind kind;
    double top;
    double height;
    /** From 0 (not seen) to 1 (opaque): the whole Layer, labels included, is drawn at it. */
    double opacity = 1.0;
    /** As many as getDefaultColours() gives for the kind, in the same order. */
    std::vector<ArgbColour> colours;

    /** The colour this Layer draws this Channel in (0 is L or the Mono Channel, 1 is R): for the Waveform of every
        Channel, L's colour or R's; for Waveform L or R, its one colour, whichever Channel it shows. Only for the
        Waveform's kinds. */
    ArgbColour getChannelColour (int channel) const;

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

/** A Score's arrangement of its picture of the Source (ADR-0010): the Lanes, top to bottom, and the scales that
    shape what their Layers draw (the Amplitude scale, Decibel floor and Frequency scale). Always valid: see make(). */
class Layout
{
public:
    /** The factory default: a Waveform Lane above a Spectrogram Lane, at 1:3, with the Linear Amplitude scale, a
        Decibel floor of −60 dBFS and the Mel Frequency scale. */
    static const Layout& getDefault();

    /** A Layout of these Lanes, top to bottom, with the default scales, or none if they break a rule of every Layout: at least one Lane;
        at least one Layer, in any Lane; in each Lane, a positive height share and any number of Layers (none leaves
        a blank band), each kind at most once, in any order, each
        inside the Lane with a positive height, an opacity from 0 to 1 and as many colours as its kind has, all
        opaque. The same kind may appear in several Lanes. */
    static std::optional<Layout> make (std::vector<LaneLayout> lanesTopToBottom);

    /** The Lanes, top to bottom. */
    const std::vector<LaneLayout>& getLanes() const noexcept { return lanes; }

    /** How the Waveform maps amplitude to height, in every Layer that shows it. */
    AmplitudeScale getAmplitudeScale() const noexcept { return amplitudeScale; }

    /** The quietest level the Waveform shows with the Decibel Amplitude scale. */
    DecibelFloor getDecibelFloor() const noexcept { return decibelFloor; }

    /** How the Spectrogram maps frequency to height, in every Layer that shows it. */
    FrequencyScale getFrequencyScale() const noexcept { return frequencyScale; }

    /** This Layout with this Amplitude scale, the Lanes unchanged. */
    Layout withAmplitudeScale (AmplitudeScale scale) const;

    /** This Layout with this Decibel floor, the Lanes unchanged. */
    Layout withDecibelFloor (DecibelFloor floor) const;

    /** This Layout with this Frequency scale, the Lanes unchanged. */
    Layout withFrequencyScale (FrequencyScale scale) const;

    /** The height of each Lane, top to bottom, when they share this total height (in pixels, not counting the
        dividers) by their height shares. Adds up to the total height exactly. */
    std::vector<int> getLaneHeights (int totalHeight) const;

    /** This Layout after dragging the divider below the Lane at dividerIndex (top is 0) by this distance, down
        when positive, with the Lanes sharing this total height as in getLaneHeights(). Height moves only between
        the two Lanes beside the divider, and stops where either would be shorter than minimumHeight; the
        other Lanes keep their heights. The heights stay proportions: they scale with the total height. */
    Layout withDividerDragged (int totalHeight, size_t dividerIndex, int distance, int minimumHeight) const;

    /** This Layout with a new Lane of this one Layer, or empty for none, added above or below the Lane at
        neighbourIndex (top is 0), taking half that Lane's height, which keeps the other half; the other Lanes keep
        theirs. Unchanged if there is no Lane at neighbourIndex. */
    Layout withLaneAdded (size_t neighbourIndex, LanePosition position, std::optional<LayerKind> layer) const;

    /** This Layout with the Lane at laneIndex swapped with the one above it, each keeping its height and Layers;
        unchanged for the top Lane, or if there is no Lane at laneIndex. */
    Layout withLaneMovedUp (size_t laneIndex) const;

    /** This Layout with the Lane at laneIndex swapped with the one below it, each keeping its height and Layers;
        unchanged for the bottom Lane, or if there is no Lane at laneIndex. */
    Layout withLaneMovedDown (size_t laneIndex) const;

    /** This Layout without the Lane at laneIndex, the others sharing its height by their own shares; unchanged
        when it is the only Lane, or the only one with Layers (a Layout always has a Layer), or if there is no Lane at
        laneIndex. */
    Layout withLaneRemoved (size_t laneIndex) const;

    /** This Layout with a Layer of this kind added to the Lane at laneIndex, at the Lane's full height, drawn on top
        of the Lane's Layers. Unchanged if the Lane already has it, or if there is no Lane at laneIndex. */
    Layout withLayerAdded (size_t laneIndex, LayerKind kind) const;

    /** This Layout without the Layer of this kind in the Lane at laneIndex, its other Layers keeping their order.
        Removing a Lane's only Layer leaves it empty. Unchanged when it is the only Layer of the whole Layout (a
        Layout always has one), when the Lane does not have it, or if there is no Lane at laneIndex. */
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

    /** This Layout with the Layer of this kind in the Lane at laneIndex drawn at this opacity, stopping at 0 and 1.
        Unchanged for NaN, or if there is no such Layer. */
    Layout withLayerOpacity (size_t laneIndex, LayerKind kind, double opacity) const;

    /** This Layout with colour colourIndex of the Layer of this kind in the Lane at laneIndex (as LayerLayout::colours
        orders them) set to this colour, made opaque. Unchanged if the Layer has no such colour, or there is no such
        Layer. */
    Layout withLayerColour (size_t laneIndex, LayerKind kind, size_t colourIndex, ArgbColour colour) const;

    bool operator== (const Layout&) const = default;

private:
    explicit Layout (std::vector<LaneLayout> lanesTopToBottom);

    /** This Layout with these Lanes instead, keeping its scales. The Lanes must keep the rules of make(). */
    Layout withLanes (std::vector<LaneLayout> lanesTopToBottom) const;

    /** This Layout after this change to the Layer of this kind in the Lane at laneIndex, or unchanged if there is
        no such Layer. The change must leave the Layer valid. */
    Layout withLayerChanged (size_t laneIndex, LayerKind kind, const std::function<void (LayerLayout&)>& change) const;

    std::vector<LaneLayout> lanes;
    AmplitudeScale amplitudeScale = AmplitudeScale::linear;
    DecibelFloor decibelFloor = DecibelFloor::minus60;
    FrequencyScale frequencyScale = FrequencyScale::mel;
};
} // namespace diffuscore
