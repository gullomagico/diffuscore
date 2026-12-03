#pragma once

#include "AmplitudeScale.h"
#include "Follow.h"
#include "FrequencyScale.h"
#include "Layout.h"
#include "Overview.h"

#include <juce_core/juce_core.h>

namespace diffuscore
{
/** How Follow moves the Visible Range in one mode. Each mode has its own (ADR-0004). */
struct FollowPreferences
{
    FollowStyle style = FollowStyle::pageTurn;

    /** Where the Playhead stays across the width with continuous scrolling (0 = left edge, 1 = right edge),
        between Follow::minPlayheadFraction and Follow::maxPlayheadFraction. */
    double playheadFraction = Follow::defaultPlayheadFraction;
};

/** The performer's choices of how DiffuScore behaves where it is a matter of practice (ADR-0004),
    each with a default that serves a new performer without touching anything. */
struct Preferences
{
    /** Follow in Editor mode: page turn by default. Performance mode gets its own when it exists. */
    FollowPreferences editor;

    /** How the Waveform maps amplitude to height, in both modes so the Score looks the same in rehearsal and in concert. */
    AmplitudeScale amplitudeScale = AmplitudeScale::linear;

    /** The quietest level the Waveform shows with the Decibel Amplitude scale. */
    DecibelFloor decibelFloor = DecibelFloor::minus60;

    /** How the Spectrogram maps frequency to height, in both modes so the Score looks the same in rehearsal and in concert. */
    FrequencyScale frequencyScale = FrequencyScale::mel;

    /** What the Overview is drawn from, in both modes so the Score looks the same in rehearsal and in concert.
        Not part of the Layout, so resetting the Layout leaves it as it is. */
    OverviewDrawnFrom overviewDrawnFrom = OverviewDrawnFrom::spectrogram;

    /** The Lanes and their Layers, in both modes so the Score looks the same in rehearsal and in concert (ADR-0008). */
    Layout layout = Layout::getDefault();
};

/** Reads the Preferences from the app's settings, using the default for any that is missing or not valid. */
Preferences readPreferences (const juce::PropertySet& settings);

/** Writes the Preferences to the app's settings; save them afterwards. */
void writePreferences (const Preferences& preferences, juce::PropertySet& settings);
} // namespace diffuscore
