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
                 "1:waveform,spectrogram",       // the Spectrogram not at the bottom
                 "0:waveform",                   // a share that is not positive
                 "-1:waveform",                  //
                 "1.5:waveform",                 // a share that is not a whole number
                 ":waveform",                    // no share
                 "waveform",                     //
                 "99999999999:waveform",         // a share too large
                 "1:waveform;3:sonogram",        // an unknown Layer
                 "1:Waveform",                   //
                 " 1:waveform",                  //
                 "1:waveform:spectrogram" })     //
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
        { 1, { LayerKind::waveformRight, LayerKind::waveform } },
        { 4, { LayerKind::spectrogram, LayerKind::waveformLeft, LayerKind::waveformRight } },
        { 1, { LayerKind::spectrogram } },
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
