#include "Preferences.h"

#include "LayoutText.h"
#include "LayoutXml.h"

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

const juce::String overviewDrawnFromKey = "overviewDrawnFrom";
const juce::String spectrogramValue = "spectrogram";
const juce::String waveformValue = "waveform";

const juce::String defaultLayoutKey = "defaultLayout"; // as layoutToXml() writes it

// Earlier versions kept one Layout for every Source in these, read only to become the default Layout.
const juce::String legacyAmplitudeScaleKey = "amplitudeScale";
const juce::String legacyDecibelFloorKey = "decibelFloor"; // in dBFS, e.g. -60
const juce::String legacyFrequencyScaleKey = "frequencyScale";

// The Layout as text: the Lanes top to bottom, separated by ";", each as "<height share>:<Layers in drawing order>"
// with the Layers separated by ",", each as "<kind>/<top>/<height>/<opacity>/<colours>", the place in shares of the
// Lane's height, the opacity from 0 to 1 and each colour as 8 hex digits (AARRGGBB), separated by "/", e.g.
// "1:waveform;3:spectrogram,waveform/0/0.25/0.5/ff5ec8f0/fff0a35e"; an empty Lane is just "<height share>:". A Layer
// opaque in its default colours was written as "<kind>/<top>/<height>", or just "<kind>" at the Lane's full height:
// the first versions wrote only the kinds, the next no opacity or colours.
const juce::String legacyLayoutKey = "layout";

OverviewDrawnFrom readOverviewDrawnFrom (const juce::PropertySet& settings)
{
    return settings.getValue (overviewDrawnFromKey) == waveformValue ? OverviewDrawnFrom::waveform : OverviewDrawnFrom::spectrogram;
}

std::optional<LayerLayout> layerLayoutFromText (const juce::String& text)
{
    const auto parts = juce::StringArray::fromTokens (text, "/", {});
    const auto kind = layoutText::toKind (parts[0]);

    if (! kind.has_value())
        return std::nullopt;

    if (parts.size() == 1)
        return LayerLayout { *kind }; // at full height, as the first versions placed every Layer

    const auto hasOpacityAndColours = parts.size() == 4 + (int) getDefaultColours (*kind).size();

    if (parts.size() != 3 && ! hasOpacityAndColours)
        return std::nullopt;

    const auto top = layoutText::toShare (parts[1]);
    const auto height = layoutText::toShare (parts[2]);

    if (! top.has_value() || ! height.has_value())
        return std::nullopt;

    LayerLayout layer { *kind, *top, *height }; // Layout::make() checks the place, and the opacity and colours

    if (! hasOpacityAndColours)
        return layer; // opaque, in its default colours, as earlier versions drew every Layer

    const auto opacity = layoutText::toShare (parts[3]);

    if (! opacity.has_value())
        return std::nullopt;

    layer.opacity = *opacity;

    for (size_t i = 0; i < layer.colours.size(); ++i)
    {
        const auto colour = layoutText::toColour (parts[4 + (int) i]);

        if (! colour.has_value())
            return std::nullopt;

        layer.colours[i] = *colour;
    }

    return layer;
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

/** The Layout and scales an earlier version saved, as a default Layout. */
Layout readLegacyLayout (const juce::PropertySet& settings)
{
    const auto& factory = Layout::getDefault();

    return layoutFromText (settings.getValue (legacyLayoutKey))
        .value_or (factory)
        .withAmplitudeScale (layoutText::toAmplitudeScale (settings.getValue (legacyAmplitudeScaleKey)).value_or (factory.getAmplitudeScale()))
        .withDecibelFloor (layoutText::toDecibelFloor (settings.getValue (legacyDecibelFloorKey)).value_or (factory.getDecibelFloor()))
        .withFrequencyScale (layoutText::toFrequencyScale (settings.getValue (legacyFrequencyScaleKey)).value_or (factory.getFrequencyScale()));
}

Layout readDefaultLayout (const juce::PropertySet& settings)
{
    if (! settings.containsKey (defaultLayoutKey))
        return readLegacyLayout (settings);

    const auto xml = settings.getXmlValue (defaultLayoutKey);
    return xml != nullptr && xml->hasTagName ("Layout") ? layoutFromXml (*xml) : Layout::getDefault();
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
    preferences.overviewDrawnFrom = readOverviewDrawnFrom (settings);
    preferences.defaultLayout = readDefaultLayout (settings);
    return preferences;
}

void writePreferences (const Preferences& preferences, juce::PropertySet& settings)
{
    writeFollow (preferences.editor, settings, editorKeys);
    settings.setValue (overviewDrawnFromKey, preferences.overviewDrawnFrom == OverviewDrawnFrom::waveform ? waveformValue : spectrogramValue);

    const auto layout = layoutToXml (preferences.defaultLayout);
    settings.setValue (defaultLayoutKey, layout.get());

    for (const auto& key : { legacyLayoutKey, legacyAmplitudeScaleKey, legacyDecibelFloorKey, legacyFrequencyScaleKey })
        settings.removeValue (key);
}
} // namespace diffuscore
