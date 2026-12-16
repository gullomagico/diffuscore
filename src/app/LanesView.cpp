#include "LanesView.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace diffuscore
{
namespace
{
// One wheel notch is roughly 0.1 to 0.2 in JUCE's units, depending on the platform.
constexpr double zoomPerWheelUnit = 2.0; // 2^(wheel * this): about 1.2x to 1.3x per notch
constexpr double movePerWheelUnit = 0.5; // fraction of the Visible Range's length: about 5 to 10% per notch
constexpr int dividerHeight = 2;
constexpr int dividerGrabMargin = 3; // around the divider, which is too thin to grab alone
constexpr int minimumLaneHeight = 32; // when dragging a divider
constexpr int minimumLayerHeight = 16; // when resizing a Layer
constexpr int firstShowGripsItem = 10000; // Show grips of: this + the LayerKind; above every Layout choice's item ID
constexpr int firstLaneAction = 100; // above every Layout choice's item ID
const juce::Colour dividerColour { 0xff3a3a44 };
constexpr int opacityItem = 100; // in the Layer menu, above every Layout choice's item ID
constexpr int firstColourItem = 200; // in the Layer menu: this + the colour's index in LayerLayout::colours
// In the order the Lane menu lists them.
constexpr std::array allLayerKinds { LayerKind::waveform, LayerKind::waveformLeft, LayerKind::waveformRight, LayerKind::spectrogram };

/** What a callout editing a Layer shows: one control, at its own size. Calls onClose as the callout closes. */
class LayerEditorContent final : public juce::Component
{
public:
    LayerEditorContent (std::unique_ptr<juce::Component> controlToShow, std::function<void()> onCloseToCall)
        : control (std::move (controlToShow))
        , onClose (std::move (onCloseToCall))
    {
        addAndMakeVisible (*control);
        setSize (control->getWidth(), control->getHeight());
    }

    ~LayerEditorContent() override
    {
        if (onClose != nullptr)
            onClose();
    }

    void resized() override { control->setBounds (getLocalBounds()); }

private:
    std::unique_ptr<juce::Component> control;
    std::function<void()> onClose;
};

/** A colour selector without alpha (a Layer's colours are opaque; its opacity is its own), reporting every change. */
class LayerColourSelector final : public juce::ColourSelector,
                                  private juce::ChangeListener
{
public:
    LayerColourSelector (juce::Colour initialColour, std::function<void (juce::Colour)> onChange)
        : juce::ColourSelector (showColourAtTop | showSliders | showColourspace)
        , onColourChanged (std::move (onChange))
    {
        setCurrentColour (initialColour, juce::dontSendNotification);
        addChangeListener (this);
        setSize (300, 280);
    }

    ~LayerColourSelector() override { removeChangeListener (this); }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { onColourChanged (getCurrentColour()); }

    std::function<void (juce::Colour)> onColourChanged;
};

/** The names of a Layer's colours, as the Layer menu shows them, in the order of LayerLayout::colours. */
std::vector<juce::String> describeColours (LayerKind kind)
{
    return getDefaultColours (kind).size() == 2 ? std::vector<juce::String> { "L colour", "R colour" }
                                                : std::vector<juce::String> (getDefaultColours (kind).size(), "Colour");
}
} // namespace

LanesView::LanesView (SourceAnalyses& analysesToDraw)
    : analyses (analysesToDraw)
{
    analyses.addListener (*this);
    setLayout (Layout::getDefault());
}

LanesView::~LanesView()
{
    closeSignEditor();
    layerEdit.reset();
    closeLayerEditor();
    analyses.removeListener (*this);
}

void LanesView::setLayout (const Layout& newLayout)
{
    dividerDrag.reset();
    gripDrag.reset();
    layerEdit.reset();
    closeLayerEditor();
    applyLayout (newLayout);
}

void LanesView::applyLayout (const Layout& newLayout)
{
    if (newLayout == layout && ! laneList.empty())
        return;

    finishSignDrag (false);
    closeSignEditor();
    layout = newLayout;
    ++sheetRevision;

    if (laneList.size() == layout.getLanes().size())
    {
        // The Lanes stay, keeping what their Layers drew: only their Layers, places or heights changed, as while
        // dragging a divider or a grip.
        for (size_t i = 0; i < laneList.size(); ++i)
        {
            laneList[i]->setLayout (layout.getLanes()[i]);
            laneList[i]->setAmplitudeScale (layout.getAmplitudeScale(), layout.getDecibelFloor());
            laneList[i]->setFrequencyScale (layout.getFrequencyScale());
        }

        resized();
        return;
    }

    laneList.clear();

    for (const auto& laneLayout : layout.getLanes())
    {
        auto& lane = *laneList.emplace_back (std::make_unique<Lane> (analyses, laneLayout));
        lane.setAmplitudeScale (layout.getAmplitudeScale(), layout.getDecibelFloor());
        lane.setFrequencyScale (layout.getFrequencyScale());
        lane.setVisibleRange (lanes.getVisibleRange());
        lane.setControlsVisible (layoutEditable);

        // Each looks its Lane up when called, as Lanes may have been rebuilt or moved since this one was.
        lane.onMenuButtonClicked = [this, &lane] (juce::Component& button)
        {
            if (const auto index = indexOf (lane); layoutEditable && index.has_value())
                showLaneMenu (*index, button);
        };
        lane.onLayerMenuButtonClicked = [this, &lane] (LayerKind kind, juce::Component& button)
        {
            if (const auto index = indexOf (lane); layoutEditable && index.has_value())
                showLayerMenu (*index, kind, button);
        };
        lane.onGripPressed = [this, &lane] (LayerKind kind, Lane::Grip grip)
        {
            if (const auto index = indexOf (lane); layoutEditable && index.has_value())
                startGripDrag (*index, kind, grip);
        };
        lane.onGripDragged = [this] (int distance) { dragGrip (distance); };
        lane.onGripReleased = [this] { endDrag(); };
        lane.paintSheet = [this, &lane] (juce::Graphics& g)
        {
            paintPlayhead (g, lane.getHeight());
            if (const auto index = indexOf (lane))
                paintSigns (g, *index);
        };
        addAndMakeVisible (lane);
    }

    resized(); // lays out the new Lanes, and updates Zoom for them
}

std::optional<size_t> LanesView::indexOf (const Lane& lane) const
{
    const auto found = std::find_if (laneList.begin(), laneList.end(), [&lane] (const auto& l) { return l.get() == &lane; });
    return found != laneList.end() ? std::optional ((size_t) std::distance (laneList.begin(), found)) : std::nullopt;
}

void LanesView::startGripDrag (size_t laneIndex, LayerKind kind, Lane::Grip grip)
{
    endDrag(); // one drag at a time
    gripDrag = GripDrag { laneIndex, kind, grip, layout };
}

void LanesView::dragGrip (int distance)
{
    if (! gripDrag.has_value() || gripDrag->laneIndex >= laneList.size())
        return;

    const auto laneHeight = laneList[gripDrag->laneIndex]->getHeight();
    const auto& start = gripDrag->layoutAtStart;
    applyLayout (gripDrag->grip == Lane::Grip::move ? start.withLayerMoved (gripDrag->laneIndex, gripDrag->kind, laneHeight, distance)
                                                    : start.withLayerResized (gripDrag->laneIndex, gripDrag->kind, laneHeight, distance, minimumLayerHeight));
}

void LanesView::setLayoutEditable (bool shouldBeEditable)
{
    layoutEditable = shouldBeEditable;

    if (! layoutEditable)
    {
        endDrag();
        endLayerEdit();
        closeLayerEditor();
    }

    for (auto& lane : laneList)
        lane->setControlsVisible (layoutEditable);

    setMouseCursor (juce::MouseCursor::NormalCursor);
}

void LanesView::endDrag()
{
    if (! dividerDrag.has_value() && ! gripDrag.has_value())
        return;

    const auto changed = layout != (dividerDrag.has_value() ? dividerDrag->layoutAtStart : gripDrag->layoutAtStart);
    dividerDrag.reset();
    gripDrag.reset();

    // Once per drag, not on every mouse move.
    if (changed)
        notifyLayoutChanged();
}

void LanesView::setSource (const Source* source)
{
    ++sheetRevision;
    finishSignDrag (false);
    closeSignEditor();
    selectSign (std::nullopt);
    sourceIsStereo = source != nullptr && source->getNumChannels() == 2;

    change ([source] (Lanes& shared)
            {
                // The widths come from updateWidths() as soon as the Visible Range exists.
                shared.setSource (source != nullptr ? std::optional (source->getDurationSeconds()) : std::nullopt, 0.0, 0.0);
            });
}

void LanesView::analysisResultsChanged()
{
    for (auto& lane : laneList)
        lane->analysisResultsChanged();

    change ([this] (Lanes&) { updateCanZoom(); });
}

void LanesView::analysisProgressChanged()
{
    for (auto& lane : laneList)
        lane->analysisProgressChanged();
}

void LanesView::change (const std::function<void (Lanes&)>& changeLanes)
{
    updateWidths(); // the window may have moved to another display since the last resize
    changeLanes (lanes);
    updateWidths(); // for a new Visible Range

    if (const auto& range = lanes.getVisibleRange(); range != notifiedRange)
    {
        notifiedRange = range;

        for (auto& lane : laneList)
            lane->setVisibleRange (range);

        positionSignEditor();

        if (onVisibleRangeChanged != nullptr)
            onVisibleRangeChanged();
    }

    if (const auto playhead = lanes.getPlayheadFraction(); playhead != paintedPlayhead)
    {
        repaint (playheadArea (paintedPlayhead));
        paintedPlayhead = playhead;
        repaint (playheadArea (paintedPlayhead));
    }

    if (lanes.isFollowing() != notifiedFollowing)
    {
        notifiedFollowing = lanes.isFollowing();

        if (onFollowingChanged != nullptr)
            onFollowingChanged();
    }

    if (lanes.canZoom() != notifiedCanZoom)
    {
        notifiedCanZoom = lanes.canZoom();

        if (onCanZoomChanged != nullptr)
            onCanZoomChanged();
    }
}

void LanesView::updateCanZoom()
{
    // As soon as any Lane can draw a Layer: the others may still be analysing, each showing its own progress. An empty
    // Lane draws at once, but shows nothing to zoom into.
    lanes.setZoomAvailable (std::any_of (laneList.begin(), laneList.end(), [] (const auto& lane)
                                         { return lane->hasLayers() && lane->canDraw(); }));
}

void LanesView::updateWidths()
{
    // The display the Lanes are (mostly) on, in the same logical pixels as their width.
    const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds());
    const auto displayWidth = display != nullptr ? display->logicalBounds.getWidth() : 0;

    if (getWidth() > 0 && displayWidth > 0)
        lanes.setWidths (getWidth(), displayWidth);
}

void LanesView::setPlayhead (std::optional<double> secondsInSource)
{
    change ([&] (Lanes& shared) { shared.setPlayhead (secondsInSource); });
}

void LanesView::setFollowing (bool shouldFollow)
{
    change ([&] (Lanes& shared) { shared.setFollowing (shouldFollow); });
}

void LanesView::setFollowStyle (FollowStyle style, double playheadFraction)
{
    change ([&] (Lanes& shared) { shared.setFollowStyle (style, playheadFraction); });
}

void LanesView::zoomAroundPlayhead (double factor)
{
    if (! signDrag)
        change ([&] (Lanes& shared) { shared.zoomAroundPlayhead (factor); });
}

void LanesView::zoomOutToWholeSource()
{
    if (! signDrag)
        change ([] (Lanes& shared) { shared.zoomOutToWholeSource(); });
}

void LanesView::moveVisibleRangeTo (double startSeconds)
{
    if (! signDrag)
        change ([&] (Lanes& shared) { shared.moveStartTo (startSeconds); });
}

double LanesView::fractionAtX (float x) const noexcept
{
    return getWidth() > 0 ? (double) x / getWidth() : 0.0;
}

juce::Rectangle<int> LanesView::playheadArea (std::optional<double> fraction) const
{
    if (! fraction.has_value())
        return {};

    const auto x = juce::roundToInt (*fraction * getWidth());
    return { x - 2, 0, 4, getHeight() };
}

int LanesView::getLanesHeight() const noexcept
{
    return std::max (0, getHeight() - dividerHeight * std::max (0, (int) laneList.size() - 1));
}

std::optional<size_t> LanesView::dividerAt (float y) const
{
    if (! layoutEditable)
        return std::nullopt;

    // Each divider lies just below the Lane above it.
    for (size_t i = 0; i + 1 < laneList.size(); ++i)
        if (const auto top = laneList[i]->getBottom(); y >= (float) (top - dividerGrabMargin) && y < (float) (top + dividerHeight + dividerGrabMargin))
            return i;

    return std::nullopt;
}

void LanesView::showLaneMenu (size_t laneIndex, juce::Component& menuButton)
{
    const auto& lane = layout.getLanes()[laneIndex];
    const auto isOffered = [this] (LayerKind kind) { return sourceIsStereo || ! getSingleChannel (kind, 2).has_value(); };

    // What each item does to the Layout, by item ID - 1 (0 is no choice).
    std::vector<std::function<Layout (const Layout&)>> choices;
    const auto addChoice = [&choices] (std::function<Layout (const Layout&)> choice)
    {
        choices.push_back (std::move (choice));
        return (int) choices.size();
    };

    juce::PopupMenu addAbove, addBelow;
    std::vector<std::function<void()>> laneActions;
    const auto addAction = [&laneActions] (std::function<void()> action)
    {
        const auto id = firstLaneAction + (int) laneActions.size();
        laneActions.push_back (std::move (action));
        return id;
    };

    const auto addLaneItems = [&] (const juce::String& name, std::optional<LayerKind> kind)
    {
        addAbove.addItem (addAction ([this, laneIndex, kind]
                                    { applyLaneEdit (layout.withLaneAdded (laneIndex, LanePosition::above, kind), LaneEdit::insert, laneIndex); }),
                          name);
        addBelow.addItem (addAction ([this, laneIndex, kind]
                                    { applyLaneEdit (layout.withLaneAdded (laneIndex, LanePosition::below, kind), LaneEdit::insert, laneIndex + 1); }),
                          name);
    };

    addLaneItems ("Empty", std::nullopt);
    addAbove.addSeparator();
    addBelow.addSeparator();

    for (const auto kind : allLayerKinds)
        if (isOffered (kind))
            addLaneItems (describeLayer (kind), kind);

    const auto numLanes = layout.getLanes().size();
    juce::PopupMenu menu;
    menu.addSectionHeader ("Layers");

    for (const auto kind : allLayerKinds)
    {
        const auto ticked = lane.has (kind);

        // Waveform L and R are for a stereo Source, though a Lane that has one can always drop it.
        if (! isOffered (kind) && ! ticked)
            continue;

        // The Layout's last Layer stays: a Layout is never empty, though a Lane may be.
        const auto enabled = ! ticked || layout.withLayerRemoved (laneIndex, kind) != layout;
        menu.addItem (addChoice ([=] (const Layout& l)
                                 { return ticked ? l.withLayerRemoved (laneIndex, kind) : l.withLayerAdded (laneIndex, kind); }),
                      describeLayer (kind), enabled, ticked);
    }

    // The Lane's Layers top first, as they are seen; choosing one brings its controls to the front.
    juce::PopupMenu showGripsOf;
    const auto inFront = laneList[laneIndex]->getLayerWithGripsInFront();

    for (auto it = lane.layers.rbegin(); it != lane.layers.rend(); ++it)
        showGripsOf.addItem (firstShowGripsItem + (int) it->kind, describeLayer (it->kind), true, it->kind == inFront);

    menu.addSubMenu ("Show grips of", showGripsOf, lane.layers.size() > 1);
    menu.addSeparator();
    menu.addSubMenu ("Add Lane above", addAbove);
    menu.addSubMenu ("Add Lane below", addBelow);
    menu.addSeparator();
    menu.addItem (addAction ([this, laneIndex] { applyLaneEdit (layout.withLaneMovedUp (laneIndex), LaneEdit::swap, laneIndex, laneIndex - 1); }),
                  "Move up", laneIndex > 0);
    menu.addItem (addAction ([this, laneIndex] { applyLaneEdit (layout.withLaneMovedDown (laneIndex), LaneEdit::swap, laneIndex, laneIndex + 1); }),
                  "Move down", laneIndex + 1 < numLanes);
    menu.addSeparator();
    menu.addItem (addAction ([this, laneIndex] { removeLane (laneIndex); }), "Remove Lane",
                  layout.withLaneRemoved (laneIndex) != layout); // never the only Lane, or the only one with Layers

    showLayoutMenu (menu, menuButton, std::move (choices), [this, laneIndex, laneActions = std::move (laneActions)] (int itemId)
                    {
                        if (itemId >= firstShowGripsItem)
                            laneList[laneIndex]->bringGripsToFront ((LayerKind) (itemId - firstShowGripsItem));
                        else
                            laneActions[(size_t) (itemId - firstLaneAction)]();
                    });
}

void LanesView::removeLane (size_t laneIndex)
{
    const auto count = std::count_if (signs.begin(), signs.end(), [laneIndex] (const auto& sign) { return sign.laneIndex == laneIndex; });
    if (count == 0)
    {
        applyLaneEdit (layout.withLaneRemoved (laneIndex), LaneEdit::remove, laneIndex);
        return;
    }

    const auto options = juce::MessageBoxOptions()
                             .withIconType (juce::MessageBoxIconType::WarningIcon)
                             .withTitle ("Remove Lane?")
                             .withMessage ("Removing this Lane will also remove its " + juce::String (count) + (count == 1 ? " Sign." : " Signs."))
                             .withButton ("Remove Lane", 1)
                             .withButton (juce::MessageBoxButtonOptions ("Cancel", 0).withRole (juce::MessageBoxButtonRole::cancel))
                             .withAssociatedComponent (this);
    juce::AlertWindow::showAsync (options, [safeThis = juce::Component::SafePointer (this), laneIndex, revision = sheetRevision] (int result)
                                  {
                                      if (result == 1 && safeThis != nullptr && safeThis->layoutEditable && safeThis->sheetRevision == revision)
                                          safeThis->applyLaneEdit (safeThis->layout.withLaneRemoved (laneIndex), LaneEdit::remove, laneIndex);
                                  });
}

void LanesView::applyLaneEdit (const Layout& newLayout, LaneEdit edit, size_t index, size_t other)
{
    finishSignDrag (false);
    closeSignEditor();
    ++sheetRevision; // identical Lanes can swap places while their Signs still move
    selectSign (std::nullopt);

    if (edit == LaneEdit::remove)
        std::erase_if (signs, [index] (const auto& sign) { return sign.laneIndex == index; });

    for (auto& sign : signs)
    {
        switch (edit)
        {
            case LaneEdit::insert:
                if (sign.laneIndex >= index)
                    ++sign.laneIndex;
                break;
            case LaneEdit::swap:
                if (sign.laneIndex == index)
                    sign.laneIndex = other;
                else if (sign.laneIndex == other)
                    sign.laneIndex = index;
                break;
            case LaneEdit::remove:
                if (sign.laneIndex > index)
                    --sign.laneIndex;
                break;
        }
    }

    setLayout (newLayout);
    repaint();
    notifyLayoutChanged();
}

void LanesView::showLayerMenu (size_t laneIndex, LayerKind kind, juce::Component& menuButton)
{
    const auto& layers = layout.getLanes()[laneIndex].layers;
    const auto isTop = layers.back().kind == kind;
    const auto isBottom = layers.front().kind == kind;

    juce::PopupMenu menu;
    menu.addSectionHeader (describeLayer (kind));
    menu.addItem (1, "Bring forward", ! isTop);
    menu.addItem (2, "Send backward", ! isBottom);
    menu.addSeparator();
    menu.addItem (opacityItem, "Opacity...");

    const auto colourNames = describeColours (kind);

    for (size_t i = 0; i < colourNames.size(); ++i)
        menu.addItem (firstColourItem + (int) i, colourNames[i] + "...");

    menu.addSeparator();
    menu.addItem (3, "Remove", layout.withLayerRemoved (laneIndex, kind) != layout); // never the Layout's last Layer

    showLayoutMenu (menu, menuButton,
                    { [=] (const Layout& l) { return l.withLayerBroughtForward (laneIndex, kind); },
                      [=] (const Layout& l) { return l.withLayerSentBackward (laneIndex, kind); },
                      [=] (const Layout& l) { return l.withLayerRemoved (laneIndex, kind); } },
                    [this, laneIndex, kind, button = juce::Component::SafePointer (&menuButton)] (int itemId)
                    {
                        if (button == nullptr)
                            return;

                        if (itemId == opacityItem)
                            showOpacityEditor (laneIndex, kind, *button);
                        else
                            showColourEditor (laneIndex, kind, (size_t) (itemId - firstColourItem), *button);
                    });
}

const LayerLayout* LanesView::findLayer (size_t laneIndex, LayerKind kind) const
{
    if (laneIndex >= layout.getLanes().size())
        return nullptr;

    const auto& layers = layout.getLanes()[laneIndex].layers;
    const auto found = std::find_if (layers.begin(), layers.end(), [kind] (const auto& layer) { return layer.kind == kind; });
    return found != layers.end() ? &*found : nullptr;
}

void LanesView::showOpacityEditor (size_t laneIndex, LayerKind kind, juce::Component& button)
{
    const auto* layer = findLayer (laneIndex, kind);

    if (layer == nullptr)
        return;

    auto slider = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    slider->setRange (0.0, 100.0, 1.0);
    slider->setTextValueSuffix (" %");
    slider->setValue (layer->opacity * 100.0, juce::dontSendNotification);
    slider->setSize (260, 32);
    slider->onValueChange = [this, laneIndex, kind, &s = *slider]
    {
        const auto opacity = s.getValue() / 100.0;
        editLayer ([=] (const Layout& l) { return l.withLayerOpacity (laneIndex, kind, opacity); });
    };
    showLayerEditor (std::move (slider), button);
}

void LanesView::showColourEditor (size_t laneIndex, LayerKind kind, size_t colourIndex, juce::Component& button)
{
    const auto* layer = findLayer (laneIndex, kind);

    if (layer == nullptr || colourIndex >= layer->colours.size())
        return;

    showLayerEditor (std::make_unique<LayerColourSelector> (juce::Colour (layer->colours[colourIndex]), [this, laneIndex, kind, colourIndex] (juce::Colour colour)
                                                            { editLayer ([=] (const Layout& l) { return l.withLayerColour (laneIndex, kind, colourIndex, colour.getARGB()); }); }),
                     button);
}

void LanesView::showLayerEditor (std::unique_ptr<juce::Component> control, juce::Component& button)
{
    endDrag(); // one change at a time
    endLayerEdit();
    closeLayerEditor();
    layerEdit = LayerEdit { layout, ++lastLayerEditId };

    // A callout is deleted some time after it is dismissed, maybe once the next edit has started.
    auto content = std::make_unique<LayerEditorContent> (std::move (control), [safeThis = juce::Component::SafePointer (this), id = lastLayerEditId]
                                                         {
                                                             if (safeThis != nullptr)
                                                                 safeThis->endLayerEdit (id);
                                                         });
    layerEditor = &juce::CallOutBox::launchAsynchronously (std::move (content), button.getScreenBounds(), nullptr);
}

void LanesView::editLayer (const std::function<Layout (const Layout&)>& change)
{
    // Only while the callout's edit is under way: a new Layout set since (Reset Layout, say) ended it.
    if (layerEdit.has_value())
        applyLayout (change (layout));
}

void LanesView::endLayerEdit (std::optional<int> id)
{
    if (! layerEdit.has_value() || (id.has_value() && *id != layerEdit->id))
        return;

    const auto changed = layout != layerEdit->layoutAtStart;
    layerEdit.reset();

    // Once, as the callout closes, not on every step of the slider or the colour.
    if (changed)
        notifyLayoutChanged();
}

void LanesView::closeLayerEditor()
{
    if (layerEditor != nullptr)
        layerEditor->dismiss();

    layerEditor = nullptr;
}

void LanesView::showLayoutMenu (juce::PopupMenu menu, juce::Component& button, std::vector<std::function<Layout (const Layout&)>> choices,
                                std::function<void (int itemId)> onOtherItem)
{
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&button),
                        [safeThis = juce::Component::SafePointer (this), choices = std::move (choices), onOtherItem = std::move (onOtherItem),
                         layoutAtOpen = layout, revision = sheetRevision] (int result)
                        {
                            if (result <= 0 || safeThis == nullptr || safeThis->sheetRevision != revision)
                                return;

                            if ((size_t) result <= choices.size())
                                safeThis->applyMenuChoice (layoutAtOpen, choices[(size_t) result - 1] (layoutAtOpen));
                            else if (onOtherItem != nullptr && safeThis->layout == layoutAtOpen && safeThis->layoutEditable)
                                onOtherItem (result);
                        });
}

void LanesView::applyMenuChoice (const Layout& layoutAtOpen, const Layout& newLayout)
{
    // The Layout may have changed while the menu was open (Reset Layout, say), and the choice was made for the
    // Lanes the performer saw.
    if (layout != layoutAtOpen || ! layoutEditable || newLayout == layoutAtOpen)
        return;

    setLayout (newLayout);
    notifyLayoutChanged();
}

void LanesView::notifyLayoutChanged()
{
    if (onLayoutChanged != nullptr)
        onLayoutChanged (layout, signs);
}

void LanesView::mouseMove (const juce::MouseEvent& event)
{
    const auto hit = signAt (event.position);
    if (hit && hit->endpoint)
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    else
        setMouseCursor (! hit && dividerAt (event.position.y).has_value() ? juce::MouseCursor::UpDownResizeCursor
                                                                         : juce::MouseCursor::NormalCursor);
}

void LanesView::mouseDown (const juce::MouseEvent& event)
{
    const auto hit = signAt (event.position);
    const auto index = hit ? std::optional (hit->index) : std::nullopt;
    if (event.mods.isPopupMenu())
    {
        showSignMenu (event, index);
        return;
    }

    if (hit && event.mods.isLeftButtonDown())
    {
        startSignDrag (*hit, event.position);
        return;
    }

    if (const auto divider = dividerAt (event.position.y))
    {
        endDrag(); // one drag at a time
        dividerDrag = DividerDrag { *divider, layout, event.position.y };
        return; // never seeks
    }

    selectSign (index);

    if (! index.has_value() && onSeek != nullptr && getWidth() > 0)
        if (const auto time = lanes.timeAt (fractionAtX (event.position.x)))
            onSeek (*time);
}

void LanesView::mouseDrag (const juce::MouseEvent& event)
{
    if (signDrag)
    {
        if (signDrag->endpoint || event.mouseWasDraggedSinceMouseDown())
            dragSign (event.position);
        return;
    }

    if (! dividerDrag.has_value())
        return;

    applyLayout (dividerDrag->layoutAtStart.withDividerDragged (getLanesHeight(), dividerDrag->dividerIndex,
                                                                juce::roundToInt (event.position.y - dividerDrag->startY), minimumLaneHeight));
}

void LanesView::mouseUp (const juce::MouseEvent& event)
{
    if (! signDrag && ! dividerDrag.has_value())
        return;

    if (signDrag)
    {
        if (signDrag->endpoint || event.mouseWasDraggedSinceMouseDown())
            dragSign (event.position);
        finishSignDrag (true);
    }

    endDrag();
    mouseMove (event); // the mouse may have left the divider's grab area, held back by the minimum height
}

void LanesView::mouseWheelMove (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (! canZoom() || signDrag || dividerDrag.has_value() || gripDrag.has_value()) // dragging never zooms or scrolls
        return;

    if (event.mods.isCommandDown())
    {
        const auto factor = std::pow (2.0, (double) wheel.deltaY * zoomPerWheelUnit);
        change ([&] (Lanes& shared) { shared.zoomAt (factor, fractionAtX (event.position.x)); });
        return;
    }

    // Scrolling right or down (negative deltas) moves later in the Source.
    const auto delta = ! juce::exactlyEqual (wheel.deltaX, 0.0f) ? wheel.deltaX : (event.mods.isShiftDown() ? wheel.deltaY : 0.0f);

    if (! juce::exactlyEqual (delta, 0.0f))
        change ([&] (Lanes& shared) { shared.scrollBy (-(double) delta * movePerWheelUnit); });
    else
        Component::mouseWheelMove (event, wheel);
}

void LanesView::mouseMagnify (const juce::MouseEvent& event, float scaleFactor)
{
    if (signDrag || dividerDrag.has_value() || gripDrag.has_value())
        return;

    change ([&] (Lanes& shared) { shared.zoomAt (scaleFactor, fractionAtX (event.position.x)); });
}

void LanesView::paint (juce::Graphics& g)
{
    // Only the dividers show between the Lanes.
    g.fillAll (dividerColour);
    paintPlayhead (g, getHeight());
}

void LanesView::paintPlayhead (juce::Graphics& g, int height) const
{
    if (const auto area = playheadArea (paintedPlayhead).withHeight (height); ! area.isEmpty() && g.clipRegionIntersects (area))
    {
        g.setColour (juce::Colours::white);
        g.fillRect (juce::Rectangle<float> ((float) area.getCentreX() - 0.75f, 0.0f, 1.5f, (float) height));
    }
}

void LanesView::resized()
{
    // Stacked top to bottom with a divider between each two, sharing the rest of the height by their shares.
    auto area = getLocalBounds();
    const auto heights = layout.getLaneHeights (getLanesHeight());

    for (size_t i = 0; i < laneList.size(); ++i)
    {
        laneList[i]->setBounds (area.removeFromTop (heights[i]));
        area.removeFromTop (dividerHeight);
    }

    // Keeps the Visible Range, re-applying the deepest limit to the new width; the Playhead moves with the width.
    // Zoom is updated too, for when the Lanes were rebuilt from a new Layout.
    paintedPlayhead.reset();
    change ([this] (Lanes&) { updateCanZoom(); });
    positionSignEditor();
}
} // namespace diffuscore
