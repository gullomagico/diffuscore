#pragma once

#include "Layout.h"

#include <juce_core/juce_core.h>

#include <optional>

namespace diffuscore
{
/** The words and numbers a Layout is written in, alike in the settings and in project files. */
namespace layoutText
{
/** The name a Layer of this kind is written as, e.g. "waveformLeft". */
juce::String fromKind (LayerKind kind);
std::optional<LayerKind> toKind (const juce::String& text);

/** The shortest text that reads back as exactly this number. */
juce::String fromShare (double share);
/** The number this whole text is, written as fromShare() writes it; none for anything else. */
std::optional<double> toShare (const juce::String& text);

/** The colour as 8 lowercase hex digits, AARRGGBB. */
juce::String fromColour (ArgbColour colour);
/** The colour these 8 hex digits are, as fromColour() writes them; none for anything else. */
std::optional<ArgbColour> toColour (const juce::String& text);

/** "linear" or "decibel". */
juce::String fromAmplitudeScale (AmplitudeScale scale);
std::optional<AmplitudeScale> toAmplitudeScale (const juce::String& text);

/** In dBFS, e.g. "-60". */
juce::String fromDecibelFloor (DecibelFloor floor);
std::optional<DecibelFloor> toDecibelFloor (const juce::String& text);

/** "mel" or "linear". */
juce::String fromFrequencyScale (FrequencyScale scale);
std::optional<FrequencyScale> toFrequencyScale (const juce::String& text);
} // namespace layoutText
} // namespace diffuscore
