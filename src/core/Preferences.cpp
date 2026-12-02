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

// The Layout as text: the Lanes top to bottom, separated by ";", each as "<height share>:<Layers in drawing order>"
// with the Layers separated by ",", e.g. "1:waveform;3:spectrogram".
const juce::String layoutKey = "layout";

struct LayerName
{
    LayerKind kind;
    const char* name;
};

constexpr LayerName layerNames[] {
    { LayerKind::waveform, "waveform" },
    { LayerKind::waveformLeft, "waveformLeft" },
    { LayerKind::waveformRight, "waveformRight" },
    { LayerKind::spectrogram, "spectrogram" },
};

juce::String toText (LayerKind kind)
{
    for (const auto& entry : layerNames)
        if (entry.kind == kind)
            return entry.name;

    jassertfalse;
    return {};
}

std::optional<LayerKind> layerFromText (const juce::String& text)
{
    for (const auto& entry : layerNames)
        if (text == entry.name)
            return entry.kind;

    return std::nullopt;
}

juce::String toText (const Layout& layout)
{
    juce::StringArray lanes;

    for (const auto& lane : layout.getLanes())
    {
        juce::StringArray layers;

        for (const auto kind : lane.layers)
            layers.add (toText (kind));

        lanes.add (juce::String (lane.heightShare) + ":" + layers.joinIntoString (","));
    }

    return lanes.joinIntoString (";");
}

std::optional<Layout> layoutFromText (const juce::String& text)
{
    std::vector<LaneLayout> lanes;

    for (const auto& laneText : juce::StringArray::fromTokens (text, ";", {}))
    {
        const auto share = laneText.upToFirstOccurrenceOf (":", false, false);

        if (! laneText.contains (":") || share.isEmpty() || ! share.containsOnly ("0123456789") || share.length() > 6)
            return std::nullopt;

        LaneLayout lane { share.getIntValue(), {} };

        for (const auto& layerText : juce::StringArray::fromTokens (laneText.fromFirstOccurrenceOf (":", false, false), ",", {}))
        {
            const auto kind = layerFromText (layerText);

            if (! kind.has_value())
                return std::nullopt;

            lane.layers.push_back (*kind);
        }

        lanes.push_back (std::move (lane));
    }

    return Layout::make (std::move (lanes)); // none if the Layout breaks a rule
}

Layout readLayout (const juce::PropertySet& settings)
{
    return layoutFromText (settings.getValue (layoutKey)).value_or (Layout::getDefault());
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
    preferences.layout = readLayout (settings);
    return preferences;
}

void writePreferences (const Preferences& preferences, juce::PropertySet& settings)
{
    writeFollow (preferences.editor, settings, editorKeys);
    settings.setValue (amplitudeScaleKey, preferences.amplitudeScale == AmplitudeScale::decibel ? decibelValue : linearValue);
    settings.setValue (decibelFloorKey, static_cast<int> (preferences.decibelFloor));
    settings.setValue (layoutKey, toText (preferences.layout));
}
} // namespace diffuscore
