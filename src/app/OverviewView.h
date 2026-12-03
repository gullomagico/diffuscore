#pragma once

#include <AmplitudeScale.h>
#include <Overview.h>
#include <Spectrogram.h>
#include <Waveform.h>

#include <juce_gui_basics/juce_gui_basics.h>

namespace diffuscore
{
/** The Overview: the whole Source fitted to the width, drawn from the Spectrogram or the Waveform as the performer
    chooses, with the Visible Range marked on it and the Playhead as a thin line. Drawn from the Waveform, it follows
    the Amplitude scale and the Decibel floor, like a Waveform Lane; drawn from the Spectrogram, the Frequency scale.
    Empty, and ignoring presses, until the analysis it is drawn from has finished; it never falls back to the other one.

    Dragging the mark moves the Visible Range; pressing elsewhere centres the Visible Range there (and dragging
    carries on from there). Both are reported through onMoveVisibleRange, as scrolling by hand. The Overview
    never moves the Transport. */
class OverviewView final : public juce::Component
{
public:
    static constexpr int preferredHeight = 40;

    OverviewView();

    /** The analysed Waveform and Spectrogram, each nullptr until its analysis has finished. Must stay valid until
        replaced. */
    void setAnalyses (const Waveform* analysedWaveform, const Spectrogram* analysedSpectrogram);

    /** Which of the analyses to draw from. */
    void setDrawnFrom (OverviewDrawnFrom analysis);

    /** How the Waveform maps amplitude to height, when drawn from the Waveform. */
    void setAmplitudeScale (AmplitudeScale scale, DecibelFloor floor);

    /** How the Spectrogram maps frequency to height, when drawn from the Spectrogram. */
    void setFrequencyScale (FrequencyScale scale);

    /** The Visible Range to mark, or none without a Source. */
    void setVisibleRange (std::optional<VisibleRange> range);

    /** Moves the Playhead to this time in the Source, in seconds, or hides it. */
    void setPlayhead (std::optional<double> secondsInSource);

    /** Called while pressing or dragging with the start the Visible Range should move to, in seconds. */
    std::function<void (double startSeconds)> onMoveVisibleRange;

    void paint (juce::Graphics& g) override;
    void mouseMove (const juce::MouseEvent& event) override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;

private:
    bool hasDrawnAnalysis() const noexcept;
    bool isActive() const noexcept { return hasDrawnAnalysis() && visibleRange.has_value() && getWidth() > 0; }
    juce::Image renderImage (int width, int height) const;
    void redraw();
    OverviewMark getMark() const;
    std::optional<int> playheadX (std::optional<double> secondsInSource) const;
    void requestVisibleRange (const VisibleRange& moved);

    const Waveform* waveform = nullptr;
    const Spectrogram* spectrogram = nullptr;
    OverviewDrawnFrom drawnFrom = OverviewDrawnFrom::spectrogram;
    AmplitudeScale amplitudeScale = AmplitudeScale::linear;
    DecibelFloor decibelFloor = DecibelFloor::minus60;
    FrequencyScale frequencyScale = FrequencyScale::mel;
    std::optional<VisibleRange> visibleRange;
    std::optional<double> playhead;
    std::optional<OverviewDrag> drag; // while the mouse is down
    juce::Image image;                // the whole Source, rendered at the view's size in physical pixels

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OverviewView)
};
} // namespace diffuscore
