#include "Preferences.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <system_error>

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
// with the Layers separated by ",", each as "<kind>/<top>/<height>" in shares of the Lane's height, or just "<kind>"
// at the Lane's full height, e.g. "1:waveform;3:spectrogram,waveform/0/0.25". Earlier versions wrote only the kinds.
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

/** The shortest text that reads back as exactly this number. */
juce::String shareToText (double share)
{
    std::array<char, 32> buffer {};
    const auto result = std::to_chars (buffer.data(), buffer.data() + buffer.size(), share);
    jassert (result.ec == std::errc {});
    return juce::String (buffer.data(), (size_t) (result.ptr - buffer.data()));
}

/** The number this whole text is, written as shareToText() writes it; none for anything else. */
std::optional<double> shareFromText (const juce::String& text)
{
    const auto utf8 = text.toStdString();
    auto share = 0.0;
    const auto result = std::from_chars (utf8.data(), utf8.data() + utf8.size(), share);

    if (result.ec != std::errc {} || result.ptr != utf8.data() + utf8.size())
        return std::nullopt;

    return share;
}

juce::String toText (const LayerLayout& layer)
{
    if (juce::exactlyEqual (layer.top, 0.0) && juce::exactlyEqual (layer.height, 1.0))
        return toText (layer.kind); // as earlier versions wrote every Layer

    return toText (layer.kind) + "/" + shareToText (layer.top) + "/" + shareToText (layer.height);
}

std::optional<LayerLayout> layerLayoutFromText (const juce::String& text)
{
    const auto parts = juce::StringArray::fromTokens (text, "/", {});

    if (parts.size() != 1 && parts.size() != 3)
        return std::nullopt;

    const auto kind = layerFromText (parts[0]);

    if (! kind.has_value())
        return std::nullopt;

    if (parts.size() == 1)
        return LayerLayout { *kind }; // at full height, as earlier versions placed every Layer

    const auto top = shareFromText (parts[1]);
    const auto height = shareFromText (parts[2]);

    if (! top.has_value() || ! height.has_value())
        return std::nullopt;

    return LayerLayout { *kind, *top, *height }; // Layout::make() checks the place
}

juce::String toText (const Layout& layout)
{
    juce::StringArray lanes;

    for (const auto& lane : layout.getLanes())
    {
        juce::StringArray layers;

        for (const auto& layer : lane.layers)
            layers.add (toText (layer));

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
            const auto layer = layerLayoutFromText (layerText);

            if (! layer.has_value())
                return std::nullopt;

            lane.layers.push_back (*layer);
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
