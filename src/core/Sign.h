#pragma once

#include "Layout.h"
#include "SignTiming.h"

#include <juce_core/juce_core.h>

#include <variant>

namespace diffuscore
{
struct TextSign
{
    static constexpr int minimumSizePercent = 4;
    static constexpr int maximumSizePercent = 30;

    juce::String text;
    int sizePercent = 10; // font height as a percentage of the Lane's height

    bool operator== (const TextSign&) const = default;
};

struct ShapeSign
{
    enum class Form
    {
        line,
        arrow,
        rectangle,
        ellipse
    };

    static constexpr int minimumStrokePercent = 1;
    static constexpr int maximumStrokePercent = 8;
    static constexpr int minimumHeightPercent = 5;
    static constexpr int maximumHeightPercent = 90;
    static constexpr int maximumSlopePercent = 60;

    Form form = Form::line;
    int strokePercent = 1;
    int heightPercent = 20; // rectangle and ellipse, as a percentage of the Lane height
    int risePercent = 0;   // vertical rise from start to end, as a percentage of the Lane height
    SignTiming::Endpoint arrowhead = SignTiming::Endpoint::end;

    bool isClosed() const noexcept { return form == Form::rectangle || form == Form::ellipse; }
    bool operator== (const ShapeSign&) const = default;
};

/** A visual instruction whose Lane is indexed in the Score's Layout, top to bottom. */
struct Sign
{
    size_t laneIndex = 0;
    SignTiming timing;
    double heightShare = 0.0; // measured from the top of the Lane
    ArgbColour colour = 0xffffffff;
    std::variant<TextSign, ShapeSign> appearance;

    bool operator== (const Sign&) const = default;
};
} // namespace diffuscore
