#include "Lane.h"

#include <algorithm>

namespace diffuscore
{
namespace
{
// How opaque a Waveform Layer is when drawn over the Spectrogram, so the Spectrogram shows through it. Fixed for
// now: no Preference until a visual review, along with the colours.
constexpr float waveformOpacityOverSpectrogram = 0.65f;
} // namespace

Lane::Lane (const SourceAnalyses& analysesToDraw, const LaneLayout& layout)
    : analyses (analysesToDraw)
{
    jassert (! layout.layers.empty()); // a valid Layout always has some

    for (const auto kind : layout.layers)
        layers.push_back (makeLayer (kind));

    // The Spectrogram is always the bottom Layer, so every other Layer is drawn over it.
    layersOverSpectrogram = layout.has (LayerKind::spectrogram);

    // The LanesView handles the mouse over every Lane; a Lane's own children (the progress bar) still catch clicks.
    setInterceptsMouseClicks (false, true);
    addChildComponent (progressBar);
    updateProgress();
}

bool Lane::canDraw() const
{
    return std::all_of (layers.begin(), layers.end(), [this] (const auto& layer) { return layer->isReady (analyses); });
}

const Layer* Lane::getSlowestLayer() const
{
    const Layer* slowest = nullptr;

    for (const auto& layer : layers)
        if (! layer->isReady (analyses) && (slowest == nullptr || layer->getProgress (analyses) < slowest->getProgress (analyses)))
            slowest = layer.get();

    return slowest;
}

void Lane::updateProgress()
{
    const auto* slowest = analyses.hasSource() ? getSlowestLayer() : nullptr;
    progressBar.setVisible (slowest != nullptr);

    if (slowest != nullptr)
    {
        progress = slowest->getProgress (analyses);
        progressBar.setTextToDisplay (slowest->describeProgress());
    }
}

void Lane::analysisResultsChanged()
{
    for (auto& layer : layers)
        layer->forgetDrawing();

    updateProgress();
    repaint();
}

void Lane::analysisProgressChanged()
{
    updateProgress();
}

void Lane::setVisibleRange (const std::optional<VisibleRange>& range)
{
    if (range == visibleRange)
        return;

    visibleRange = range;
    repaint();
}

void Lane::setAmplitudeScale (AmplitudeScale scale, DecibelFloor floor)
{
    auto changed = false;

    for (auto& layer : layers)
        changed = layer->setAmplitudeScale (scale, floor) || changed;

    if (changed)
        repaint();
}

void Lane::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds();
    layers.front()->paintBackground (g, area);

    if (! visibleRange.has_value() || area.isEmpty() || ! canDraw())
        return;

    for (size_t i = 0; i < layers.size(); ++i)
    {
        if (i == 0 || ! layersOverSpectrogram)
        {
            layers[i]->paint (g, area, analyses, *visibleRange);
            continue;
        }

        // The whole Layer at once, labels included, so its own overlapping parts do not add up.
        g.beginTransparencyLayer (waveformOpacityOverSpectrogram);
        layers[i]->paint (g, area, analyses, *visibleRange);
        g.endTransparencyLayer();
    }
}

void Lane::resized()
{
    progressBar.setBounds (getLocalBounds().withSizeKeepingCentre (juce::jmin (400, getWidth() - 40), juce::jmin (24, getHeight() - 4)));
}
} // namespace diffuscore
