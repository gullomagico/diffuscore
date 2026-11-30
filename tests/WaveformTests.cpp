#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <Waveform.h>

#include <algorithm>
#include <vector>

using namespace diffuscore;
using Catch::Matchers::WithinULP; // WithinULP (x, 0) is a bit-exact comparison

namespace
{
constexpr double sampleRate = 48000.0;
constexpr int block = waveform::framesPerBlock;

Source makeSource (const std::vector<std::vector<float>>& channels)
{
    Source source;
    source.fileName = "generated.wav";
    source.sampleRate = sampleRate;
    source.samples.setSize ((int) channels.size(), (int) channels.front().size());

    for (size_t channel = 0; channel < channels.size(); ++channel)
        for (size_t frame = 0; frame < channels[channel].size(); ++frame)
            source.samples.setSample ((int) channel, (int) frame, channels[channel][frame]);

    return source;
}
} // namespace

TEST_CASE ("Each block holds the min and max of its frames, per Channel", "[waveform]")
{
    // Two whole blocks: L has a loud sample in each block, R only in the second.
    std::vector<float> left ((size_t) block * 2, 0.0f), right ((size_t) block * 2, 0.0f);
    left[3] = 0.5f;
    left[10] = -0.25f;
    left[(size_t) block + 7] = -0.75f;
    right[(size_t) block + 1] = 1.0f;

    const auto waveform = analyseWaveform (makeSource ({ left, right }));
    REQUIRE (waveform.has_value());
    REQUIRE (waveform->numChannels == 2);
    REQUIRE (waveform->numBlocks == 2);

    CHECK_THAT (waveform->getBlock (0, 0).min, WithinULP (-0.25f, 0));
    CHECK_THAT (waveform->getBlock (0, 0).max, WithinULP (0.5f, 0));
    CHECK_THAT (waveform->getBlock (0, 1).min, WithinULP (-0.75f, 0));
    CHECK_THAT (waveform->getBlock (0, 1).max, WithinULP (0.0f, 0));
    CHECK_THAT (waveform->getBlock (1, 0).min, WithinULP (0.0f, 0));
    CHECK_THAT (waveform->getBlock (1, 0).max, WithinULP (0.0f, 0));
    CHECK_THAT (waveform->getBlock (1, 1).min, WithinULP (0.0f, 0));
    CHECK_THAT (waveform->getBlock (1, 1).max, WithinULP (1.0f, 0));
}

TEST_CASE ("A partial last block holds only the frames the Source has", "[waveform]")
{
    // A mono Source of one whole block and 5 more frames, all negative, so a block padded with zeros would read max 0.
    const std::vector<float> mono ((size_t) block + 5, -0.5f);

    const auto waveform = analyseWaveform (makeSource ({ mono }));
    REQUIRE (waveform.has_value());
    REQUIRE (waveform->numChannels == 1);
    REQUIRE (waveform->numBlocks == 2);

    CHECK_THAT (waveform->getBlock (0, 1).min, WithinULP (-0.5f, 0));
    CHECK_THAT (waveform->getBlock (0, 1).max, WithinULP (-0.5f, 0));
}

TEST_CASE ("The progress callback reports progress up to 1", "[waveform]")
{
    const std::vector<float> mono ((size_t) sampleRate * 10, 0.0f);
    std::vector<double> reported;

    const auto waveform = analyseWaveform (makeSource ({ mono, mono }), [&] (double progress)
                                           {
                                               reported.push_back (progress);
                                               return true;
                                           });

    REQUIRE (waveform.has_value());
    REQUIRE (reported.size() > 1);
    CHECK (std::is_sorted (reported.begin(), reported.end()));
    CHECK_THAT (reported.back(), WithinULP (1.0, 0));
}

TEST_CASE ("The progress callback can stop the analysis", "[waveform]")
{
    const std::vector<float> mono ((size_t) sampleRate * 10, 0.0f);
    int calls = 0;

    const auto waveform = analyseWaveform (makeSource ({ mono, mono }), [&] (double)
                                           {
                                               ++calls;
                                               return false;
                                           });

    CHECK_FALSE (waveform.has_value());
    CHECK (calls == 1);
}

namespace
{
constexpr double secondsPerBlock = block / sampleRate;

/** A mono Source of numBlocks blocks, silent but for one sample of this value in each block. */
Source makeOneSamplePerBlock (const std::vector<float>& samples, size_t extraFrames = 0)
{
    std::vector<float> mono (samples.size() * (size_t) block + extraFrames, 0.0f);

    for (size_t i = 0; i < samples.size(); ++i)
        mono[i * (size_t) block + 20] = samples[i];

    return makeSource ({ mono });
}
} // namespace

TEST_CASE ("Each pixel column holds the min, max and magnitude of the blocks it covers", "[waveform]")
{
    const auto waveform = analyseWaveform (makeOneSamplePerBlock ({ 0.5f, -0.75f, 0.25f, 0.125f }));
    REQUIRE (waveform.has_value());

    const auto columns = waveform->getColumns (0, 0.0, 4 * secondsPerBlock, 2);
    REQUIRE (columns.size() == 2);

    CHECK_THAT (columns[0].min, WithinULP (-0.75f, 0));
    CHECK_THAT (columns[0].max, WithinULP (0.5f, 0));
    CHECK_THAT (columns[0].getMagnitude(), WithinULP (0.75f, 0));

    CHECK_THAT (columns[1].min, WithinULP (0.0f, 0));
    CHECK_THAT (columns[1].max, WithinULP (0.25f, 0));
    CHECK_THAT (columns[1].getMagnitude(), WithinULP (0.25f, 0));
}

TEST_CASE ("A pixel column starting and ending mid-block covers both blocks it cuts", "[waveform]")
{
    const auto waveform = analyseWaveform (makeOneSamplePerBlock ({ 1.0f, 0.25f, -0.5f, -1.0f }));
    REQUIRE (waveform.has_value());

    // From the middle of block 1 to the middle of block 2: blocks 0 and 3 stay out.
    const auto columns = waveform->getColumns (0, 1.5 * secondsPerBlock, 2.5 * secondsPerBlock, 1);
    REQUIRE (columns.size() == 1);

    CHECK_THAT (columns[0].min, WithinULP (-0.5f, 0));
    CHECK_THAT (columns[0].max, WithinULP (0.25f, 0));
}

TEST_CASE ("Pixel columns narrower than a block each show the block they lie in", "[waveform]")
{
    const auto waveform = analyseWaveform (makeOneSamplePerBlock ({ 0.5f, -0.25f }));
    REQUIRE (waveform.has_value());

    // Four columns across two blocks: two per block.
    const auto columns = waveform->getColumns (0, 0.0, 2 * secondsPerBlock, 4);
    REQUIRE (columns.size() == 4);

    CHECK_THAT (columns[0].max, WithinULP (0.5f, 0));
    CHECK_THAT (columns[1].max, WithinULP (0.5f, 0));
    CHECK_THAT (columns[2].min, WithinULP (-0.25f, 0));
    CHECK_THAT (columns[3].min, WithinULP (-0.25f, 0));
    CHECK_THAT (columns[2].max, WithinULP (0.0f, 0));
}

TEST_CASE ("Pixel columns reach the end of the Source, including a partial last block", "[waveform]")
{
    // Three whole blocks, then 10 frames holding the loudest sample.
    auto source = makeOneSamplePerBlock ({ 0.25f, 0.25f, 0.25f }, 10);
    source.samples.setSample (0, 3 * block + 4, -0.9f);
    const auto waveform = analyseWaveform (source);
    REQUIRE (waveform.has_value());

    const auto duration = source.getDurationSeconds();
    const auto columns = waveform->getColumns (0, duration - 2 * secondsPerBlock, duration, 2);
    REQUIRE (columns.size() == 2);

    CHECK_THAT (columns[0].getMagnitude(), WithinULP (0.25f, 0));
    CHECK_THAT (columns[1].min, WithinULP (-0.9f, 0));
    CHECK_THAT (columns[1].getMagnitude(), WithinULP (0.9f, 0));

    // Times past the end are kept within the Source.
    const auto beyond = waveform->getColumns (0, duration, duration + 1.0, 1);
    REQUIRE (beyond.size() == 1);
    CHECK_THAT (beyond[0].min, WithinULP (-0.9f, 0));
}

TEST_CASE ("Pixel columns of a stereo Waveform show each Channel separately", "[waveform]")
{
    std::vector<float> left ((size_t) block * 2, 0.0f), right ((size_t) block * 2, 0.0f);
    left[5] = 0.5f;
    right[(size_t) block + 5] = -1.0f;

    const auto waveform = analyseWaveform (makeSource ({ left, right }));
    REQUIRE (waveform.has_value());

    const auto leftColumns = waveform->getColumns (0, 0.0, 2 * secondsPerBlock, 2);
    const auto rightColumns = waveform->getColumns (1, 0.0, 2 * secondsPerBlock, 2);

    CHECK_THAT (leftColumns[0].getMagnitude(), WithinULP (0.5f, 0));
    CHECK_THAT (leftColumns[1].getMagnitude(), WithinULP (0.0f, 0));
    CHECK_THAT (rightColumns[0].getMagnitude(), WithinULP (0.0f, 0));
    CHECK_THAT (rightColumns[1].getMagnitude(), WithinULP (1.0f, 0));
}
