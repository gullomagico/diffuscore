#include "AmplitudeScale.h"

#include <algorithm>
#include <cmath>

namespace diffuscore
{
float getHeightFraction (float magnitude, AmplitudeScale scale, DecibelFloor floor)
{
    const auto limited = std::min (magnitude, 1.0f); // above full scale stops at the edge

    if (! (limited > 0.0f))
        return 0.0f; // silence (or NaN): nothing to draw

    if (scale == AmplitudeScale::linear)
        return limited;

    const auto floorDecibels = (float) static_cast<int> (floor);
    const auto decibels = 20.0f * std::log10 (limited);
    return std::max (0.0f, 1.0f - decibels / floorDecibels);
}
} // namespace diffuscore
