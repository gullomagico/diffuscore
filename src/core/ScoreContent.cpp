#include "ScoreContent.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace diffuscore
{
ScoreContent ScoreContent::withLaneAdded (size_t neighbourIndex, LanePosition position, std::optional<LayerKind> layer) const
{
    if (neighbourIndex >= layout.getLanes().size())
        return *this;

    const auto addedIndex = position == LanePosition::below ? neighbourIndex + 1 : neighbourIndex;
    ScoreContent added { layout.withLaneAdded (neighbourIndex, position, layer), signs };

    for (auto& sign : added.signs)
        if (sign.laneIndex >= addedIndex)
            ++sign.laneIndex;

    return added;
}

ScoreContent ScoreContent::withLaneMovedUp (size_t laneIndex) const
{
    if (laneIndex == 0 || laneIndex >= layout.getLanes().size())
        return *this;

    ScoreContent moved { layout.withLaneMovedUp (laneIndex), signs };

    for (auto& sign : moved.signs)
    {
        if (sign.laneIndex == laneIndex)
            --sign.laneIndex;
        else if (sign.laneIndex == laneIndex - 1)
            ++sign.laneIndex;
    }

    return moved;
}

ScoreContent ScoreContent::withLaneMovedDown (size_t laneIndex) const
{
    return laneIndex + 1 < layout.getLanes().size() ? withLaneMovedUp (laneIndex + 1) : *this;
}

ScoreContent ScoreContent::withLaneRemoved (size_t laneIndex) const
{
    ScoreContent removed { layout.withLaneRemoved (laneIndex), signs };

    if (removed.layout.getLanes().size() == layout.getLanes().size())
        return *this; // the Layout refused

    std::erase_if (removed.signs, [laneIndex] (const auto& sign) { return sign.laneIndex == laneIndex; });

    for (auto& sign : removed.signs)
        if (sign.laneIndex > laneIndex)
            --sign.laneIndex;

    return removed;
}

size_t ScoreContent::countSignsInLane (size_t laneIndex) const
{
    return (size_t) std::count_if (signs.begin(), signs.end(), [laneIndex] (const auto& sign) { return sign.laneIndex == laneIndex; });
}

ScoreContent ScoreContent::withSignAdded (Sign sign) const
{
    auto added = *this;
    added.signs.push_back (std::move (sign));
    return added;
}

ScoreContent ScoreContent::withSignReplaced (size_t signIndex, Sign sign) const
{
    auto replaced = *this;

    if (signIndex < signs.size())
        replaced.signs[signIndex] = std::move (sign);

    return replaced;
}

ScoreContent ScoreContent::withSignRemoved (size_t signIndex) const
{
    auto removed = *this;

    if (signIndex < signs.size())
        removed.signs.erase (removed.signs.begin() + (std::ptrdiff_t) signIndex);

    return removed;
}

ScoreContent ScoreContent::withSignBroughtToFront (size_t signIndex) const
{
    auto reordered = *this;

    if (signIndex < signs.size())
    {
        const auto sign = reordered.signs.begin() + (std::ptrdiff_t) signIndex;
        std::rotate (sign, sign + 1, reordered.signs.end());
    }

    return reordered;
}

ScoreContent ScoreContent::withSignSentToBack (size_t signIndex) const
{
    auto reordered = *this;

    if (signIndex < signs.size())
    {
        const auto sign = reordered.signs.begin() + (std::ptrdiff_t) signIndex;
        std::rotate (reordered.signs.begin(), sign, sign + 1);
    }

    return reordered;
}
} // namespace diffuscore
