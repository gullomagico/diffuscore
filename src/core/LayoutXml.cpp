#include "LayoutXml.h"

#include "LayoutText.h"

#include <algorithm>

namespace diffuscore
{
namespace
{
const juce::Identifier layoutTag { "Layout" };
const juce::Identifier laneTag { "Lane" };
const juce::Identifier layerTag { "Layer" };
const juce::Identifier amplitudeScaleAttribute { "amplitudeScale" };
const juce::Identifier decibelFloorAttribute { "decibelFloor" };
const juce::Identifier frequencyScaleAttribute { "frequencyScale" };
const juce::Identifier heightShareAttribute { "heightShare" };
const juce::Identifier kindAttribute { "kind" };
const juce::Identifier topAttribute { "top" };
const juce::Identifier heightAttribute { "height" };
const juce::Identifier opacityAttribute { "opacity" };
const juce::Identifier coloursAttribute { "colours" };

// How far past the Lane's bottom a Layer may reach by rounding alone, as Layout::make() allows.
constexpr double shareTolerance = 1e-9;

int readHeightShare (const juce::XmlElement& lane)
{
    const auto text = lane.getStringAttribute (heightShareAttribute);

    if (text.isEmpty() || text.length() > 9 || ! text.containsOnly ("0123456789") || text.getIntValue() <= 0)
        return 1;

    return text.getIntValue();
}

std::optional<LayerLayout> readLayer (const juce::XmlElement& element)
{
    const auto kind = layoutText::toKind (element.getStringAttribute (kindAttribute));

    if (! kind.has_value())
        return std::nullopt;

    LayerLayout layer { *kind };

    const auto top = layoutText::toShare (element.getStringAttribute (topAttribute));
    const auto height = layoutText::toShare (element.getStringAttribute (heightAttribute));

    // Written so that NaN fails.
    if (top.has_value() && height.has_value() && *top >= 0.0 && *height > 0.0 && *top + *height <= 1.0 + shareTolerance)
    {
        layer.top = *top;
        layer.height = *height;
    }

    if (const auto opacity = layoutText::toShare (element.getStringAttribute (opacityAttribute));
        opacity.has_value() && *opacity >= 0.0 && *opacity <= 1.0)
        layer.opacity = *opacity;

    const auto colourTexts = juce::StringArray::fromTokens (element.getStringAttribute (coloursAttribute), " ", {});

    if ((size_t) colourTexts.size() == layer.colours.size())
    {
        std::vector<ArgbColour> colours;

        for (const auto& text : colourTexts)
            if (const auto colour = layoutText::toColour (text); colour.has_value() && (*colour >> 24) == 0xff)
                colours.push_back (*colour);

        if (colours.size() == layer.colours.size())
            layer.colours = std::move (colours);
    }

    return layer;
}
} // namespace

std::unique_ptr<juce::XmlElement> layoutToXml (const Layout& layout)
{
    auto element = std::make_unique<juce::XmlElement> (layoutTag);
    element->setAttribute (amplitudeScaleAttribute, layoutText::fromAmplitudeScale (layout.getAmplitudeScale()));
    element->setAttribute (decibelFloorAttribute, layoutText::fromDecibelFloor (layout.getDecibelFloor()));
    element->setAttribute (frequencyScaleAttribute, layoutText::fromFrequencyScale (layout.getFrequencyScale()));

    for (const auto& lane : layout.getLanes())
    {
        auto* laneElement = element->createNewChildElement (laneTag);
        laneElement->setAttribute (heightShareAttribute, lane.heightShare);

        for (const auto& layer : lane.layers)
        {
            auto* layerElement = laneElement->createNewChildElement (layerTag);
            layerElement->setAttribute (kindAttribute, layoutText::fromKind (layer.kind));
            layerElement->setAttribute (topAttribute, layoutText::fromShare (layer.top));
            layerElement->setAttribute (heightAttribute, layoutText::fromShare (layer.height));
            layerElement->setAttribute (opacityAttribute, layoutText::fromShare (layer.opacity));

            if (! layer.colours.empty())
            {
                juce::StringArray colours;

                for (const auto colour : layer.colours)
                    colours.add (layoutText::fromColour (colour));

                layerElement->setAttribute (coloursAttribute, colours.joinIntoString (" "));
            }
        }
    }

    return element;
}

Layout layoutFromXml (const juce::XmlElement& element)
{
    const auto& factory = Layout::getDefault();
    std::vector<LaneLayout> lanes;

    for (const auto* laneElement : element.getChildWithTagNameIterator (laneTag.toString()))
    {
        LaneLayout lane { readHeightShare (*laneElement), {} };

        for (const auto* layerElement : laneElement->getChildWithTagNameIterator (layerTag.toString()))
            if (const auto layer = readLayer (*layerElement); layer.has_value() && ! lane.has (layer->kind))
                lane.layers.push_back (*layer);

        lanes.push_back (std::move (lane));
    }

    return Layout::make (std::move (lanes))
        .value_or (factory)
        .withAmplitudeScale (layoutText::toAmplitudeScale (element.getStringAttribute (amplitudeScaleAttribute)).value_or (factory.getAmplitudeScale()))
        .withDecibelFloor (layoutText::toDecibelFloor (element.getStringAttribute (decibelFloorAttribute)).value_or (factory.getDecibelFloor()))
        .withFrequencyScale (layoutText::toFrequencyScale (element.getStringAttribute (frequencyScaleAttribute)).value_or (factory.getFrequencyScale()));
}
} // namespace diffuscore
