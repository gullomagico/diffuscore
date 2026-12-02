#include "Layout.h"

#include <algorithm>
#include <cstdint>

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
} // namespace

Layout::Layout (std::vector<LaneLayout> lanesTopToBottom)
    : lanes (std::move (lanesTopToBottom))
{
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
} // namespace diffuscore
