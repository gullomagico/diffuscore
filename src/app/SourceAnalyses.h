#pragma once

#include "BackgroundAnalysis.h"

#include <Source.h>
#include <Spectrogram.h>
#include <Waveform.h>

#include <juce_events/juce_events.h>

namespace diffuscore
{
/** The analyses of the Source that the Layers and the Overview draw from: the Waveform and the Spectrogram.
    Each runs once per Source on its own background thread, however many Layers show it (ADR-0008), and its
    result is shared by all of them. */
class SourceAnalyses final : private juce::Timer
{
public:
    /** Told on the message thread. */
    struct Listener
    {
        virtual ~Listener() = default;

        /** A result appeared (an analysis finished) or went (a new Source, or none). Results handed out before
            are no longer valid if they went. */
        virtual void analysisResultsChanged() = 0;

        /** An analysis in progress moved on. */
        virtual void analysisProgressChanged() {}
    };

    SourceAnalyses() = default;
    ~SourceAnalyses() override;

    /** Starts analysing the Source, or clears the results when nullptr. Stops the analyses in progress first,
        so call setSource (nullptr) before destroying the Source being analysed. */
    void setSource (const Source* source);

    bool hasSource() const noexcept { return hasSourceToAnalyse; }

    /** The Waveform, or nullptr until its analysis has finished. Valid until analysisResultsChanged(). */
    const Waveform* getWaveform() const noexcept { return waveform.get(); }

    /** The Spectrogram, or nullptr until its analysis has finished. Valid until analysisResultsChanged(). */
    const Spectrogram* getSpectrogram() const noexcept { return spectrogram.get(); }

    /** From 0 to 1; 1 once finished. */
    double getWaveformProgress() const noexcept { return waveform.getProgress(); }
    double getSpectrogramProgress() const noexcept { return spectrogram.getProgress(); }

    void addListener (Listener& listener) { listeners.add (&listener); }
    void removeListener (Listener& listener) { listeners.remove (&listener); }

private:
    template <typename Result>
    struct Analysis
    {
        void stop() { running.reset(); } // stops the analysis and waits for it

        void clear()
        {
            stop();
            result.reset();
            progress = 0.0;
        }

        const Result* get() const noexcept { return result.has_value() ? &*result : nullptr; }
        double getProgress() const noexcept { return result.has_value() ? 1.0 : progress; }

        /** Takes the result if the analysis has finished; returns whether it did. */
        bool takeResultIfFinished()
        {
            if (running == nullptr)
                return false;

            progress = running->getProgress();

            if (! running->isFinished())
                return false;

            result = running->takeResult();
            stop();
            return true;
        }

        std::unique_ptr<BackgroundAnalysis<Result>> running;
        std::optional<Result> result;
        double progress = 0.0;
    };

    void timerCallback() override;
    void stop();

    Analysis<Waveform> waveform;
    Analysis<Spectrogram> spectrogram;
    bool hasSourceToAnalyse = false;
    juce::ListenerList<Listener> listeners;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SourceAnalyses)
};
} // namespace diffuscore
