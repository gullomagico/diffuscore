#include "LayoutText.h"

#include <array>
#include <charconv>
#include <system_error>

namespace diffuscore::layoutText
{
namespace
{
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

const juce::String linearValue = "linear";
const juce::String decibelValue = "decibel";
const juce::String melValue = "mel";
} // namespace

juce::String fromKind (LayerKind kind)
{
    for (const auto& entry : layerNames)
        if (entry.kind == kind)
            return entry.name;

    jassertfalse;
    return {};
}

std::optional<LayerKind> toKind (const juce::String& text)
{
    for (const auto& entry : layerNames)
        if (text == entry.name)
            return entry.kind;

    return std::nullopt;
}

juce::String fromShare (double share)
{
    std::array<char, 32> buffer {};
    const auto result = std::to_chars (buffer.data(), buffer.data() + buffer.size(), share);
    jassert (result.ec == std::errc {});
    return juce::String (buffer.data(), (size_t) (result.ptr - buffer.data()));
}

std::optional<double> toShare (const juce::String& text)
{
    const auto utf8 = text.toStdString();
    auto share = 0.0;
    const auto result = std::from_chars (utf8.data(), utf8.data() + utf8.size(), share);

    if (result.ec != std::errc {} || result.ptr != utf8.data() + utf8.size())
        return std::nullopt;

    return share;
}

juce::String fromColour (ArgbColour colour)
{
    return juce::String::toHexString ((int) colour).paddedLeft ('0', 8);
}

std::optional<ArgbColour> toColour (const juce::String& text)
{
    if (text.length() != 8 || ! text.containsOnly ("0123456789abcdef"))
        return std::nullopt;

    return (ArgbColour) text.getHexValue32();
}

juce::String fromAmplitudeScale (AmplitudeScale scale)
{
    return scale == AmplitudeScale::decibel ? decibelValue : linearValue;
}

std::optional<AmplitudeScale> toAmplitudeScale (const juce::String& text)
{
    if (text == linearValue)
        return AmplitudeScale::linear;

    if (text == decibelValue)
        return AmplitudeScale::decibel;

    return std::nullopt;
}

juce::String fromDecibelFloor (DecibelFloor floor)
{
    return juce::String (static_cast<int> (floor));
}

std::optional<DecibelFloor> toDecibelFloor (const juce::String& text)
{
    for (const auto floor : allDecibelFloors)
        if (text == fromDecibelFloor (floor))
            return floor;

    return std::nullopt;
}

juce::String fromFrequencyScale (FrequencyScale scale)
{
    return scale == FrequencyScale::linear ? linearValue : melValue;
}

std::optional<FrequencyScale> toFrequencyScale (const juce::String& text)
{
    if (text == melValue)
        return FrequencyScale::mel;

    if (text == linearValue)
        return FrequencyScale::linear;

    return std::nullopt;
}
} // namespace diffuscore::layoutText
