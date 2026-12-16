#pragma once

#include "Layout.h"
#include "SignTiming.h"

#include <juce_core/juce_core.h>

namespace diffuscore
{
/** A text instruction. Its Lane is indexed in the Score's Layout, top to bottom. */
struct TextSign
{
    static constexpr int minimumSizePercent = 4;
    static constexpr int maximumSizePercent = 30;

    size_t laneIndex = 0;
    SignTiming timing;
    double heightShare = 0.0; // measured from the top of the Lane
    juce::String text;
    ArgbColour colour = 0xffffffff;
    int sizePercent = 10; // font height as a percentage of the Lane's height

    bool operator== (const TextSign&) const = default;
};
} // namespace diffuscore
