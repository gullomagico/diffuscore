#pragma once

#include <algorithm>
#include <optional>

namespace diffuscore
{
/** A Sign's elapsed times in the Source. A point has no separate end. */
struct SignTiming
{
    enum class Endpoint
    {
        start,
        end
    };

    double startSeconds = 0.0;
    std::optional<double> endSeconds {};

    double getEnd() const noexcept { return endSeconds.value_or (startSeconds); }
    double getTime (Endpoint endpoint) const noexcept { return endpoint == Endpoint::start ? startSeconds : getEnd(); }

    /** The last start at which this Sign fits in the Source at its current duration. */
    std::optional<double> latestStart (double sourceDuration) const noexcept
    {
        const auto limit = sourceDuration - (getEnd() - startSeconds);
        return limit >= 0.0 ? std::optional (limit) : std::nullopt;
    }

    /** Places the Sign at a new start, keeping its duration. Callers constrain the start to the Source. */
    SignTiming startingAt (double seconds, double sourceDuration) const noexcept
    {
        const auto shift = seconds - startSeconds;
        // Rounding can put the translated end just beyond the Source at the last possible start.
        return { seconds, endSeconds ? std::optional (std::min (*endSeconds + shift, sourceDuration)) : std::nullopt };
    }

    /** Moves the Sign as near to a new start as the Source allows, keeping its duration. One that extends beyond the
        end of a shorter replacement Source keeps its times, so they are intact once the original returns (ADR-0014). */
    SignTiming movedTo (double seconds, double sourceDuration) const noexcept
    {
        const auto limit = latestStart (sourceDuration);
        return limit && getEnd() <= sourceDuration ? startingAt (std::clamp (seconds, 0.0, *limit), sourceDuration) : *this;
    }

    /** Moves a visible endpoint, keeping the other fixed, even if a shorter replacement Source hides it. */
    SignTiming withEndpoint (Endpoint endpoint, double seconds, double sourceDuration) const noexcept
    {
        auto start = startSeconds;
        auto end = getEnd();
        if (endpoint == Endpoint::start)
            start = std::clamp (seconds, 0.0, std::min (end, sourceDuration));
        else
            end = std::max (start, std::min (seconds, sourceDuration));

        return { start, end > start ? std::optional (end) : std::nullopt };
    }

    bool operator== (const SignTiming&) const = default;
};
} // namespace diffuscore
