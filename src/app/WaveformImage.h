#pragma once

#include <VisibleRange.h>
#include <Waveform.h>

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

/** Draws the Waveform over this range of the Source into an opaque image of this size, in physical pixels,
    one pixel column per Waveform column, with linear amplitude and full scale at the edge, over a faint zero line.
    Stereo: L's magnitude rises above the zero line through the middle and R's falls below it, each half
    reaching full scale at its edge. Mono: the signed waveform (min to max) fills the whole height. */
juce::Image renderWaveformImage (const Waveform& waveform, const VisibleRange& range, int width, int height);
} // namespace diffuscore
