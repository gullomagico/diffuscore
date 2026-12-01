#include "WaveformLane.h"

#include "WaveformImage.h"

namespace diffuscore
{
WaveformLane::WaveformLane()
{
    progressBar.setTextToDisplay ("Analysing the Waveform...");
    addChildComponent (progressBar);
}

WaveformLane::~WaveformLane()
{
    stopAnalysis();
}

void WaveformLane::setSource (const Source* source)
{
    stopAnalysis();
    waveform.reset();
    image = {};

    if (source != nullptr)
    {
        progress = 0.0;
        progressBar.setVisible (true);
        analysis = std::make_unique<BackgroundAnalysis<Waveform>> ("Waveform analysis", [source] (const auto& onProgress)
                                                                   { return analyseWaveform (*source, onProgress); });
        startTimerHz (30);
    }

    repaint();
    canDrawChanged();
}

void WaveformLane::stopAnalysis()
{
    stopTimer();
    progressBar.setVisible (false);
    analysis.reset(); // stops the analysis and waits for it
}

void WaveformLane::timerCallback()
{
    progress = analysis->getProgress();

    if (! analysis->isFinished())
        return;

    auto result = analysis->takeResult();
    stopAnalysis();
    waveform = std::move (result);
    repaint();
    canDrawChanged();
}

void WaveformLane::setVisibleRange (const std::optional<VisibleRange>& range)
{
    if (range == visibleRange)
        return;

    visibleRange = range;

    if (imageRange != visibleRange)
        repaint();
}

void WaveformLane::setAmplitudeScale (AmplitudeScale scale, DecibelFloor floor)
{
    if (scale == amplitudeScale && floor == decibelFloor)
        return;

    amplitudeScale = scale;
    decibelFloor = floor;
    image = {}; // drawn with the old scale
    repaint();
}

void WaveformLane::paint (juce::Graphics& g)
{
    g.fillAll (waveformColours::background);

    if (! waveform.has_value() || ! visibleRange.has_value() || getWidth() <= 0 || getHeight() <= 0)
        return;

    const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto width = juce::roundToInt ((float) getWidth() * scale);
    const auto height = juce::roundToInt ((float) getHeight() * scale);

    if (! image.isValid() || image.getWidth() != width || image.getHeight() != height || imageRange != visibleRange)
    {
        image = renderWaveformImage (*waveform, *visibleRange, width, height, amplitudeScale, decibelFloor);
        imageRange = visibleRange;
    }

    g.drawImage (image, getLocalBounds().toFloat());

    if (waveform->numChannels >= 2)
    {
        const auto labels = getLocalBounds().reduced (6, 2).removeFromLeft (20);
        g.setFont (12.0f);
        g.setColour (waveformColours::left);
        g.drawText ("L", labels, juce::Justification::topLeft);
        g.setColour (waveformColours::right);
        g.drawText ("R", labels, juce::Justification::bottomLeft);
    }
}

void WaveformLane::resized()
{
    progressBar.setBounds (getLocalBounds().withSizeKeepingCentre (juce::jmin (400, getWidth() - 40), juce::jmin (24, getHeight() - 4)));
}
} // namespace diffuscore
