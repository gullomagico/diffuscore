#include "Waveform.h"

#include <algorithm>
#include <cmath>

namespace diffuscore
{
using waveform::framesPerBlock;

namespace
{
constexpr int blocksPerProgressReport = 4096; // about 5 s at 48 kHz: often enough to stop within milliseconds

/** How far a block edge may be missed by rounding, in blocks, and still count as on the edge. */
constexpr double edgeTolerance = 1.0e-6;
} // namespace

std::optional<Waveform> analyseWaveform (const Source& source, const WaveformProgressCallback& onProgress)
{
    const auto length = (int) source.getLengthInFrames();

    Waveform result;
    result.numChannels = source.getNumChannels();
    result.numBlocks = (length + framesPerBlock - 1) / framesPerBlock;
    result.sampleRate = source.sampleRate;
    result.blocks.resize ((size_t) result.numChannels * (size_t) result.numBlocks);

    const auto totalBlocks = (double) result.numChannels * result.numBlocks;

    for (int channel = 0; channel < result.numChannels; ++channel)
    {
        const auto* samples = source.samples.getReadPointer (channel);

        for (int block = 0; block < result.numBlocks; ++block)
        {
            const auto first = block * framesPerBlock;
            const auto [min, max] = std::minmax_element (samples + first, samples + std::min (length, first + framesPerBlock));
            result.blocks[(size_t) channel * (size_t) result.numBlocks + (size_t) block] = { *min, *max };

            const auto isLast = channel == result.numChannels - 1 && block == result.numBlocks - 1;

            if (onProgress && ((block + 1) % blocksPerProgressReport == 0 || isLast)
                && ! onProgress (isLast ? 1.0 : ((double) channel * result.numBlocks + block + 1) / totalBlocks))
                return std::nullopt;
        }
    }

    return result;
}

std::vector<WaveformMinMax> Waveform::getColumns (int channel, double startSeconds, double endSeconds, int numColumns) const
{
    std::vector<WaveformMinMax> columns ((size_t) std::max (0, numColumns));

    if (numBlocks <= 0 || numColumns <= 0 || sampleRate <= 0.0)
        return columns;

    const auto blocksPerSecond = sampleRate / framesPerBlock;
    const auto secondsPerColumn = (endSeconds - startSeconds) / numColumns;
    const auto* channelBlocks = blocks.data() + (size_t) channel * (size_t) numBlocks;

    for (int column = 0; column < numColumns; ++column)
    {
        // In blocks, kept within the Source before converting to int.
        const auto from = std::clamp ((startSeconds + column * secondsPerColumn) * blocksPerSecond, 0.0, (double) numBlocks);
        const auto to = std::clamp ((startSeconds + (column + 1) * secondsPerColumn) * blocksPerSecond, 0.0, (double) numBlocks);
        const auto firstBlock = std::min ((int) std::floor (from + edgeTolerance), numBlocks - 1);
        const auto endBlock = std::clamp ((int) std::ceil (to - edgeTolerance), firstBlock + 1, numBlocks);

        auto minMax = channelBlocks[firstBlock];

        for (int block = firstBlock + 1; block < endBlock; ++block)
        {
            minMax.min = std::min (minMax.min, channelBlocks[block].min);
            minMax.max = std::max (minMax.max, channelBlocks[block].max);
        }

        columns[(size_t) column] = minMax;
    }

    return columns;
}
} // namespace diffuscore
