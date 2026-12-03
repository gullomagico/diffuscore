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

const juce::String frequencyScaleKey = "frequencyScale";
const juce::String melValue = "mel"; // or linearValue

const juce::String overviewDrawnFromKey = "overviewDrawnFrom";
const juce::String spectrogramValue = "spectrogram";
const juce::String waveformValue = "waveform";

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

FrequencyScale readFrequencyScale (const juce::PropertySet& settings)
{
    return settings.getValue (frequencyScaleKey) == linearValue ? FrequencyScale::linear : FrequencyScale::mel;
}

OverviewDrawnFrom readOverviewDrawnFrom (const juce::PropertySet& settings)
{
    return settings.getValue (overviewDrawnFromKey) == waveformValue ? OverviewDrawnFrom::waveform : OverviewDrawnFrom::spectrogram;
}

// The Layout as text: the Lanes top to bottom, separated by ";", each as "<height share>:<Layers in drawing order>"
// with the Layers separated by ",", each as "<kind>/<top>/<height>/<opacity>/<colours>", the place in shares of the
// Lane's height, the opacity from 0 to 1 and each colour as 8 hex digits (AARRGGBB), separated by "/", e.g.
// "1:waveform;3:spectrogram,waveform/0/0.25/0.5/ff5ec8f0/fff0a35e"; an empty Lane is just "<height share>:". A Layer
// opaque in its default colours is written as "<kind>/<top>/<height>", or just "<kind>" at the Lane's full height, as
// earlier versions wrote every Layer: the first wrote only the kinds, the next no opacity or colours.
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

/** The colour as 8 lowercase hex digits, AARRGGBB. */
juce::String colourToText (ArgbColour colour)
{
    return juce::String::toHexString ((int) colour).paddedLeft ('0', 8);
}

/** The colour these 8 hex digits are, as colourToText() writes them; none for anything else. */
std::optional<ArgbColour> colourFromText (const juce::String& text)
{
    if (text.length() != 8 || ! text.containsOnly ("0123456789abcdef"))
        return std::nullopt;

    return (ArgbColour) text.getHexValue32();
}

juce::String toText (const LayerLayout& layer)
{
    const LayerLayout asNew { layer.kind, layer.top, layer.height };

    if (layer != asNew)
    {
        auto text = toText (layer.kind) + "/" + shareToText (layer.top) + "/" + shareToText (layer.height) + "/" + shareToText (layer.opacity);

        for (const auto colour : layer.colours)
            text << "/" << colourToText (colour);

        return text;
    }

    if (juce::exactlyEqual (layer.top, 0.0) && juce::exactlyEqual (layer.height, 1.0))
        return toText (layer.kind); // as the first versions wrote every Layer

    return toText (layer.kind) + "/" + shareToText (layer.top) + "/" + shareToText (layer.height);
}

std::optional<LayerLayout> layerLayoutFromText (const juce::String& text)
{
    const auto parts = juce::StringArray::fromTokens (text, "/", {});
    const auto kind = layerFromText (parts[0]);

    if (! kind.has_value())
        return std::nullopt;

    if (parts.size() == 1)
        return LayerLayout { *kind }; // at full height, as the first versions placed every Layer

    const auto hasOpacityAndColours = parts.size() == 4 + (int) getDefaultColours (*kind).size();

    if (parts.size() != 3 && ! hasOpacityAndColours)
        return std::nullopt;

    const auto top = shareFromText (parts[1]);
    const auto height = shareFromText (parts[2]);

    if (! top.has_value() || ! height.has_value())
        return std::nullopt;

    LayerLayout layer { *kind, *top, *height }; // Layout::make() checks the place, and the opacity and colours

    if (! hasOpacityAndColours)
        return layer; // opaque, in its default colours, as earlier versions drew every Layer

    const auto opacity = shareFromText (parts[3]);

    if (! opacity.has_value())
        return std::nullopt;

    layer.opacity = *opacity;

    for (size_t i = 0; i < layer.colours.size(); ++i)
    {
        const auto colour = colourFromText (parts[4 + (int) i]);

        if (! colour.has_value())
            return std::nullopt;

        layer.colours[i] = *colour;
    }

    return layer;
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
    preferences.frequencyScale = readFrequencyScale (settings);
    preferences.overviewDrawnFrom = readOverviewDrawnFrom (settings);
    preferences.layout = readLayout (settings);
    return preferences;
}

void writePreferences (const Preferences& preferences, juce::PropertySet& settings)
{
    writeFollow (preferences.editor, settings, editorKeys);
    settings.setValue (amplitudeScaleKey, preferences.amplitudeScale == AmplitudeScale::decibel ? decibelValue : linearValue);
    settings.setValue (decibelFloorKey, static_cast<int> (preferences.decibelFloor));
    settings.setValue (frequencyScaleKey, preferences.frequencyScale == FrequencyScale::linear ? linearValue : melValue);
    settings.setValue (overviewDrawnFromKey, preferences.overviewDrawnFrom == OverviewDrawnFrom::waveform ? waveformValue : spectrogramValue);
    settings.setValue (layoutKey, toText (preferences.layout));
}
} // namespace diffuscore
