#pragma once

#include "BackgroundAnalysis.h"
#include "Lane.h"

#include <Spectrogram.h>

namespace diffuscore
{
/** The Spectrogram Lane: shows the Spectrogram over the Visible Range.
    The analysis runs on a background thread with a progress bar; resizing or a new Visible Range redraws from
    the analysed levels without analysing again. It can draw once the analysis has finished. */
class SpectrogramLane final : public Lane,
                              private juce::Timer
{
public:
    SpectrogramLane();
    ~SpectrogramLane() override;

    /** Starts analysing the Source, or clears the Lane when nullptr. Stops any analysis in progress first,
        so call setSource (nullptr) before destroying the Source being analysed. */
    void setSource (const Source* source) override;

    void setVisibleRange (const std::optional<VisibleRange>& range) override;

    bool canDraw() const override { return spectrogram.has_value(); }

    /** Called when the analysed Spectrogram appears or goes: once the analysis has finished, and on a new Source. */
    std::function<void()> onSpectrogramChanged;

    /** The analysed Spectrogram, or nullptr until the analysis has finished. Valid until onSpectrogramChanged. */
    const Spectrogram* getSpectrogram() const noexcept { return spectrogram.has_value() ? &*spectrogram : nullptr; }

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void stopAnalysis();
    void spectrogramChanged();

    std::unique_ptr<BackgroundAnalysis<Spectrogram>> analysis;
    std::optional<Spectrogram> spectrogram;
    std::optional<VisibleRange> visibleRange;
    juce::Image image;                      // the Spectrogram rendered at the Lane's size in physical pixels
    std::optional<VisibleRange> imageRange; // the Visible Range the image was rendered for
    double progress = 0.0;
    juce::ProgressBar progressBar { progress };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectrogramLane)
};
} // namespace diffuscore
