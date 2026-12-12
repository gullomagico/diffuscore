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

    SECTION ("An unknown analysis to draw the Overview from: the Spectrogram")
    {
        for (const auto* stored : { "sonogram", "Waveform", " waveform", "" })
        {
            settings.setValue ("overviewDrawnFrom", stored);
            CAPTURE (stored);
            CHECK (readPreferences (settings).overviewDrawnFrom == OverviewDrawnFrom::spectrogram);
        }
    }
}

TEST_CASE ("A fresh install's default Layout: the factory default, a Waveform Lane above a Spectrogram Lane", "[preferences]")
{
    const juce::PropertySet empty;
    const auto layout = readPreferences (empty).defaultLayout;

    CHECK (layout == Layout::getDefault());
    REQUIRE (layout.getLanes().size() == 2);
    CHECK (layout.getLanes()[0].getKinds() == std::vector { LayerKind::waveform });
    CHECK (layout.getLanes()[1].getKinds() == std::vector { LayerKind::spectrogram });
    CHECK (layout.getAmplitudeScale() == AmplitudeScale::linear);
    CHECK (layout.getDecibelFloor() == DecibelFloor::minus60);
    CHECK (layout.getFrequencyScale() == FrequencyScale::mel);
}

TEST_CASE ("The default Layout survives being saved and read back, scales, places and colours included, leaving the other Preferences as they were", "[preferences]")
{
    const auto layout = Layout::make ({
                                          { 2, { LayerKind::waveformLeft } },
                                          { 1, {} },
                                          { 4, { { LayerKind::waveformLeft, 0.0, 0.25 }, LayerKind::spectrogram, { LayerKind::waveform, 0.123456789012345, 0.5 } } },
                                      })
                            ->withLayerOpacity (2, LayerKind::spectrogram, 1.0 / 3.0)
                            .withLayerColour (2, LayerKind::waveform, 1, 0xff102030)
                            .withAmplitudeScale (AmplitudeScale::decibel)
                            .withDecibelFloor (DecibelFloor::minus72)
                            .withFrequencyScale (FrequencyScale::linear);

    Preferences chosen;
    chosen.defaultLayout = layout;
    chosen.editor.style = FollowStyle::continuousScrolling;
    chosen.overviewDrawnFrom = OverviewDrawnFrom::waveform;

    juce::PropertySet settings;
    writePreferences (chosen, settings);
    const auto readBack = readPreferences (settings);

    CHECK (readBack.defaultLayout == layout);
    CHECK (readBack.editor.style == FollowStyle::continuousScrolling);
    CHECK (readBack.overviewDrawnFrom == OverviewDrawnFrom::waveform);
}

TEST_CASE ("After upgrading, the Layout and scales an earlier version saved become the default Layout", "[preferences]")
{
    juce::PropertySet settings;
    settings.setValue ("layout", "1:waveform/0/0.5/0.5/ff102030/fff0a35e;3:spectrogram");
    settings.setValue ("amplitudeScale", "decibel");
    settings.setValue ("decibelFloor", "-90");
    settings.setValue ("frequencyScale", "linear");

    const auto expected = Layout::make ({ { 1, { { LayerKind::waveform, 0.0, 0.5 } } }, { 3, { LayerKind::spectrogram } } })
                              ->withLayerOpacity (0, LayerKind::waveform, 0.5)
                              .withLayerColour (0, LayerKind::waveform, 0, 0xff102030)
                              .withAmplitudeScale (AmplitudeScale::decibel)
                              .withDecibelFloor (DecibelFloor::minus90)
                              .withFrequencyScale (FrequencyScale::linear);

    CHECK (readPreferences (settings).defaultLayout == expected);
}

TEST_CASE ("After upgrading, scales an earlier version saved without a Layout apply to the factory default Lanes", "[preferences]")
{
    juce::PropertySet settings;
    settings.setValue ("amplitudeScale", "decibel");

    CHECK (readPreferences (settings).defaultLayout == Layout::getDefault().withAmplitudeScale (AmplitudeScale::decibel));
}

TEST_CASE ("Once the default Layout is saved, the Layout and scales of an earlier version are no longer read", "[preferences]")
{
    juce::PropertySet settings;
    settings.setValue ("layout", "1:spectrogram");
    settings.setValue ("amplitudeScale", "decibel");
    settings.setValue ("frequencyScale", "linear");

    Preferences chosen;
    chosen.defaultLayout = Layout::getDefault().withDecibelFloor (DecibelFloor::minus48);
    writePreferences (chosen, settings);

    CHECK (readPreferences (settings).defaultLayout == chosen.defaultLayout);
}

TEST_CASE ("Scales of an earlier version that are not valid become the factory default's", "[preferences]")
{
    juce::PropertySet settings;

    SECTION ("An unknown Amplitude scale: Linear")
    {
        settings.setValue ("amplitudeScale", "logarithmic");
        CHECK (readPreferences (settings).defaultLayout.getAmplitudeScale() == AmplitudeScale::linear);
    }

    SECTION ("A Decibel floor not in the list: −60 dBFS")
    {
        for (const auto* stored : { "-50", "0", "-120", "60", "quiet", "-60.7", "-48dB" })
        {
            settings.setValue ("decibelFloor", stored);
            CAPTURE (stored);
            CHECK (readPreferences (settings).defaultLayout.getDecibelFloor() == DecibelFloor::minus60);
        }
    }

    SECTION ("An unknown Frequency scale: Mel")
    {
        for (const auto* stored : { "logarithmic", "Linear", "linear ", "" })
        {
            settings.setValue ("frequencyScale", stored);
            CAPTURE (stored);
            CHECK (readPreferences (settings).defaultLayout.getFrequencyScale() == FrequencyScale::mel);
        }
    }
}

TEST_CASE ("A Layout of an earlier version that cannot be read, or that breaks a rule of every Layout, becomes the factory default", "[preferences]")
{
    juce::PropertySet settings;

        for (const auto* stored : {
                 "",                             // no Lanes
                 "1:waveform;",                  // a Lane with no height share
                 "1:",                           // no Layer in any Lane
                 "1:;2:",                        // no Layer in several Lanes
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
                 "1:waveform/0/inf",             //
                 "1:waveform/0/1/0.5/ff5ec8f0",  // fewer colours than the Layer has
                 "1:waveformLeft/0/1/0.5/ff5ec8f0/fff0a35e", // more
                 "1:spectrogram/0/1/0.5/ff5ec8f0", //
                 "1:waveform/0/1/0.5",           // an opacity without the colours, or a colour without the opacity
                 "1:waveformLeft/0/1/ff5ec8f0",  //
                 "1:spectrogram/0/1/1.5",        // an opacity outside 0 to 1
                 "1:spectrogram/0/1/-0.5",       //
                 "1:spectrogram/0/1/nan",        //
                 "1:spectrogram/0/1/x",          //
                 "1:waveformLeft/0/1/1/5ec8f0",  // a colour that is not 8 hex digits
                 "1:waveformLeft/0/1/1/FF5EC8F0", //
                 "1:waveformLeft/0/1/1/0xff5ec8", //
                 "1:waveformLeft/0/1/1/ff5ec8g0", //
                 "1:waveformLeft/0/1/1/805ec8f0" }) // a colour that is not opaque
        {
            settings.setValue ("layout", stored);
            CAPTURE (stored);
            CHECK (readPreferences (settings).defaultLayout == Layout::getDefault());
        }
}

TEST_CASE ("A Layout of the first versions, without Layer places, opacity or colours, becomes a default Layout with every Layer at full height, opaque, in its default colours", "[preferences]")
{
    juce::PropertySet settings;
    settings.setValue ("layout", "1:;3:spectrogram,waveformLeft,waveformRight");

    const auto expected = Layout::make ({ { 1, {} },
                                          { 3, { LayerKind::spectrogram, LayerKind::waveformLeft, LayerKind::waveformRight } } });
    REQUIRE (expected.has_value());
    CHECK (readPreferences (settings).defaultLayout == *expected);
}

TEST_CASE ("A default Layout saved in the settings that cannot be read becomes the factory default", "[preferences]")
{
    juce::PropertySet settings;
    settings.setValue ("defaultLayout", "not XML at all");
    settings.setValue ("layout", "1:spectrogram"); // not read once the default Layout has been saved

    CHECK (readPreferences (settings).defaultLayout == Layout::getDefault());
}

TEST_CASE ("A fresh install's Overview is drawn from the Spectrogram", "[preferences]")
{
    const juce::PropertySet empty;
    CHECK (readPreferences (empty).overviewDrawnFrom == OverviewDrawnFrom::spectrogram);
}

TEST_CASE ("The Overview drawn from the Waveform survives being saved and read back, leaving the other Preferences as they were", "[preferences]")
{
    Preferences chosen;
    chosen.editor.style = FollowStyle::continuousScrolling;
    chosen.overviewDrawnFrom = OverviewDrawnFrom::waveform;

    juce::PropertySet settings;
    writePreferences (chosen, settings);
    const auto readBack = readPreferences (settings);

    CHECK (readBack.overviewDrawnFrom == OverviewDrawnFrom::waveform);
    CHECK (readBack.editor.style == FollowStyle::continuousScrolling);
    CHECK (readBack.defaultLayout == Layout::getDefault());
}
