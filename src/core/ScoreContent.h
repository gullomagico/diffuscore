#pragma once

#include "Layout.h"
#include "Sign.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace diffuscore
{
/** What a Score shows: its Layout and the Signs placed in the Layout's Lanes, as one value. Each Sign refers to its
    Lane by index, so a Lane is added, moved or removed here, not in the Layout alone: every Sign stays in its own Lane
    (ADR-0010). */
struct ScoreContent
{
    Layout layout = Layout::getDefault();
    std::vector<Sign> signs {}; // back to front, stored in the same order in the Project file

    /** This content with a Lane added as by Layout::withLaneAdded(). */
    ScoreContent withLaneAdded (size_t neighbourIndex, LanePosition position, std::optional<LayerKind> layer) const;

    /** This content with a Lane moved up as by Layout::withLaneMovedUp(). Lanes that look the same still swap their
        Signs, so the Signs may change when the Layout does not. */
    ScoreContent withLaneMovedUp (size_t laneIndex) const;

    /** As withLaneMovedUp(), but down. */
    ScoreContent withLaneMovedDown (size_t laneIndex) const;

    /** This content with a Lane removed as by Layout::withLaneRemoved(), and its Signs with it. */
    ScoreContent withLaneRemoved (size_t laneIndex) const;

    /** How many Signs the Lane at laneIndex holds: those that removing it removes. */
    size_t countSignsInLane (size_t laneIndex) const;

    /** This content with this Sign added in front of the others, so last in signs. */
    ScoreContent withSignAdded (Sign sign) const;

    /** This content with the Sign at signIndex replaced by this one, at the same place in the order; unchanged if there
        is none. */
    ScoreContent withSignReplaced (size_t signIndex, Sign sign) const;

    /** This content without the Sign at signIndex; unchanged if there is none. */
    ScoreContent withSignRemoved (size_t signIndex) const;

    /** This content with the Sign at signIndex moved in front of the others, so last in signs; unchanged if there is
        none. */
    ScoreContent withSignBroughtToFront (size_t signIndex) const;

    /** As withSignBroughtToFront(), but behind the others, so first in signs. */
    ScoreContent withSignSentToBack (size_t signIndex) const;

    bool operator== (const ScoreContent&) const = default;
};
} // namespace diffuscore
