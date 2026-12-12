#include "Layout.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <numeric>

namespace diffuscore
{
namespace
{
// How far past the Lane's bottom a Layer may reach by rounding alone, in shares of the Lane's height.
constexpr double shareTolerance = 1e-9;

/** Whether this Layer keeps the rules of every Layout (see Layout::make()). */
bool isValid (const LayerLayout& layer)
{
    // Written so that NaN fails every test.
    const auto isInsideItsLane = layer.top >= 0.0 && layer.height > 0.0 && layer.top + layer.height <= 1.0 + shareTolerance;
    const auto opacityIsInRange = layer.opacity >= 0.0 && layer.opacity <= 1.0;
    const auto hasItsColours = layer.colours.size() == getDefaultColours (layer.kind).size()
                               && std::all_of (layer.colours.begin(), layer.colours.end(), [] (ArgbColour colour) { return (colour >> 24) == 0xff; });
    return isInsideItsLane && opacityIsInRange && hasItsColours;
}

/** The Layer of this kind among these, or their end. */
template <typename Layers>
auto findLayer (Layers& layers, LayerKind kind)
{
    return std::find_if (layers.begin(), layers.end(), [kind] (const auto& layer) { return layer.kind == kind; });
}

bool isValid (const LaneLayout& lane)
{
    if (lane.heightShare <= 0)
        return false;

    const auto kinds = lane.getKinds();

    for (auto it = kinds.begin(); it != kinds.end(); ++it)
        if (std::find (std::next (it), kinds.end(), *it) != kinds.end())
            return false;

    return std::all_of (lane.layers.begin(), lane.layers.end(), [] (const auto& layer) { return isValid (layer); });
}

/** The same Lanes with their shares divided by their greatest common divisor: the same heights, in smaller
    numbers, so doubling them to split one stays far from overflowing. */
std::vector<LaneLayout> withSmallestShares (std::vector<LaneLayout> lanes)
{
    auto divisor = 0;

    for (const auto& lane : lanes)
        divisor = std::gcd (divisor, lane.heightShare);

    if (divisor > 1)
        for (auto& lane : lanes)
            lane.heightShare /= divisor;

    return lanes;
}
} // namespace

Layout::Layout (std::vector<LaneLayout> lanesTopToBottom)
    : lanes (std::move (lanesTopToBottom))
{
}

bool LaneLayout::has (LayerKind kind) const
{
    return findLayer (layers, kind) != layers.end();
}

std::vector<LayerKind> LaneLayout::getKinds() const
{
    std::vector<LayerKind> kinds;

    for (const auto& layer : layers)
        kinds.push_back (layer.kind);

    return kinds;
}

PixelSpan LayerLayout::getPixelSpan (int laneHeight) const
{
    // Each edge rounded on its own, so the rows depend only on the place; clamped, as a valid place may reach past
    // the bottom by rounding alone.
    const auto rows = std::max (0, laneHeight);
    const auto rowAt = [rows] (double share) { return std::clamp ((int) std::lround (share * rows), 0, rows); };
    const auto topRow = rowAt (top);
    return { topRow, std::max (0, rowAt (top + height) - topRow) };
}

std::vector<ArgbColour> getDefaultColours (LayerKind kind)
{
    constexpr ArgbColour left = 0xff5ec8f0, right = 0xfff0a35e;

    switch (kind)
    {
        case LayerKind::waveform: return { left, right };
        case LayerKind::waveformLeft: return { left };
        case LayerKind::waveformRight: return { right };
        case LayerKind::spectrogram: return {};
    }

    return {};
}

ArgbColour LayerLayout::getChannelColour (int channel) const
{
    if (colours.empty())
        return 0xff000000; // not a Waveform

    return colours[(size_t) std::clamp (channel, 0, (int) colours.size() - 1)];
}

std::optional<int> getSingleChannel (LayerKind kind, int numChannels)
{
    switch (kind)
    {
        case LayerKind::waveformLeft: return 0;
        case LayerKind::waveformRight: return numChannels >= 2 ? 1 : 0;
        case LayerKind::waveform:
        case LayerKind::spectrogram: return std::nullopt;
    }

    return std::nullopt;
}

const Layout& Layout::getDefault()
{
    static const Layout layout { { { 1, { LayerKind::waveform } }, { 3, { LayerKind::spectrogram } } } };
    return layout;
}

std::optional<Layout> Layout::make (std::vector<LaneLayout> lanesTopToBottom)
{
    // Never empty, so there is always a Playhead to read and somewhere to click to seek (ADR-0010); a Lane may
    // hold no Layers, but some Lane holds one.
    const auto hasALayer = std::any_of (lanesTopToBottom.begin(), lanesTopToBottom.end(), [] (const auto& lane) { return ! lane.layers.empty(); });

    if (! hasALayer || ! std::all_of (lanesTopToBottom.begin(), lanesTopToBottom.end(), [] (const auto& lane) { return isValid (lane); }))
        return std::nullopt;

    return Layout { std::move (lanesTopToBottom) };
}

std::vector<int> Layout::getLaneHeights (int totalHeight) const
{
    // Each Lane takes its share of what the Lanes above it left, so the last one takes whatever remains.
    std::vector<int> heights;
    std::int64_t heightLeft = std::max (0, totalHeight);
    std::int64_t sharesLeft = 0; // 64 bits, as the height times a share may not fit in an int

    for (const auto& lane : lanes)
        sharesLeft += lane.heightShare;

    for (const auto& lane : lanes)
    {
        const auto height = heightLeft * lane.heightShare / sharesLeft;
        heights.push_back ((int) height);
        heightLeft -= height;
        sharesLeft -= lane.heightShare;
    }

    return heights;
}

Layout Layout::withLanes (std::vector<LaneLayout> lanesTopToBottom) const
{
    auto changed = *this;
    changed.lanes = std::move (lanesTopToBottom);
    return changed;
}

Layout Layout::withAmplitudeScale (AmplitudeScale scale) const
{
    auto changed = *this;
    changed.amplitudeScale = scale;
    return changed;
}

Layout Layout::withDecibelFloor (DecibelFloor floor) const
{
    auto changed = *this;
    changed.decibelFloor = floor;
    return changed;
}

Layout Layout::withFrequencyScale (FrequencyScale scale) const
{
    auto changed = *this;
    changed.frequencyScale = scale;
    return changed;
}

Layout Layout::withDividerDragged (int totalHeight, size_t dividerIndex, int distance, int minimumHeight) const
{
    if (dividerIndex + 1 >= lanes.size())
        return *this;

    auto heights = getLaneHeights (totalHeight);
    auto& above = heights[dividerIndex];
    auto& below = heights[dividerIndex + 1];

    // A Lane already shorter than the minimum, in a window too small for every Lane to have it, may grow
    // but not shrink further.
    const auto moved = std::clamp (distance, std::min (0, minimumHeight - above), std::max (0, below - minimumHeight));
    // Unchanged otherwise: rounding the shares to the heights would lose precision in a small window for nothing.
    if (moved == 0)
        return *this;

    above += moved;
    below -= moved;

    // The heights on screen become the shares, so every other Lane keeps its height exactly; a Lane squeezed to
    // nothing in a small window keeps the smallest share, as every share must be positive.
    auto resized = lanes;

    for (size_t i = 0; i < resized.size(); ++i)
        resized[i].heightShare = std::max (1, heights[i]);

    return withLanes (std::move (resized));
}

Layout Layout::withLaneAdded (size_t neighbourIndex, LanePosition position, std::optional<LayerKind> layer) const
{
    if (neighbourIndex >= lanes.size())
        return *this;

    auto added = lanes;

    // An odd share has no exact half, so every share doubles first, keeping the proportions; unless that would
    // overflow, when the halves differ by one share in a huge total (and a share of 1 is not split at all).
    const auto canDouble = std::all_of (added.begin(), added.end(), [] (const auto& lane)
                                        { return lane.heightShare <= std::numeric_limits<int>::max() / 2; });

    if (added[neighbourIndex].heightShare % 2 != 0 && canDouble)
        for (auto& lane : added)
            lane.heightShare *= 2;

    auto& neighbour = added[neighbourIndex];
    const auto half = std::max (1, neighbour.heightShare / 2);
    neighbour.heightShare = std::max (1, neighbour.heightShare - half);

    const auto at = added.begin() + (std::ptrdiff_t) neighbourIndex + (position == LanePosition::below ? 1 : 0);
    LaneLayout lane { half, {} };

    if (layer.has_value())
        lane.layers.emplace_back (*layer);

    added.insert (at, std::move (lane));
    return withLanes (withSmallestShares (std::move (added)));
}

Layout Layout::withLaneMovedUp (size_t laneIndex) const
{
    if (laneIndex == 0 || laneIndex >= lanes.size())
        return *this;

    auto moved = lanes;
    std::swap (moved[laneIndex - 1], moved[laneIndex]);
    return withLanes (std::move (moved));
}

Layout Layout::withLaneMovedDown (size_t laneIndex) const
{
    return laneIndex + 1 < lanes.size() ? withLaneMovedUp (laneIndex + 1) : *this;
}

Layout Layout::withLaneRemoved (size_t laneIndex) const
{
    if (laneIndex >= lanes.size())
        return *this;

    auto removed = lanes;
    removed.erase (removed.begin() + (std::ptrdiff_t) laneIndex);
    // Unchanged if that leaves no Lane, or no Layer.
    const auto valid = make (withSmallestShares (std::move (removed)));
    return valid.has_value() ? withLanes (valid->lanes) : *this;
}

Layout Layout::withLayerAdded (size_t laneIndex, LayerKind kind) const
{
    if (laneIndex >= lanes.size() || lanes[laneIndex].has (kind))
        return *this;

    auto added = lanes;
    added[laneIndex].layers.push_back (LayerLayout { kind }); // full height, on top (ADR-0009)
    return withLanes (std::move (added));
}

Layout Layout::withLayerRemoved (size_t laneIndex, LayerKind kind) const
{
    if (laneIndex >= lanes.size() || ! lanes[laneIndex].has (kind))
        return *this;

    auto removed = lanes;
    auto& layers = removed[laneIndex].layers;
    layers.erase (findLayer (layers, kind));
    // A Lane may be left empty, but unchanged if that leaves no Layer in the Layout (ADR-0010).
    const auto valid = make (std::move (removed));
    return valid.has_value() ? withLanes (valid->lanes) : *this;
}

Layout Layout::withLayerChanged (size_t laneIndex, LayerKind kind, const std::function<void (LayerLayout&)>& change) const
{
    if (laneIndex >= lanes.size() || ! lanes[laneIndex].has (kind))
        return *this;

    auto changed = lanes;
    auto& layers = changed[laneIndex].layers;
    change (*findLayer (layers, kind));
    return withLanes (std::move (changed));
}

Layout Layout::withLayerMoved (size_t laneIndex, LayerKind kind, int laneHeight, int distance) const
{
    if (laneHeight <= 0)
        return *this;

    return withLayerChanged (laneIndex, kind, [&] (LayerLayout& layer)
                             { layer.top = std::clamp (layer.top + (double) distance / laneHeight, 0.0, std::max (0.0, 1.0 - layer.height)); });
}

Layout Layout::withLayerResized (size_t laneIndex, LayerKind kind, int laneHeight, int distance, int minimumHeight) const
{
    if (laneHeight <= 0)
        return *this;

    return withLayerChanged (laneIndex, kind, [&] (LayerLayout& layer)
                             {
                                 const auto highest = 1.0 - layer.top;
                                 const auto lowest = std::min ({ layer.height, (double) minimumHeight / laneHeight, highest });
                                 layer.height = std::clamp (layer.height + (double) distance / laneHeight, lowest, highest);
                             });
}

Layout Layout::withLayerBroughtForward (size_t laneIndex, LayerKind kind) const
{
    if (laneIndex >= lanes.size())
        return *this;

    const auto& layers = lanes[laneIndex].layers;
    const auto found = findLayer (layers, kind);

    if (found == layers.end() || std::next (found) == layers.end())
        return *this;

    auto changed = lanes;
    auto& changedLayers = changed[laneIndex].layers;
    const auto index = std::distance (layers.begin(), found);
    std::swap (changedLayers[(size_t) index], changedLayers[(size_t) index + 1]);
    return withLanes (std::move (changed));
}

Layout Layout::withLayerSentBackward (size_t laneIndex, LayerKind kind) const
{
    if (laneIndex >= lanes.size())
        return *this;

    // Sending it backward is bringing the one under it forward.
    const auto& layers = lanes[laneIndex].layers;
    const auto found = findLayer (layers, kind);

    if (found == layers.end() || found == layers.begin())
        return *this;

    return withLayerBroughtForward (laneIndex, std::prev (found)->kind);
}

Layout Layout::withLayerOpacity (size_t laneIndex, LayerKind kind, double opacity) const
{
    if (std::isnan (opacity))
        return *this;

    return withLayerChanged (laneIndex, kind, [opacity] (LayerLayout& layer) { layer.opacity = std::clamp (opacity, 0.0, 1.0); });
}

Layout Layout::withLayerColour (size_t laneIndex, LayerKind kind, size_t colourIndex, ArgbColour colour) const
{
    if (colourIndex >= getDefaultColours (kind).size())
        return *this;

    return withLayerChanged (laneIndex, kind, [=] (LayerLayout& layer) { layer.colours[colourIndex] = colour | 0xff000000; });
}
} // namespace diffuscore
