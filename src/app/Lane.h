#pragma once

#include "Layer.h"

#include <array>

namespace diffuscore
{
/** One Lane: a horizontal band showing the Source over the Visible Range through its Layers, stacked with the others
    in a LanesView. It fills itself with the background, then draws each Layer in the Layout's order, at its opacity, in its
    own place (ADR-0009): never outside it, so any gap shows the background.
    A Lane only draws; the LanesView owns the Visible Range, Follow and the Playhead (ADR-0007), handles zoom,
    scroll and clicks over every Lane, and draws the Playhead across all of them. So a Lane never receives mouse
    events itself; only its controls do, under Layout editing: its menu button in its top-right corner, and on each
    Layer's right edge a menu button and a move grip at its top (just below the Lane's menu button, when the Layer
    reaches the Lane's top) and a resize grip at its bottom. Where the controls of overlapping Layers collide, the
    top Layer's are in front, unless another Layer's were brought to the front (bringGripsToFront()).

    It can draw once every one of its Layers is ready; until then, it shows the progress of the slowest. A Lane with
    no Layers draws the background alone, at once, and under Layout editing shows only its menu button. */
class Lane final : public juce::Component
{
public:
    /** analyses must outlive this Lane. */
    Lane (const SourceAnalyses& analyses, const LaneLayout& layout);

    /** Draws these Layers, at these places, from now on; a Layer of a kind it already drew keeps what it last drew.
        The Layer whose controls were brought to the front stays so, if still there. */
    void setLayout (const LaneLayout& layout);

    /** The Visible Range to draw, or none without a Source. */
    void setVisibleRange (const std::optional<VisibleRange>& range);

    /** How the Waveform maps amplitude to height, in any Layer that shows it, including Layers added later; redraws at
        once if it changed. */
    void setAmplitudeScale (AmplitudeScale scale, DecibelFloor floor);

    /** How the Spectrogram maps frequency to height, in any Layer that shows it, including Layers added later; redraws
        at once if it changed. */
    void setFrequencyScale (FrequencyScale scale);

    /** Whether it draws any Layer. */
    bool hasLayers() const;

    /** Whether every Layer has something to draw for the Source (their analyses have finished): always, with none. */
    bool canDraw() const;

    /** To be called on SourceAnalyses::Listener::analysisResultsChanged(). */
    void analysisResultsChanged();

    /** To be called on SourceAnalyses::Listener::analysisProgressChanged(). */
    void analysisProgressChanged();

    /** Shows or hides the Lane's menu button and every Layer's controls, for Layout editing. Hiding them puts the top
        Layer's controls back in front. */
    void setControlsVisible (bool shouldBeVisible);

    /** Puts the controls (menu button and grips) of the Layer of this kind in front of the other Layers', without changing the drawing order. */
    void bringGripsToFront (LayerKind kind);

    /** The Layer whose controls are in front of the others': the top one, unless another was brought to the front;
        none without Layers. */
    std::optional<LayerKind> getLayerWithGripsInFront() const;

    /** A grip on a Layer. */
    enum class Grip
    {
        /** Moves the Layer up or down. */
        move,
        /** Changes the Layer's height. */
        resize
    };

    /** Called when the Lane's menu button is clicked, with the button to show the menu by. */
    std::function<void (juce::Component& button)> onMenuButtonClicked;

    /** Called when a Layer's menu button is clicked, with its kind and the button to show the menu by. */
    std::function<void (LayerKind kind, juce::Component& button)> onLayerMenuButtonClicked;

    /** Called when a Layer's grip is pressed, starting a drag. */
    std::function<void (LayerKind kind, Grip grip)> onGripPressed;

    /** Called as a grip pressed is dragged, with the distance from where it was pressed in pixels, down when positive. */
    std::function<void (int distance)> onGripDragged;

    /** Called when a grip pressed is released, ending the drag. */
    std::function<void()> onGripReleased;

    /** Draws the Playhead and the Score's Signs over the Layers in Lane coordinates. */
    std::function<void (juce::Graphics&)> paintSheet;

    /** Draws the Lane's blurred background within area, subject to the current clip. */
    void paintBlurredBackground (juce::Graphics& g, juce::Rectangle<int> area);

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void paintBackground (juce::Graphics& g);
    void paintLayers (juce::Graphics& g);

    /** One Layer, with its place and its controls. */
    struct LayerEntry
    {
        LayerLayout layout;
        std::unique_ptr<Layer> layer;
        std::unique_ptr<juce::Component> menuButton, moveGrip, resizeGrip;

        /** Its controls, in the order they are stacked. */
        std::array<juce::Component*, 3> getControls() const;
    };

    /** The Layer whose analysis has got least far, among those not yet ready; nullptr once all are. */
    const Layer* getSlowestLayer() const;
    void updateProgress();
    /** A Layer at this place, drawing with this layer, with its controls added to this Lane, hidden. */
    LayerEntry makeEntry (const LayerLayout& layout, std::unique_ptr<Layer> layer);
    /** The Layer of this kind, or nullptr if the Lane does not draw one. */
    LayerEntry* findEntry (LayerKind kind);
    /** Stacks the controls: each Layer's over those drawn before it, then those brought to the front, then the Lane's
        menu button over all. */
    void updateControlsOrder();

    const SourceAnalyses& analyses;
    std::vector<LayerEntry> layers; // in drawing order: the first at the bottom
    std::optional<LayerKind> gripsInFront; // none for the top Layer
    bool controlsVisible = false;
    std::optional<VisibleRange> visibleRange;
    AmplitudeScale amplitudeScale = AmplitudeScale::linear; // for Layers added later
    DecibelFloor decibelFloor = DecibelFloor::minus60;
    FrequencyScale frequencyScale = FrequencyScale::mel;
    double progress = 0.0;
    juce::ProgressBar progressBar { progress };
    std::unique_ptr<juce::Button> menuButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Lane)
};
} // namespace diffuscore
