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

/** The Waveform of every Channel, with "L" / "R" labels in its left corner for a stereo Source; or, not drawn
    yet, the Waveform of one Channel (only its background so far). */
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

    void paintBackground (juce::Graphics& g, juce::Rectangle<int> area) const override
    {
        g.setColour (waveformColours::background);
        g.fillRect (area);
    }

    void paint (juce::Graphics& g, juce::Rectangle<int> area, const SourceAnalyses& analyses, const VisibleRange& range) override
    {
        const auto* waveform = analyses.getWaveform();

        if (waveform == nullptr || kind != LayerKind::waveform)
            return; // the Waveform of one Channel is drawn from a later version on

        g.drawImage (image.get (g, area, range, [&] (int width, int height)
                                { return renderWaveformImage (*waveform, range, width, height, amplitudeScale, decibelFloor); }),
                     area.toFloat());

        if (waveform->numChannels >= 2)
        {
            const auto labels = area.reduced (6, 2).removeFromLeft (20);
            g.setFont (12.0f);
            g.setColour (waveformColours::left);
            g.drawText ("L", labels, juce::Justification::topLeft);
            g.setColour (waveformColours::right);
            g.drawText ("R", labels, juce::Justification::bottomLeft);
        }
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
    CachedImage image;
};

/** The Spectrogram. Opaque, so always the bottom Layer of its Lane. */
class SpectrogramLayer final : public Layer
{
public:
    bool isReady (const SourceAnalyses& analyses) const override { return analyses.getSpectrogram() != nullptr; }
    double getProgress (const SourceAnalyses& analyses) const override { return analyses.getSpectrogramProgress(); }
    juce::String describeProgress() const override { return "Analysing the Spectrogram..."; }

    void paint (juce::Graphics& g, juce::Rectangle<int> area, const SourceAnalyses& analyses, const VisibleRange& range) override
    {
        if (const auto* spectrogram = analyses.getSpectrogram())
            g.drawImage (image.get (g, area, range, [&] (int width, int height)
                                    { return renderSpectrogramImage (*spectrogram, range, width, height); }),
                         area.toFloat());
    }

    void forgetDrawing() override { image.forget(); }

private:
    CachedImage image;
};
} // namespace

void Layer::paintBackground (juce::Graphics&, juce::Rectangle<int>) const
{
    // Nothing: the dividers' colour shows through.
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
