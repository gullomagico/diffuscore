#include <catch2/catch_test_macros.hpp>

#include <Layout.h>

using namespace diffuscore;

TEST_CASE ("The default Layout: a Waveform Lane above a Spectrogram Lane, at 1:3", "[layout]")
{
    const auto& lanes = Layout::getDefault().getLanes();

    REQUIRE (lanes.size() == 2);
    CHECK (lanes[0].heightShare == 1);
    CHECK (lanes[0].layers == std::vector { LayerKind::waveform });
    CHECK (lanes[1].heightShare == 3);
    CHECK (lanes[1].layers == std::vector { LayerKind::spectrogram });
}

TEST_CASE ("A valid arrangement of Lanes makes a Layout with exactly those Lanes", "[layout]")
{
    const std::vector<LaneLayout> lanes {
        { 2, { LayerKind::waveformLeft, LayerKind::waveformRight } },
        { 1, { LayerKind::spectrogram } },
        { 5, { LayerKind::spectrogram, LayerKind::waveform } },
    };

    const auto layout = Layout::make (lanes);

    REQUIRE (layout.has_value());
    CHECK (layout->getLanes() == lanes);
    CHECK (*layout != Layout::getDefault());
    CHECK (Layout::make (Layout::getDefault().getLanes()) == Layout::getDefault());
}

TEST_CASE ("An arrangement that breaks a rule of every Layout makes no Layout", "[layout]")
{
    SECTION ("No Lanes")
    {
        CHECK_FALSE (Layout::make ({}).has_value());
    }

    SECTION ("A Lane with no Layers")
    {
        CHECK_FALSE (Layout::make ({ { 1, { LayerKind::waveform } }, { 1, {} } }).has_value());
    }

    SECTION ("The same Layer twice in one Lane")
    {
        CHECK_FALSE (Layout::make ({ { 1, { LayerKind::waveformLeft, LayerKind::waveformLeft } } }).has_value());
        CHECK_FALSE (Layout::make ({ { 1, { LayerKind::spectrogram, LayerKind::waveform, LayerKind::spectrogram } } }).has_value());
    }

    SECTION ("The Spectrogram drawn over another Layer in its Lane, so not the bottom Layer")
    {
        CHECK_FALSE (Layout::make ({ { 1, { LayerKind::waveform, LayerKind::spectrogram } } }).has_value());
        CHECK_FALSE (Layout::make ({ { 1, { LayerKind::waveformLeft, LayerKind::spectrogram, LayerKind::waveformRight } } }).has_value());
    }

    SECTION ("A height share that is not positive")
    {
        CHECK_FALSE (Layout::make ({ { 0, { LayerKind::waveform } } }).has_value());
        CHECK_FALSE (Layout::make ({ { 1, { LayerKind::waveform } }, { -3, { LayerKind::spectrogram } } }).has_value());
    }
}

TEST_CASE ("The same Layer may appear in several Lanes", "[layout]")
{
    CHECK (Layout::make ({ { 1, { LayerKind::spectrogram } }, { 1, { LayerKind::spectrogram } } }).has_value());
}
