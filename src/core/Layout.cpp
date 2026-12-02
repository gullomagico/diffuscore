#include "Layout.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <numeric>

namespace diffuscore
{
namespace
{
bool isValid (const LaneLayout& lane)
{
    if (lane.heightShare <= 0 || lane.layers.empty())
        return false;

    for (auto it = lane.layers.begin(); it != lane.layers.end(); ++it)
        if (std::find (std::next (it), lane.layers.end(), *it) != lane.layers.end())
            return false;

    // Opaque, so it would hide any Layer drawn before it.
    const auto spectrogram = std::find (lane.layers.begin(), lane.layers.end(), LayerKind::spectrogram);
    return spectrogram == lane.layers.end() || spectrogram == lane.layers.begin();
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
    return std::find (layers.begin(), layers.end(), kind) != layers.end();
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
    // Never empty, so there is always a Playhead to read and somewhere to click to seek (ADR-0008).
    if (lanesTopToBottom.empty() || ! std::all_of (lanesTopToBottom.begin(), lanesTopToBottom.end(), isValid))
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

    return Layout { std::move (resized) };
}

Layout Layout::withLaneAdded (size_t neighbourIndex, LanePosition position, LayerKind layer) const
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
    added.insert (at, LaneLayout { half, { layer } });
    return Layout { withSmallestShares (std::move (added)) };
}

Layout Layout::withLaneMovedUp (size_t laneIndex) const
{
    if (laneIndex == 0 || laneIndex >= lanes.size())
        return *this;

    auto moved = lanes;
    std::swap (moved[laneIndex - 1], moved[laneIndex]);
    return Layout { std::move (moved) };
}

Layout Layout::withLaneMovedDown (size_t laneIndex) const
{
    return laneIndex + 1 < lanes.size() ? withLaneMovedUp (laneIndex + 1) : *this;
}

Layout Layout::withLaneRemoved (size_t laneIndex) const
{
    if (lanes.size() <= 1 || laneIndex >= lanes.size())
        return *this;

    auto removed = lanes;
    removed.erase (removed.begin() + (std::ptrdiff_t) laneIndex);
    return Layout { withSmallestShares (std::move (removed)) };
}

Layout Layout::withLayerAdded (size_t laneIndex, LayerKind kind) const
{
    if (laneIndex >= lanes.size() || lanes[laneIndex].has (kind))
        return *this;

    auto added = lanes;
    auto& layers = added[laneIndex].layers;
    layers.insert (kind == LayerKind::spectrogram ? layers.begin() : layers.end(), kind);
    return Layout { std::move (added) };
}

Layout Layout::withLayerRemoved (size_t laneIndex, LayerKind kind) const
{
    // Never empty, so every Lane has something to draw.
    if (laneIndex >= lanes.size() || lanes[laneIndex].layers.size() <= 1)
        return *this;

    auto removed = lanes;
    auto& layers = removed[laneIndex].layers;
    layers.erase (std::remove (layers.begin(), layers.end(), kind), layers.end());
    return Layout { std::move (removed) };
}
} // namespace diffuscore
