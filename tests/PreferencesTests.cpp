#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <Preferences.h>

using namespace diffuscore;
using Catch::Matchers::WithinAbs;

TEST_CASE ("A fresh install's Preferences: page turn in Editor mode, the Playhead at one third for continuous scrolling", "[preferences]")
{
    const juce::PropertySet empty;
    const auto preferences = readPreferences (empty);

    CHECK (preferences.editor.style == FollowStyle::pageTurn);
    CHECK_THAT (preferences.editor.playheadFraction, WithinAbs (1.0 / 3.0, 1e-9));
}

TEST_CASE ("Preferences survive being saved and read back", "[preferences]")
{
    Preferences chosen;
    chosen.editor.style = FollowStyle::continuousScrolling;
    chosen.editor.playheadFraction = 0.6;

    juce::PropertySet settings;
    writePreferences (chosen, settings);
    const auto readBack = readPreferences (settings);

    CHECK (readBack.editor.style == FollowStyle::continuousScrolling);
    CHECK_THAT (readBack.editor.playheadFraction, WithinAbs (0.6, 1e-9));
}

TEST_CASE ("Preferences that are not valid in the settings are replaced by a valid value", "[preferences]")
{
    juce::PropertySet settings;

    SECTION ("An unknown follow style: page turn")
    {
        settings.setValue ("editorFollowStyle", "spiral");
        CHECK (readPreferences (settings).editor.style == FollowStyle::pageTurn);
    }

    SECTION ("A Playhead position off the 10–90% range: the nearest limit")
    {
        settings.setValue ("editorPlayheadFraction", 1.5);
        CHECK_THAT (readPreferences (settings).editor.playheadFraction, WithinAbs (0.9, 1e-9));

        settings.setValue ("editorPlayheadFraction", -2.0);
        CHECK_THAT (readPreferences (settings).editor.playheadFraction, WithinAbs (0.1, 1e-9));
    }

    SECTION ("An unknown Amplitude scale: Linear")
    {
        settings.setValue ("amplitudeScale", "logarithmic");
        CHECK (readPreferences (settings).amplitudeScale == AmplitudeScale::linear);
    }

    SECTION ("A Decibel floor not in the list: −60 dBFS")
    {
        for (const auto* stored : { "-50", "0", "-120", "60", "quiet", "-60.7", "-48dB" })
        {
            settings.setValue ("decibelFloor", stored);
            CHECK (readPreferences (settings).decibelFloor == DecibelFloor::minus60);
        }
    }

    SECTION ("A Layout that cannot be read, or that breaks a rule of every Layout: the default")
    {
        for (const auto* stored : {
                 "",                             // no Lanes
                 "1:waveform;",                  // an empty Lane
                 "1:",                           // a Lane with no Layers
                 "1:waveform,,spectrogram",      // an empty Layer
                 "1:waveform,waveform",          // the same Layer twice in a Lane
                 "0:waveform",                   // a share that is not positive
                 "-1:waveform",                  //
                 "1.5:waveform",                 // a share that is not a whole number
                 ":waveform",                    // no share
                 "waveform",                     //
                 "99999999999:waveform",         // a share too large
                 "1:waveform;3:sonogram",        // an unknown Layer
                 "1:Waveform",                   //
                 " 1:waveform",                  //
                 "1:waveform:spectrogram",       //
                 "1:waveform/0.5/0.6",           // a Layer reaching outside its Lane
                 "1:waveform/-0.1/0.5",          //
                 "1:waveform/0/0",               // a Layer with no height
                 "1:waveform/0.5",               // a place without a height
                 "1:waveform/0/1/1",             //
                 "1:waveform/a/b",               // a place that is not a number
                 "1:waveform/ 0/1",              //
                 "1:waveform/+0/1",              //
                 "1:waveform/0x0/1",             //
                 "1:waveform/nan/1",             //
                 "1:waveform/0/inf" })           //
        {
            settings.setValue ("layout", stored);
            CAPTURE (stored);
            CHECK (readPreferences (settings).layout == Layout::getDefault());
        }
    }
}

TEST_CASE ("A fresh install's Waveform Preferences: the Linear Amplitude scale, with a Decibel floor of −60 dBFS", "[preferences]")
{
    const juce::PropertySet empty;
    const auto preferences = readPreferences (empty);

    CHECK (preferences.amplitudeScale == AmplitudeScale::linear);
    CHECK (preferences.decibelFloor == DecibelFloor::minus60);
}

TEST_CASE ("The Waveform Preferences survive being saved and read back, leaving Follow as it was", "[preferences]")
{
    for (const auto floor : { DecibelFloor::minus48, DecibelFloor::minus60, DecibelFloor::minus72, DecibelFloor::minus90 })
    {
        Preferences chosen;
        chosen.editor.style = FollowStyle::continuousScrolling;
        chosen.editor.playheadFraction = 0.6;
        chosen.amplitudeScale = AmplitudeScale::decibel;
        chosen.decibelFloor = floor;

        juce::PropertySet settings;
        writePreferences (chosen, settings);
        const auto readBack = readPreferences (settings);

        CHECK (readBack.amplitudeScale == AmplitudeScale::decibel);
        CHECK (readBack.decibelFloor == floor);
        CHECK (readBack.editor.style == FollowStyle::continuousScrolling);
        CHECK_THAT (readBack.editor.playheadFraction, WithinAbs (0.6, 1e-9));
    }
}

TEST_CASE ("A fresh install's Layout: the default, a Waveform Lane above a Spectrogram Lane", "[preferences]")
{
    const juce::PropertySet empty;
    CHECK (readPreferences (empty).layout == Layout::getDefault());
}

TEST_CASE ("The Layout survives being saved and read back, leaving the other Preferences as they were", "[preferences]")
{
    const auto layout = Layout::make ({
        { 2, { LayerKind::waveformLeft } },
        { 1, { LayerKind::waveformRight, { LayerKind::waveform, 0.1, 0.3 } } },
        { 4, { { LayerKind::waveformLeft, 0.0, 0.25 }, LayerKind::spectrogram, { LayerKind::waveformRight, 2.0 / 3.0, 1.0 / 3.0 } } },
        { 1, { { LayerKind::spectrogram, 0.123456789012345, 0.5 } } },
    });
    REQUIRE (layout.has_value());

    Preferences chosen;
    chosen.layout = *layout;
    chosen.amplitudeScale = AmplitudeScale::decibel;
    chosen.editor.style = FollowStyle::continuousScrolling;

    juce::PropertySet settings;
    writePreferences (chosen, settings);
    const auto readBack = readPreferences (settings);

    CHECK (readBack.layout == *layout);
    CHECK (readBack.amplitudeScale == AmplitudeScale::decibel);
    CHECK (readBack.editor.style == FollowStyle::continuousScrolling);
}

TEST_CASE ("A Layout saved by an earlier version, without Layer places, loads with every Layer at full height", "[preferences]")
{
    juce::PropertySet settings;
    settings.setValue ("layout", "1:waveform;3:spectrogram,waveformLeft,waveformRight");

    const auto expected = Layout::make ({ { 1, { LayerKind::waveform } },
                                          { 3, { LayerKind::spectrogram, LayerKind::waveformLeft, LayerKind::waveformRight } } });
    REQUIRE (expected.has_value());
    CHECK (readPreferences (settings).layout == *expected);
}

TEST_CASE ("Layers in any order load in that order", "[preferences]")
{
    juce::PropertySet settings;
    settings.setValue ("layout", "1:waveform,spectrogram/0.5/0.5");

    const auto expected = Layout::make ({ { 1, { LayerKind::waveform, { LayerKind::spectrogram, 0.5, 0.5 } } } });
    REQUIRE (expected.has_value());
    CHECK (readPreferences (settings).layout == *expected);
}
