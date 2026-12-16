#include "Lane.h"

#include "WaveformImage.h"

#include <algorithm>

namespace diffuscore
{
namespace
{
constexpr int controlSize = 20;
constexpr int controlMargin = 4; // from the Lane's and the Layer's edges, and between controls

/** The dark rounded square every control is drawn on, readable over any Layer. */
void paintControlBackground (juce::Graphics& g, juce::Rectangle<float> area, bool isHighlighted, bool isDown)
{
    g.setColour (juce::Colours::black.withAlpha (isDown ? 0.8f : (isHighlighted ? 0.7f : 0.55f)));
    g.fillRoundedRectangle (area, 3.0f);
    g.setColour (juce::Colours::white.withAlpha (isHighlighted || isDown ? 1.0f : 0.85f));
}

/** A menu button: three short lines. */
class MenuButton final : public juce::Button
{
public:
    explicit MenuButton (const juce::String& name) : juce::Button (name)
    {
        setTooltip (name);
        setWantsKeyboardFocus (false); // the keys stay with the main window's commands
    }

    void paintButton (juce::Graphics& g, bool isHighlighted, bool isDown) override
    {
        const auto area = getLocalBounds().toFloat().reduced (0.5f);
        paintControlBackground (g, area, isHighlighted, isDown);
        const auto lines = area.reduced (area.getWidth() * 0.25f, area.getHeight() * 0.3f);

        for (int i = 0; i < 3; ++i)
            g.fillRect (lines.getX(), lines.getY() + lines.getHeight() * (float) i / 2.0f - 0.75f, lines.getWidth(), 1.5f);
    }
};

/** A grip on a Layer, reporting how far it is dragged from where it was pressed, in screen pixels, so the distance
    stays right as the grip moves with the Layer. A context click does nothing. */
class GripComponent final : public juce::Component,
                            public juce::SettableTooltipClient
{
public:
    explicit GripComponent (Lane::Grip gripType)
        : grip (gripType)
    {
        setTooltip (grip == Lane::Grip::move ? "Move" : "Resize");
        setMouseCursor (grip == Lane::Grip::move ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::BottomEdgeResizeCursor);
        setRepaintsOnMouseActivity (true);
    }

    std::function<void()> onPress;
    std::function<void (int distance)> onDrag;
    std::function<void()> onRelease;

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced (0.5f);
        paintControlBackground (g, area, isMouseOverOrDragging(), dragging);
        const auto centre = area.getCentre();

        if (grip == Lane::Grip::move)
        {
            // An arrow up and an arrow down.
            juce::Path arrows;
            arrows.addTriangle (centre.x - 4.0f, centre.y - 2.0f, centre.x + 4.0f, centre.y - 2.0f, centre.x, centre.y - 7.0f);
            arrows.addTriangle (centre.x - 4.0f, centre.y + 2.0f, centre.x + 4.0f, centre.y + 2.0f, centre.x, centre.y + 7.0f);
            g.fillPath (arrows);
            return;
        }

        // Two lines over the bottom edge.
        const auto lines = area.reduced (area.getWidth() * 0.25f, 0.0f);
        g.fillRect (lines.getX(), centre.y + 1.0f, lines.getWidth(), 1.5f);
        g.fillRect (lines.getX(), centre.y + 5.0f, lines.getWidth(), 1.5f);
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        if (event.mods.isPopupMenu())
            return;

        dragging = true;
        repaint();

        if (onPress != nullptr)
            onPress();
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        if (dragging && onDrag != nullptr)
            onDrag (event.getScreenY() - event.getMouseDownScreenY());
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (! dragging)
            return;

        dragging = false;
        repaint();

        if (onRelease != nullptr)
            onRelease();
    }

private:
    Lane::Grip grip;
    bool dragging = false;
};
} // namespace

std::array<juce::Component*, 3> Lane::LayerEntry::getControls() const
{
    return { moveGrip.get(), resizeGrip.get(), menuButton.get() };
}

Lane::LayerEntry* Lane::findEntry (LayerKind kind)
{
    const auto found = std::find_if (layers.begin(), layers.end(), [kind] (const auto& entry) { return entry.layout.kind == kind; });
    return found != layers.end() ? &*found : nullptr;
}

Lane::Lane (const SourceAnalyses& analysesToDraw, const LaneLayout& layout)
    : analyses (analysesToDraw)
{
    // The LanesView handles the mouse over every Lane; only the Lane's controls catch clicks, so a click on the
    // progress bar, or anywhere off a control, still seeks.
    setInterceptsMouseClicks (false, true);
    progressBar.setInterceptsMouseClicks (false, false);
    addChildComponent (progressBar);

    menuButton = std::make_unique<MenuButton> ("Lane menu");
    menuButton->onClick = [this]
    {
        if (onMenuButtonClicked != nullptr)
            onMenuButtonClicked (*menuButton);
    };
    addChildComponent (*menuButton);
    setLayout (layout);
}

Lane::LayerEntry Lane::makeEntry (const LayerLayout& layout, std::unique_ptr<Layer> layer)
{
    const auto kind = layout.kind;
    auto layerMenuButton = std::make_unique<MenuButton> (describeLayer (kind) + " menu");
    layerMenuButton->onClick = [this, kind, button = layerMenuButton.get()]
    {
        if (onLayerMenuButtonClicked != nullptr)
            onLayerMenuButtonClicked (kind, *button);
    };

    const auto makeGrip = [this, kind] (Grip grip)
    {
        auto component = std::make_unique<GripComponent> (grip);
        component->onPress = [this, kind, grip]
        {
            if (onGripPressed != nullptr)
                onGripPressed (kind, grip);
        };
        component->onDrag = [this] (int distance)
        {
            if (onGripDragged != nullptr)
                onGripDragged (distance);
        };
        component->onRelease = [this]
        {
            if (onGripReleased != nullptr)
                onGripReleased();
        };
        return component;
    };

    LayerEntry entry { layout, std::move (layer), std::move (layerMenuButton), makeGrip (Grip::move), makeGrip (Grip::resize) };

    for (auto* control : entry.getControls())
        addChildComponent (control);

    return entry;
}

void Lane::setLayout (const LaneLayout& layout)
{
    const auto sameKinds = std::equal (layout.layers.begin(), layout.layers.end(), layers.begin(), layers.end(),
                                       [] (const auto& a, const auto& b) { return a.kind == b.layout.kind; });

    if (sameKinds)
    {
        // Only the places may differ, as while a grip is dragged: the controls stay, so the drag goes on.
        for (size_t i = 0; i < layers.size(); ++i)
            layers[i].layout = layout.layers[i];
    }
    else
    {
        auto previous = std::move (layers);
        layers.clear();

        for (const auto& layerLayout : layout.layers)
        {
            // What a Layer of the same kind last drew stays valid.
            const auto found = std::find_if (previous.begin(), previous.end(), [&] (const auto& entry) { return entry.layout.kind == layerLayout.kind; });
            auto layer = found != previous.end() ? std::move (found->layer) : makeLayer (layerLayout.kind);
            layer->setAmplitudeScale (amplitudeScale, decibelFloor); // a new Layer starts with the defaults
            layer->setFrequencyScale (frequencyScale);
            layers.push_back (makeEntry (layerLayout, std::move (layer)));
        }

        if (gripsInFront.has_value() && ! layout.has (*gripsInFront))
            gripsInFront.reset();

        setControlsVisible (controlsVisible);
        updateControlsOrder();
        updateProgress();
    }

    resized();
    repaint();
}

bool Lane::hasLayers() const
{
    return ! layers.empty();
}

bool Lane::canDraw() const
{
    return std::all_of (layers.begin(), layers.end(), [this] (const auto& entry) { return entry.layer->isReady (analyses); });
}

const Layer* Lane::getSlowestLayer() const
{
    const Layer* slowest = nullptr;

    for (const auto& entry : layers)
        if (const auto* layer = entry.layer.get(); ! layer->isReady (analyses) && (slowest == nullptr || layer->getProgress (analyses) < slowest->getProgress (analyses)))
            slowest = layer;

    return slowest;
}

void Lane::updateProgress()
{
    const auto* slowest = analyses.hasSource() ? getSlowestLayer() : nullptr;
    progressBar.setVisible (slowest != nullptr);

    if (slowest != nullptr)
    {
        progress = slowest->getProgress (analyses);
        progressBar.setTextToDisplay (slowest->describeProgress());
    }
}

void Lane::analysisResultsChanged()
{
    for (auto& entry : layers)
        entry.layer->forgetDrawing();

    updateProgress();
    repaint();
}

void Lane::analysisProgressChanged()
{
    updateProgress();
}

void Lane::setControlsVisible (bool shouldBeVisible)
{
    controlsVisible = shouldBeVisible;
    menuButton->setVisible (controlsVisible);

    for (auto& entry : layers)
        for (auto* control : entry.getControls())
            control->setVisible (controlsVisible);

    if (! controlsVisible && gripsInFront.has_value())
    {
        gripsInFront.reset();
        updateControlsOrder();
    }
}

void Lane::bringGripsToFront (LayerKind kind)
{
    if (findEntry (kind) == nullptr)
        return;

    gripsInFront = kind;
    updateControlsOrder();
}

std::optional<LayerKind> Lane::getLayerWithGripsInFront() const
{
    if (layers.empty())
        return std::nullopt;

    return gripsInFront.value_or (layers.back().layout.kind);
}

void Lane::updateControlsOrder()
{
    const auto toFront = [] (const LayerEntry& entry)
    {
        for (auto* control : entry.getControls())
            control->toFront (false);
    };

    for (const auto& entry : layers)
        toFront (entry);

    if (const auto* inFront = gripsInFront.has_value() ? findEntry (*gripsInFront) : nullptr)
        toFront (*inFront);

    menuButton->toFront (false);
}

void Lane::setVisibleRange (const std::optional<VisibleRange>& range)
{
    if (range == visibleRange)
        return;

    visibleRange = range;
    repaint();
}

void Lane::setAmplitudeScale (AmplitudeScale scale, DecibelFloor floor)
{
    amplitudeScale = scale;
    decibelFloor = floor;
    auto changed = false;

    for (auto& entry : layers)
        changed = entry.layer->setAmplitudeScale (scale, floor) || changed;

    if (changed)
        repaint();
}

void Lane::setFrequencyScale (FrequencyScale scale)
{
    frequencyScale = scale;
    auto changed = false;

    for (auto& entry : layers)
        changed = entry.layer->setFrequencyScale (scale) || changed;

    if (changed)
        repaint();
}

void Lane::paint (juce::Graphics& g)
{
    paintBackground (g);

    if (paintSheet != nullptr)
        paintSheet (g);
}

void Lane::paintBlurredBackground (juce::Graphics& g, juce::Rectangle<int> area)
{
    const auto visible = area.getIntersection (g.getClipBounds());
    if (visible.isEmpty())
        return;

    // Sample just the damaged part of the label and the pixels needed by its blur.
    // Use the display scale so the offscreen paint can reuse the Layers' images.
    const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto radius = std::max (1, juce::roundToInt (3.0f * scale));
    const auto pixels = (visible.toFloat() * scale).getSmallestIntegerContainer();
    const auto sample = pixels.expanded (radius);
    const auto origin = sample.getPosition();
    const auto transform = juce::AffineTransform::scale (scale).translated (-(float) origin.x, -(float) origin.y);
    juce::Image background (juce::Image::RGB, sample.getWidth(), sample.getHeight(), false, juce::SoftwareImageType {});
    {
        juce::Graphics source (background);
        source.addTransform (transform);
        paintBackground (source);
    }

    auto blurred = background;
    juce::ImageConvolutionKernel kernel (2 * radius + 1);
    kernel.createGaussianBlur ((float) radius / 2.0f);
    kernel.applyToImage (blurred, background, pixels - origin);
    g.setOpacity (1.0f);
    g.drawImageTransformed (blurred, transform.inverted());
}

void Lane::paintBackground (juce::Graphics& g)
{
    g.fillAll (waveformColours::background);
    paintLayers (g);
}

void Lane::paintLayers (juce::Graphics& g)
{
    if (! visibleRange.has_value() || getLocalBounds().isEmpty() || ! canDraw())
        return;

    for (auto& entry : layers)
    {
        const auto span = entry.layout.getPixelSpan (getHeight());
        const juce::Rectangle<int> area { 0, span.top, getWidth(), span.height };

        if (area.isEmpty())
            continue;

        if (entry.layout.opacity <= 0.0)
            continue; // not seen

        // Its labels included, a Layer never draws outside its place.
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (area);

        // The whole Layer at its opacity in one go, so its own overlapping parts (such as a Waveform and its labels)
        // do not add up.
        const auto translucent = entry.layout.opacity < 1.0;

        if (translucent)
            g.beginTransparencyLayer ((float) entry.layout.opacity);

        entry.layer->paint (g, area, entry.layout, analyses, *visibleRange);

        if (translucent)
            g.endTransparencyLayer();
    }
}

void Lane::resized()
{
    progressBar.setBounds (getLocalBounds().withSizeKeepingCentre (juce::jmin (400, getWidth() - 40), juce::jmin (24, getHeight() - 4)));

    const auto right = getWidth() - controlMargin - controlSize;
    menuButton->setBounds (right, controlMargin, controlSize, controlSize);

    for (auto& entry : layers)
    {
        const auto span = entry.layout.getPixelSpan (getHeight());
        // Just below the Lane's menu button when the Layer reaches the Lane's top.
        const auto top = std::max (span.top, menuButton->getBottom()) + controlMargin;
        entry.menuButton->setBounds (right, top, controlSize, controlSize);
        entry.moveGrip->setBounds (right - controlMargin - controlSize, top, controlSize, controlSize);
        // Never over the controls above, so a short Layer's are all within reach: below the Layer, if it must.
        const auto resizeTop = std::max (span.top + span.height - controlMargin - controlSize, top + controlSize + controlMargin);
        entry.resizeGrip->setBounds (right, resizeTop, controlSize, controlSize);
    }
}
} // namespace diffuscore
