#include "Preferences.h"

#include <algorithm>
#include <cmath>

namespace diffuscore
{
namespace
{
const juce::String pageTurnValue = "pageTurn";
const juce::String continuousScrollingValue = "continuousScrolling";

/** Settings keys for one mode's Follow: "<mode>FollowStyle" and "<mode>PlayheadFraction". */
struct FollowKeys
{
    explicit FollowKeys (const juce::String& mode)
        : style (mode + "FollowStyle")
        , playheadFraction (mode + "PlayheadFraction")
    {
    }

    juce::String style, playheadFraction;
};

const FollowKeys editorKeys { "editor" };

const juce::String amplitudeScaleKey = "amplitudeScale";
const juce::String linearValue = "linear";
const juce::String decibelValue = "decibel";

const juce::String decibelFloorKey = "decibelFloor"; // in dBFS, e.g. -60

AmplitudeScale readAmplitudeScale (const juce::PropertySet& settings)
{
    return settings.getValue (amplitudeScaleKey) == decibelValue ? AmplitudeScale::decibel : AmplitudeScale::linear;
}

DecibelFloor readDecibelFloor (const juce::PropertySet& settings)
{
    const auto stored = settings.getValue (decibelFloorKey);

    for (const auto floor : allDecibelFloors)
        if (stored == juce::String (static_cast<int> (floor)))
            return floor;

    return Preferences {}.decibelFloor;
}

FollowPreferences readFollow (const juce::PropertySet& settings, const FollowKeys& keys)
{
    FollowPreferences follow;

    if (settings.getValue (keys.style) == continuousScrollingValue)
        follow.style = FollowStyle::continuousScrolling;

    if (const auto fraction = settings.getDoubleValue (keys.playheadFraction, Follow::defaultPlayheadFraction); std::isfinite (fraction))
        follow.playheadFraction = std::clamp (fraction, Follow::minPlayheadFraction, Follow::maxPlayheadFraction);

    return follow;
}

void writeFollow (const FollowPreferences& follow, juce::PropertySet& settings, const FollowKeys& keys)
{
    settings.setValue (keys.style, follow.style == FollowStyle::continuousScrolling ? continuousScrollingValue : pageTurnValue);
    settings.setValue (keys.playheadFraction, follow.playheadFraction);
}
} // namespace

Preferences readPreferences (const juce::PropertySet& settings)
{
    Preferences preferences;
    preferences.editor = readFollow (settings, editorKeys);
    preferences.amplitudeScale = readAmplitudeScale (settings);
    preferences.decibelFloor = readDecibelFloor (settings);
    return preferences;
}

void writePreferences (const Preferences& preferences, juce::PropertySet& settings)
{
    writeFollow (preferences.editor, settings, editorKeys);
    settings.setValue (amplitudeScaleKey, preferences.amplitudeScale == AmplitudeScale::decibel ? decibelValue : linearValue);
    settings.setValue (decibelFloorKey, static_cast<int> (preferences.decibelFloor));
}
} // namespace diffuscore
