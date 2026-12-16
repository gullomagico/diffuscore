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
