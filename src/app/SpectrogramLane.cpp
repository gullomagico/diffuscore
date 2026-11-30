#include "SpectrogramLane.h"

#include "SpectrogramImage.h"

#include <atomic>

namespace diffuscore
{
class SpectrogramLane::AnalysisThread final : public juce::Thread
{
public:
    explicit AnalysisThread (const Source& sourceToAnalyse)
        : Thread ("Spectrogram analysis")
        , source (sourceToAnalyse)
    {
    }

    void run() override
    {
        result = analyseSpectrogram (source, [this] (double progressSoFar)
                                     {
                                         progress = progressSoFar;
                                         return ! threadShouldExit();
                                     });
        finished = true;
    }

    const Source& source;
    std::optional<Spectrogram> result; // read only once finished is true
    std::atomic<double> progress { 0.0 };
    std::atomic<bool> finished { false };
};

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
        analysis = std::make_unique<AnalysisThread> (*source);
        analysis->startThread();
        startTimerHz (30);
    }

    repaint();
    spectrogramChanged();
}

void SpectrogramLane::stopAnalysis()
{
    stopTimer();
    progressBar.setVisible (false);

    if (analysis != nullptr)
    {
        // The analysis checks threadShouldExit() after every frame, so it stops within milliseconds.
        analysis->stopThread (-1);
        analysis.reset();
    }
}

void SpectrogramLane::timerCallback()
{
    progress = analysis->progress;

    if (! analysis->finished)
        return;

    auto result = std::move (analysis->result);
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
