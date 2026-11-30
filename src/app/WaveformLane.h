#pragma once

#include "BackgroundAnalysis.h"
#include "Lane.h"

#include <Waveform.h>

namespace diffuscore
{
/** The Waveform Lane: shows the Waveform over the Visible Range, with "L" / "R" labels in its left corner
    for a stereo Source. The analysis runs on a background thread with a progress bar; resizing or a new
    Visible Range redraws from the analysed blocks without analysing again. It can draw once the analysis
    has finished. */
class WaveformLane final : public Lane,
                           private juce::Timer
{
public:
    WaveformLane();
    ~WaveformLane() override;

    /** Starts analysing the Source, or clears the Lane when nullptr. Stops any analysis in progress first,
        so call setSource (nullptr) before destroying the Source being analysed. */
    void setSource (const Source* source) override;

    void setVisibleRange (const std::optional<VisibleRange>& range) override;

    bool canDraw() const override { return waveform.has_value(); }

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void stopAnalysis();

    std::unique_ptr<BackgroundAnalysis<Waveform>> analysis;
    std::optional<Waveform> waveform;
    std::optional<VisibleRange> visibleRange;
    juce::Image image;                      // the Waveform rendered at the Lane's size in physical pixels
    std::optional<VisibleRange> imageRange; // the Visible Range the image was rendered for
    double progress = 0.0;
    juce::ProgressBar progressBar { progress };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformLane)
};
} // namespace diffuscore
