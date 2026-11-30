#pragma once

#include "Source.h"

#include <functional>
#include <optional>
#include <vector>

namespace diffuscore
{
namespace waveform
{
/** Small enough that the deepest Zoom (VisibleRange::deepestSecondsPerDisplayWidth across the display, up to
    96 kHz, on a HiDPI display about 4000 physical pixels wide) still has at least one block per physical pixel. */
constexpr int framesPerBlock = 64;
} // namespace waveform

/** The lowest and highest sample over a stretch of one Channel. */
struct WaveformMinMax
{
    float min = 0.0f;
    float max = 0.0f;

    /** The loudest |sample|. */
    float getMagnitude() const noexcept { return max > -min ? max : -min; }
};

/** The amplitude of each Channel of a Source over time, kept as the min and max of each block of
    waveform::framesPerBlock frames, so drawing never needs to read the samples. */
struct Waveform
{
    int numChannels = 0;
    int numBlocks = 0;              // the last block may be partial
    double sampleRate = 0.0;
    std::vector<WaveformMinMax> blocks; // Channel by Channel: blocks[channel * numBlocks + block]

    WaveformMinMax getBlock (int channel, int block) const { return blocks[(size_t) channel * (size_t) numBlocks + (size_t) block]; }

    /** One Channel from startSeconds to endSeconds, split into numColumns equal columns (e.g. one per pixel),
        left to right. Each column holds the min and max of every block that overlaps its stretch, so no loud
        is ever missed; a column within a single block repeats that block. Times are kept within the Source. */
    std::vector<WaveformMinMax> getColumns (int channel, double startSeconds, double endSeconds, int numColumns) const;
};

/** Called during the analysis with the progress so far (0 to 1). Returning false stops the analysis. */
using WaveformProgressCallback = std::function<bool (double progress)>;

/** Analyses the whole Source, or returns nothing if onProgress stopped it. */
std::optional<Waveform> analyseWaveform (const Source& source, const WaveformProgressCallback& onProgress = {});
} // namespace diffuscore
