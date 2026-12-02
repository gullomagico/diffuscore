#include "WaveformImage.h"

#include <algorithm>
#include <cmath>

namespace diffuscore
{
namespace
{
/** Fills rows [top, bottom) of pixel column x. */
void fillRows (const juce::Image::BitmapData& pixels, int x, int top, int bottom, juce::Colour colour)
{
    const auto pixel = colour.getPixelARGB();

    for (int y = std::max (0, top); y < std::min (pixels.height, bottom); ++y)
        *reinterpret_cast<juce::PixelARGB*> (pixels.getPixelPointer (x, y)) = pixel;
}

/** Samples beyond full scale (possible in a floating-point Source) stop at the edge. */
float limitToFullScale (float sample)
{
    return std::clamp (sample, -1.0f, 1.0f);
}
} // namespace

juce::Colour getChannelColour (int channel)
{
    return channel == 1 ? waveformColours::right : waveformColours::left;
}

juce::Image renderWaveformImage (const Waveform& waveform, const VisibleRange& range, int width, int height,
                                 AmplitudeScale scale, DecibelFloor floor, std::optional<int> singleChannel)
{
    jassert (! singleChannel.has_value() || (*singleChannel >= 0 && *singleChannel < waveform.numChannels));

    juce::Image image (juce::Image::RGB, width, height, false);

    {
        juce::Graphics g (image);
        g.fillAll (waveformColours::background);
    }

    const juce::Image::BitmapData pixels (image, juce::Image::BitmapData::readWrite);
    const auto middle = height / 2;
    fillRows (pixels, 0, middle, middle + 1, waveformColours::background.overlaidWith (waveformColours::zeroLine));

    for (int x = 1; x < width; ++x)
        std::copy_n (pixels.getPixelPointer (0, middle), pixels.pixelStride, pixels.getPixelPointer (x, middle));

    const auto rowsFor = [scale, floor] (float magnitude, int rowsToEdge)
    { return juce::roundToInt (getHeightFraction (magnitude, scale, floor) * (float) rowsToEdge); };
    const auto rowsBelowMiddle = height - middle - 1;

    // One Channel drawn like mono: the given one, or the only one of a mono Source.
    const auto drawsOneChannel = singleChannel.has_value() || waveform.numChannels == 1;
    const auto channel = singleChannel.value_or (0);
    const auto colour = getChannelColour (channel);

    if (! drawsOneChannel && waveform.numChannels >= 2)
    {
        // Each half from the zero line out to its edge: L rows [0, middle), R rows (middle, height).
        const auto left = waveform.getColumns (0, range.getStart(), range.getEnd(), width);
        const auto right = waveform.getColumns (1, range.getStart(), range.getEnd(), width);

        for (int x = 0; x < width; ++x)
        {
            const auto leftRows = rowsFor (left[(size_t) x].getMagnitude(), middle);
            const auto rightRows = rowsFor (right[(size_t) x].getMagnitude(), rowsBelowMiddle);
            fillRows (pixels, x, middle - leftRows, middle, getChannelColour (0));
            fillRows (pixels, x, middle + 1, middle + 1 + rightRows, getChannelColour (1));
        }
    }
    else if (drawsOneChannel && scale == AmplitudeScale::decibel)
    {
        // The magnitude mirrored about the zero line: as many rows above as below (the bottom edge stops a
        // full-scale column one row early when the height is even), and no minimum mark.
        const auto columns = waveform.getColumns (channel, range.getStart(), range.getEnd(), width);

        for (int x = 0; x < width; ++x)
        {
            const auto rows = rowsFor (columns[(size_t) x].getMagnitude(), middle);

            if (rows == 0)
                continue; // quieter than the Decibel floor, or too quiet for a row: the zero line shows through

            fillRows (pixels, x, middle - rows, middle + 1 + rows, colour);
        }
    }
    else if (drawsOneChannel)
    {
        // Full scale at the top edge, minus full scale at the bottom edge.
        const auto columns = waveform.getColumns (channel, range.getStart(), range.getEnd(), width);
        const auto halfHeight = (float) height / 2.0f;
        const auto rowOf = [halfHeight] (float sample) { return halfHeight - limitToFullScale (sample) * halfHeight; };

        for (int x = 0; x < width; ++x)
        {
            const auto [min, max] = columns[(size_t) x];

            if (juce::exactlyEqual (min, 0.0f) && juce::exactlyEqual (max, 0.0f))
                continue; // silence: the zero line shows through

            // At least one pixel tall, so a quiet stretch still shows.
            const auto top = (int) std::floor (rowOf (max));
            fillRows (pixels, x, top, std::max (top + 1, (int) std::ceil (rowOf (min))), colour);
        }
    }

    return image;
}
} // namespace diffuscore
