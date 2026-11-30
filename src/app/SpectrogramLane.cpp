#include "SpectrogramLane.h"

#include "SpectrogramImage.h"

namespace diffuscore
{
SpectrogramLane::SpectrogramLane()
{
    progressBar.setTextToDisplay ("Analysing the Spectrogram...");
    addChildComponent (progressBar);
}

SpectrogramLane::~SpectrogramLane()
{
    stopAnalysis();
}

void SpectrogramLane::setSource (const Source* source)
{
    stopAnalysis();
    spectrogram.reset();
    image = {};

    if (source != nullptr)
    {
        progress = 0.0;
        progressBar.setVisible (true);
        analysis = std::make_unique<BackgroundAnalysis<Spectrogram>> ("Spectrogram analysis", [source] (const auto& onProgress)
                                                                      { return analyseSpectrogram (*source, onProgress); });
        startTimerHz (30);
    }

    repaint();
    spectrogramChanged();
}

void SpectrogramLane::stopAnalysis()
{
    stopTimer();
    progressBar.setVisible (false);

    analysis.reset(); // stops the analysis and waits for it
}

void SpectrogramLane::timerCallback()
{
    progress = analysis->getProgress();

    if (! analysis->isFinished())
        return;

    auto result = analysis->takeResult();
    stopAnalysis();
    spectrogram = std::move (result);
    repaint();
    spectrogramChanged();
}

void SpectrogramLane::spectrogramChanged()
{
    if (onSpectrogramChanged != nullptr)
        onSpectrogramChanged();

    canDrawChanged();
}

void SpectrogramLane::setVisibleRange (const std::optional<VisibleRange>& range)
{
    if (range == visibleRange)
        return;

    visibleRange = range;

    if (imageRange != visibleRange)
        repaint();
}

void SpectrogramLane::paint (juce::Graphics& g)
{
    if (! spectrogram.has_value() || ! visibleRange.has_value() || getWidth() <= 0 || getHeight() <= 0)
        return;

    const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto width = juce::roundToInt ((float) getWidth() * scale);
    const auto height = juce::roundToInt ((float) getHeight() * scale);

    if (! image.isValid() || image.getWidth() != width || image.getHeight() != height || imageRange != visibleRange)
    {
        image = renderSpectrogramImage (*spectrogram, *visibleRange, width, height);
        imageRange = visibleRange;
    }

    g.drawImage (image, getLocalBounds().toFloat());
}

void SpectrogramLane::resized()
{
    progressBar.setBounds (getLocalBounds().withSizeKeepingCentre (juce::jmin (400, getWidth() - 40), 24));
}
} // namespace diffuscore
