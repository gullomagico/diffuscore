#pragma once

#include <AmplitudeScale.h>
#include <VisibleRange.h>
#include <Waveform.h>

#include <optional>

#include <juce_graphics/juce_graphics.h>

namespace diffuscore
{
/** The Waveform's fixed colours (v0.1.0 has no colour Preferences). */
namespace waveformColours
{
const juce::Colour background { 0xff121218 };
const juce::Colour left { 0xff5ec8f0 };  // L, and the single Channel of a mono Source
const juce::Colour right { 0xfff0a35e }; // R
const juce::Colour zeroLine = juce::Colours::white.withAlpha (0.2f);
} // namespace waveformColours

/** The colour this Channel is drawn in: L's (also the Mono Channel's) or R's. */
juce::Colour getChannelColour (int channel);

/** Draws the Waveform over this range of the Source into an image of this size, in physical pixels, transparent
    elsewhere (to draw over waveformColours::background or another Layer), one pixel column per Waveform column,
    over a faint zero line, with height mapped from amplitude by the
    Amplitude scale (and, for Decibel, the Decibel floor) and full scale at the edge.
    Stereo: L's magnitude rises above the zero line through the middle and R's falls below it, each half
    reaching full scale at its edge. Mono, Linear: the signed waveform (min to max) fills the whole height.
    Mono, Decibel: the magnitude, mirrored above and below the zero line. With Decibel, a column quieter
    than the Decibel floor is not drawn, so the zero line shows through.
    With a singleChannel, only that Channel is drawn, like mono, in its colour (getChannelColour()). */
juce::Image renderWaveformImage (const Waveform& waveform, const VisibleRange& range, int width, int height,
                                 AmplitudeScale scale, DecibelFloor floor, std::optional<int> singleChannel = std::nullopt);

} // namespace diffuscore
