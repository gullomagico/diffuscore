#include "SourceAnalyses.h"

namespace diffuscore
{
SourceAnalyses::~SourceAnalyses()
{
    stop();
}

void SourceAnalyses::stop()
{
    stopTimer();
    waveform.stop();
    spectrogram.stop();
}

void SourceAnalyses::setSource (const Source* source)
{
    stop();

    // The old results stay alive until every listener has heard they went, so none holds a dangling pointer meanwhile.
    auto oldWaveform = std::move (waveform.result);
    auto oldSpectrogram = std::move (spectrogram.result);
    waveform.clear();
    spectrogram.clear();
    hasSourceToAnalyse = source != nullptr;

    if (source != nullptr)
    {
        waveform.running = std::make_unique<BackgroundAnalysis<Waveform>> ("Waveform analysis", [source] (const auto& onProgress)
                                                                           { return analyseWaveform (*source, onProgress); });
        spectrogram.running = std::make_unique<BackgroundAnalysis<Spectrogram>> ("Spectrogram analysis", [source] (const auto& onProgress)
                                                                                 { return analyseSpectrogram (*source, onProgress); });
        startTimerHz (30);
    }

    listeners.call ([] (Listener& listener) { listener.analysisResultsChanged(); });
}

void SourceAnalyses::timerCallback()
{
    // Non-short-circuiting, so both are polled every time.
    const auto anyFinished = static_cast<int> (waveform.takeResultIfFinished()) | static_cast<int> (spectrogram.takeResultIfFinished());

    if (waveform.running == nullptr && spectrogram.running == nullptr)
        stopTimer();

    if (anyFinished != 0)
        listeners.call ([] (Listener& listener) { listener.analysisResultsChanged(); });
    else
        listeners.call ([] (Listener& listener) { listener.analysisProgressChanged(); });
}
} // namespace diffuscore
