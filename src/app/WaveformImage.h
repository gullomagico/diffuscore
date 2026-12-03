#pragma once

#include <AmplitudeScale.h>
#include <VisibleRange.h>
#include <Waveform.h>

#include <array>
#include <optional>

#include <juce_graphics/juce_graphics.h>

namespace diffuscore
{
/** The Waveform's fixed colours; the Channels' colours are each Layer's own (LayerLayout::colours). */
namespace waveformColours
{
const juce::Colour background { 0xff121218 };
const juce::Colour zeroLine = juce::Colours::white.withAlpha (0.2f);
} // namespace waveformColours

/** The colour of each Channel: L (also the Mono Channel) and R. */
using ChannelColours = std::array<juce::Colour, 2>;

/** Draws the Waveform over this range of the Source into an image of this size, in physical pixels, transparent
    elsewhere (to draw over waveformColours::background or another Layer), one pixel column per Waveform column,
    over a faint zero line, with height mapped from amplitude by the
    Amplitude scale (and, for Decibel, the Decibel floor) and full scale at the edge.
    Stereo: L's magnitude rises above the zero line through the middle and R's falls below it, each half
    reaching full scale at its edge. Mono, Linear: the signed waveform (min to max) fills the whole height.
    Mono, Decibel: the magnitude, mirrored above and below the zero line. With Decibel, a column quieter
    than the Decibel floor is not drawn, so the zero line shows through.
    Each Channel is drawn in its colour from colours. With a singleChannel, only that Channel is drawn, like mono. */
juce::Image renderWaveformImage (const Waveform& waveform, const VisibleRange& range, int width, int height,
                                 AmplitudeScale scale, DecibelFloor floor, const ChannelColours& colours,
                                 std::optional<int> singleChannel = std::nullopt);

} // namespace diffuscore
