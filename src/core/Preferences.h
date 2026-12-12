#pragma once

#include "Follow.h"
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

    /** What the Overview is drawn from, in both modes so the Score looks the same in rehearsal and in concert.
        Not part of the Layout: no Sign is placed over it (ADR-0010). */
    OverviewDrawnFrom overviewDrawnFrom = OverviewDrawnFrom::spectrogram;

    /** The Layout a new Score starts from, as a copy it then changes on its own (ADR-0010): by factory default,
        Layout::getDefault(). */
    Layout defaultLayout = Layout::getDefault();
};

/** Reads the Preferences from the app's settings, using the default for any that is missing or not valid.
    Settings written before the Layout belonged to the Score (ADR-0010) have no default Layout: the Layout and scales
    they hold become it, so the first new Score looks as the performer's screen did. */
Preferences readPreferences (const juce::PropertySet& settings);

/** Writes the Preferences to the app's settings, dropping the Layout and scales of earlier versions; save them
    afterwards. */
void writePreferences (const Preferences& preferences, juce::PropertySet& settings);
} // namespace diffuscore
