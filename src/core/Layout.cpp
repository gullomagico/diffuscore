#include "Layout.h"

#include <algorithm>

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
} // namespace diffuscore
