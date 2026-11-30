#pragma once

#include <juce_core/juce_core.h>

#include <atomic>
#include <functional>
#include <optional>

namespace diffuscore
{
/** Runs one analysis of a Source (e.g. analyseSpectrogram) on its own thread, from construction until it
    finishes or this is destroyed. The analysis gets a progress callback that returns false once it should stop;
    destroying this stops it and waits for it, so it must be destroyed before the Source it reads. */
template <typename Result>
class BackgroundAnalysis final : private juce::Thread
{
public:
    using ProgressCallback = std::function<bool (double progress)>;
    using Analyse = std::function<std::optional<Result> (const ProgressCallback& onProgress)>;

    BackgroundAnalysis (const juce::String& nameOfThread, Analyse analyseToRun)
        : Thread (nameOfThread)
        , analyse (std::move (analyseToRun))
    {
        startThread();
    }

    ~BackgroundAnalysis() override
    {
        // The analyses check the callback often, so they stop within milliseconds.
        stopThread (-1);
    }

    /** From 0 to 1. */
    double getProgress() const noexcept { return progress; }
    bool isFinished() const noexcept { return finished; }

    /** The result, once isFinished(); can be taken only once. */
    std::optional<Result> takeResult()
    {
        jassert (isFinished());
        return std::move (result);
    }

private:
    void run() override
    {
        result = analyse ([this] (double progressSoFar)
                          {
                              progress = progressSoFar;
                              return ! threadShouldExit();
                          });
        finished = true;
    }

    Analyse analyse;
    std::optional<Result> result; // read only once finished is true
    std::atomic<double> progress { 0.0 };
    std::atomic<bool> finished { false };

    JUCE_DECLARE_NON_COPYABLE (BackgroundAnalysis)
};
} // namespace diffuscore
