#pragma once

#include "Layer.h"

namespace diffuscore
{
/** One Lane: a horizontal band showing the Source over the Visible Range through its Layers, drawn on top of each
    other in the Layout's order, stacked with the others in a LanesView. Waveform Layers over the Spectrogram are
    drawn partly transparent, so it shows through them.
    A Lane only draws; the LanesView owns the Visible Range, Follow and the Playhead (ADR-0007), handles zoom,
    scroll and clicks over every Lane, and draws the Playhead across all of them. So a Lane never receives mouse
    events itself; only its controls do (the menu button, under Layout editing).

    It can draw once every one of its Layers is ready; until then, it shows the progress of the slowest. */
class Lane final : public juce::Component
{
public:
    /** analyses must outlive this Lane. */
    Lane (const SourceAnalyses& analyses, const LaneLayout& layout);

    /** The Visible Range to draw, or none without a Source. */
    void setVisibleRange (const std::optional<VisibleRange>& range);

    /** How the Waveform maps amplitude to height, in any Layer that shows it; redraws at once if it changed. */
    void setAmplitudeScale (AmplitudeScale scale, DecibelFloor floor);

    /** Whether every Layer has something to draw for the Source (their analyses have finished). */
    bool canDraw() const;

    /** To be called on SourceAnalyses::Listener::analysisResultsChanged(). */
    void analysisResultsChanged();

    /** To be called on SourceAnalyses::Listener::analysisProgressChanged(). */
    void analysisProgressChanged();

    /** Shows or hides the menu button in the top-right corner, for Layout editing. */
    void setMenuButtonVisible (bool shouldBeVisible);

    /** Called when the menu button is clicked, with the button to show the menu by. */
    std::function<void (juce::Component& button)> onMenuButtonClicked;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    /** The Layer whose analysis has got least far, among those not yet ready; nullptr once all are. */
    const Layer* getSlowestLayer() const;
    void updateProgress();

    const SourceAnalyses& analyses;
    std::vector<std::unique_ptr<Layer>> layers; // in drawing order: the first at the bottom
    bool layersOverSpectrogram = false; // all but the first, drawn translucent
    std::optional<VisibleRange> visibleRange;
    double progress = 0.0;
    juce::ProgressBar progressBar { progress };
    std::unique_ptr<juce::Button> menuButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Lane)
};
} // namespace diffuscore
