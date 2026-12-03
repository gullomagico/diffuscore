#include "Layer.h"

#include "SpectrogramImage.h"
#include "WaveformImage.h"

namespace diffuscore
{
namespace
{
/** An image of the Layer at the area's size in physical pixels, rendered again only when the size or
    the Visible Range changes, or when forgotten. */
class CachedImage
{
public:
    template <typename Render>
    const juce::Image& get (juce::Graphics& g, juce::Rectangle<int> area, const VisibleRange& range, Render&& render)
    {
        const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        const auto width = juce::roundToInt ((float) area.getWidth() * scale);
        const auto height = juce::roundToInt ((float) area.getHeight() * scale);

        if (! image.isValid() || image.getWidth() != width || image.getHeight() != height || imageRange != range)
        {
            image = render (width, height);
            imageRange = range;
        }

        return image;
    }

    void forget() { image = {}; }

private:
    juce::Image image;
    std::optional<VisibleRange> imageRange; // the Visible Range the image was rendered for
};

/** The Waveform: of every Channel, with "L" / "R" labels in its left corners for a stereo Source; or of one
    Channel (Waveform L or R), drawn like mono, with its label in the same corner for a stereo Source. The Waveform
    and its labels are in the Layer's colours. */
class WaveformLayer final : public Layer
{
public:
    explicit WaveformLayer (LayerKind kindToDraw)
        : kind (kindToDraw)
    {
    }

    bool isReady (const SourceAnalyses& analyses) const override { return analyses.getWaveform() != nullptr; }
    double getProgress (const SourceAnalyses& analyses) const override { return analyses.getWaveformProgress(); }
    juce::String describeProgress() const override { return "Analysing the Waveform..."; }

    void paint (juce::Graphics& g, juce::Rectangle<int> area, const LayerLayout& layout, const SourceAnalyses& analyses,
                const VisibleRange& range) override
    {
        const auto* waveform = analyses.getWaveform();

        if (waveform == nullptr)
            return;

        const auto singleChannel = getSingleChannel (kind, waveform->numChannels);
        const ChannelColours colours { juce::Colour (layout.getChannelColour (0)), juce::Colour (layout.getChannelColour (1)) };

        if (colours != imageColours)
        {
            image.forget(); // drawn in the old colours
            imageColours = colours;
        }

        // Opaque: the image is transparent but for the Waveform, so whatever is drawn under this Layer would show
        // through, not only as the Layer's opacity lets it.
        g.setColour (waveformColours::background);
        g.fillRect (area);

        g.drawImage (image.get (g, area, range, [&] (int width, int height)
                                { return renderWaveformImage (*waveform, range, width, height, amplitudeScale, decibelFloor, colours, singleChannel); }),
                     area.toFloat());

        if (waveform->numChannels < 2)
            return; // the Mono Channel needs no label

        const auto labels = area.reduced (6, 2).removeFromLeft (20);
        g.setFont (12.0f);

        if (singleChannel.has_value())
        {
            g.setColour (colours[(size_t) *singleChannel]);
            // Where the Waveform of every Channel puts it, so Waveform L and R in one Lane keep apart.
            g.drawText (*singleChannel == 0 ? "L" : "R", labels, *singleChannel == 0 ? juce::Justification::topLeft : juce::Justification::bottomLeft);
            return;
        }

        g.setColour (colours[0]);
        g.drawText ("L", labels, juce::Justification::topLeft);
        g.setColour (colours[1]);
        g.drawText ("R", labels, juce::Justification::bottomLeft);
    }

    bool setAmplitudeScale (AmplitudeScale scale, DecibelFloor floor) override
    {
        if (scale == amplitudeScale && floor == decibelFloor)
            return false;

        amplitudeScale = scale;
        decibelFloor = floor;
        image.forget(); // drawn with the old scale
        return true;
    }

    void forgetDrawing() override { image.forget(); }

private:
    LayerKind kind;
    AmplitudeScale amplitudeScale = AmplitudeScale::linear;
    DecibelFloor decibelFloor = DecibelFloor::minus60;
    ChannelColours imageColours; // the colours the image was rendered in
    CachedImage image;
};

/** The Spectrogram. Opaque: it hides whatever is drawn under it, but as the Layer's opacity lets it show. */
class SpectrogramLayer final : public Layer
{
public:
    bool isReady (const SourceAnalyses& analyses) const override { return analyses.getSpectrogram() != nullptr; }
    double getProgress (const SourceAnalyses& analyses) const override { return analyses.getSpectrogramProgress(); }
    juce::String describeProgress() const override { return "Analysing the Spectrogram..."; }

    void paint (juce::Graphics& g, juce::Rectangle<int> area, const LayerLayout&, const SourceAnalyses& analyses,
                const VisibleRange& range) override
    {
        if (const auto* spectrogram = analyses.getSpectrogram())
            g.drawImage (image.get (g, area, range, [&] (int width, int height)
                                    { return renderSpectrogramImage (*spectrogram, range, width, height, frequencyScale); }),
                         area.toFloat());
    }

    bool setFrequencyScale (FrequencyScale scale) override
    {
        if (scale == frequencyScale)
            return false;

        frequencyScale = scale;
        image.forget(); // drawn with the old scale
        return true;
    }

    void forgetDrawing() override { image.forget(); }

private:
    FrequencyScale frequencyScale = FrequencyScale::mel;
    CachedImage image;
};
} // namespace

juce::String describeLayer (LayerKind kind)
{
    switch (kind)
    {
        case LayerKind::waveform: return "Waveform";
        case LayerKind::waveformLeft: return "Waveform L";
        case LayerKind::waveformRight: return "Waveform R";
        case LayerKind::spectrogram: return "Spectrogram";
    }

    jassertfalse;
    return {};
}

std::unique_ptr<Layer> makeLayer (LayerKind kind)
{
    switch (kind)
    {
        case LayerKind::waveform:
        case LayerKind::waveformLeft:
        case LayerKind::waveformRight:
            return std::make_unique<WaveformLayer> (kind);
        case LayerKind::spectrogram:
            return std::make_unique<SpectrogramLayer>();
    }

    jassertfalse;
    return std::make_unique<WaveformLayer> (LayerKind::waveform);
}
} // namespace diffuscore
