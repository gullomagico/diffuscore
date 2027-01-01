#pragma once

#include "Lane.h"

#include <Lanes.h>
#include <ScoreContent.h>

namespace diffuscore
{
/** The Lanes, stacked top to bottom as the Layout says, sharing one Visible Range, Follow and Playhead
    (ADR-0007, core Lanes). Their Layers draw from the shared SourceAnalyses. Draws the Playhead across every Lane, and handles the mouse over all of them: a click reports where in the
    Source it landed through onSeek.

    While the Layout is editable (setLayoutEditable()), dragging the divider between two Lanes moves height between
    them alone, never making either shorter than a minimum (about 32 pixels), and reports the new Layout through
    onContentChanged once the drag ends. The heights stay proportions, so a resized window scales every Lane; in a
    window too small for every Lane to have the minimum, they all shrink in proportion.

    While the Layout is editable, each Lane shows a menu button in its top-right corner opening the Lane menu
    (ADR-0009: the Layout changes only through such controls): tick or untick its Layers (Waveform L and R only for a
    stereo Source; never the Layout's last Layer, though a Lane may be left empty; a new one on top, at full height),
    bring one Layer's controls in front of the others' (Show grips of, listing them top first), add a Lane above or
    below it (empty, or of one Layer chosen in a submenu, at half its height), move it up or down, or remove it
    (never the only Lane with Layers). Each Layer shows a menu button (Bring forward,
    Send backward, Opacity, its colours for a Waveform Layer, Remove, unless it is the Layout's last), a move grip dragging it up or down within its
    Lane, and a resize grip changing its height down to a minimum (16 pixels), both stopping at the Lane's edges.
    Opacity and each colour open a callout by the Layer's menu button, a slider or a colour selector whose changes
    show at once. Menu changes are reported through onContentChanged at once; grip drags, as divider drags, once they
    end; opacity and colours, once their callout closes. A context click on a Lane creates or edits a Sign.
    Clicking a Sign selects it. Dragging its body moves it and dragging a handle edits its time. Either
    drag suspends Follow. Clicking the background seeks.

    Zoom and scroll become available as soon as any Lane can draw a Layer (ADR-0007), starting from the whole
    Source; a Lane still being analysed shows its own progress meanwhile. Ctrl/Cmd + wheel and pinch zoom around
    the mouse; horizontal scroll and Shift + wheel move the Visible Range. Until then, the Playhead and clicks
    map over the whole Source.

    On Linux, JUCE delivers neither horizontal scroll nor pinch (ADR-0005): there, Ctrl + wheel (or
    Ctrl + two-finger scroll) zooms and Shift + wheel moves; the handlers below still serve macOS and Windows.

    Follow keeps the Playhead in view as it moves, by page turn or continuous scrolling (setFollowStyle()). It is
    on for every new Source; any scroll or zoom by hand (here, or through the zoom and move functions below)
    switches it off. */
class LanesView final : public juce::Component,
                        private SourceAnalyses::Listener
{
public:
    /** Starts with the default Layout. analyses must outlive this LanesView; whoever owns it sets its Source. */
    explicit LanesView (SourceAnalyses& analyses);
    ~LanesView() override;

    /** Shows this Score's Layout and the Signs in its Lanes. If the Layout differs from the current one, builds the
        Lanes from it, each under a thin divider, drawing their Layers with its scales; when the number of Lanes is the
        same, the Lanes are kept and told their new Layers and scales. The Visible Range, Follow and the Playhead stay
        as they were. A drag of a divider or a grip under way is abandoned, as is an edit of a Layer's opacity or
        colours, closing its callout. If the Layout or the Signs differ, so are a drag of a Sign and an edit in the Sign
        editor. */
    void setContent (const ScoreContent& content);

    /** Whether the performer may drag the dividers and use the Lane and Layer controls (menu buttons and grips).
        Switched off, a drag under way ends where it is, reporting the Layout as a finished drag does, and so does an
        edit of a Layer's opacity or colours, closing its callout. */
    void setLayoutEditable (bool shouldBeEditable);

    /** Called with the whole content, as shown, after every edit the performer makes to the Layout or the Signs: once
        a drag of a divider, a grip or a Sign has ended, or the callout of a Layer's opacity or colour has closed, if it
        changed anything, and on every change made through the Lane, Layer and Sign menus or the Sign editor. */
    std::function<void (const ScoreContent&)> onContentChanged;

    /** Maps the Lanes over this Source, from the whole Source with Follow on, or over nothing when nullptr.
        The Lanes draw it once the SourceAnalyses have analysed it. */
    void setSource (const Source* source);

    /** Moves the Playhead to this time in the Source, in seconds, or hides it.
        It is also hidden while outside the Visible Range; with Follow on, the Visible Range moves to show it. */
    void setPlayhead (std::optional<double> secondsInSource);

    /** Called on a click with the time in the Source under the mouse, in seconds; never for a context click, nor
        for a click on a divider or a control while the Layout is editable. */
    std::function<void (double secondsInSource)> onSeek;

    /** The Visible Range (the whole Source until zoom is available), or none without a Source. */
    const std::optional<VisibleRange>& getVisibleRange() const noexcept { return lanes.getVisibleRange(); }

    /** Called whenever the Visible Range changes: on a new Source, zoom, scroll, Follow or resize. */
    std::function<void()> onVisibleRangeChanged;

    bool isFollowing() const noexcept { return lanes.isFollowing(); }

    /** Switches Follow on, bringing the Playhead into view at once, or off. */
    void setFollowing (bool shouldFollow);

    /** Chooses how Follow moves the Visible Range, and where the Playhead stays across the width with
        continuous scrolling; takes effect at once, even during playback. */
    void setFollowStyle (FollowStyle style, double playheadFraction);

    /** Called when Follow switches on or off, including when a scroll or zoom by hand switches it off. */
    std::function<void()> onFollowingChanged;

    bool canZoom() const noexcept { return lanes.canZoom(); }

    /** Called when zoom becomes available, or stops being available. */
    std::function<void()> onCanZoomChanged;

    /** Zooms in by this factor (below 1 zooms out) around the Playhead, or around the centre of the
        Visible Range when the Playhead is outside it. Does nothing until zoom is available. */
    void zoomAroundPlayhead (double factor);

    void zoomOutToWholeSource();

    /** Moves the Visible Range, keeping its length, so it starts at this time (stopping at the ends of the
        Source), as scrolling by hand does. Does nothing until zoom is available. */
    void moveVisibleRangeTo (double startSeconds);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent& event) override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;
    void mouseWheelMove (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;
    void mouseMagnify (const juce::MouseEvent& event, float scaleFactor) override;

private:
    // SourceAnalyses::Listener
    void analysisResultsChanged() override;
    void analysisProgressChanged() override;

    /** Applies a change to the shared state, then tells the Lanes and listeners what it changed. */
    void change (const std::function<void (Lanes&)>& changeLanes);
    /** Shows this Layout, ending a drag of a divider or a grip, or an edit of a Layer, without reporting it. */
    void setLayout (const Layout& newLayout);
    /** setLayout(), without ending a drag of a divider or a grip: for the drag itself. */
    void applyLayout (const Layout& newLayout);
    void updateWidths();
    void updateCanZoom();
    double fractionAtX (float x) const noexcept;
    juce::Rectangle<int> playheadArea (std::optional<double> fraction) const;
    void paintPlayhead (juce::Graphics& g, int height) const;
    /** The height the Lanes share, without the dividers between them. */
    int getLanesHeight() const noexcept;
    /** The divider whose grab area is under this y, while the Layout is editable: the index of the Lane above it. */
    std::optional<size_t> dividerAt (float y) const;
    /** The index of this Lane, top to bottom, if it is still one of them. */
    std::optional<size_t> indexOf (const Lane& lane) const;
    /** Opens the Lane menu for the Lane at laneIndex by its menu button, applying and reporting the change chosen. */
    void showLaneMenu (size_t laneIndex, juce::Component& menuButton);
    /** Opens the Layer menu for the Layer of this kind in the Lane at laneIndex by its menu button, applying and
        reporting the change chosen. */
    void showLayerMenu (size_t laneIndex, LayerKind kind, juce::Component& menuButton);
    /** The Layer of this kind in the Lane at laneIndex, or nullptr if there is none. */
    const LayerLayout* findLayer (size_t laneIndex, LayerKind kind) const;
    /** Opens a callout by this button with a slider for the opacity of the Layer of this kind in the Lane at laneIndex. */
    void showOpacityEditor (size_t laneIndex, LayerKind kind, juce::Component& button);
    /** Opens a callout by this button with a colour selector for colour colourIndex of the Layer of this kind in the
        Lane at laneIndex. */
    void showColourEditor (size_t laneIndex, LayerKind kind, size_t colourIndex, juce::Component& button);
    /** Opens a callout by this button showing this control, starting an edit of a Layer that ends as it closes,
        ending any drag or other edit. */
    void showLayerEditor (std::unique_ptr<juce::Component> control, juce::Component& button);
    /** Applies this change to the Layout at once, while an edit of a Layer is under way; reports nothing yet. */
    void editLayer (const std::function<Layout (const Layout&)>& change);
    /** Ends an edit of a Layer under way (only the one with this id, if given), reporting the Layout if it changed. */
    void endLayerEdit (std::optional<int> id = std::nullopt);
    /** Closes the callout of an edit of a Layer, if open. */
    void closeLayerEditor();
    /** Shows a menu of changes to the Layout by this button: item ID n applies choices[n - 1] to the Layout as it
        was at opening; any other ID, an item that changes no Layout, calls onOtherItem with the ID, if the Layout is
        unchanged by then. */
    void showLayoutMenu (juce::PopupMenu menu, juce::Component& button, std::vector<std::function<Layout (const Layout&)>> choices,
                         std::function<void (int itemId)> onOtherItem = nullptr);
    /** Starts a drag of this grip on the Layer of this kind in the Lane at laneIndex, ending any other drag, or an edit
        of a Layer. */
    void startGripDrag (size_t laneIndex, LayerKind kind, Lane::Grip grip);
    /** Moves or resizes the Layer of the grip dragged, by this distance from where the drag started. */
    void dragGrip (int distance);
    /** Ends a drag of a divider or a grip under way where it is, reporting the Layout if it changed. */
    void endDrag();
    /** Applies and reports a Layout chosen in a Lane or Layer menu, unless the Layout has changed since it opened. */
    void applyMenuChoice (const Layout& layoutAtOpen, const Layout& newLayout);
    void setSigns (const std::vector<Sign>& newSigns);
    void notifyContentChanged();

    /** Applies and reports the content after adding, moving or removing a Lane. */
    void applyLaneEdit (const ScoreContent& edited);
    void removeLane (size_t laneIndex);

    struct SignPlacement
    {
        juce::Point<int> anchor;
        juce::Rectangle<int> label;
        juce::Rectangle<int> intervalLine;
        std::optional<juce::Point<int>> startHandle;
        std::optional<juce::Point<int>> endHandle;
        juce::Path outline;
        juce::Path arrowhead;
        float strokeWidth = 0.0f;
    };

    struct SignHit
    {
        size_t index;
        std::optional<SignTiming::Endpoint> endpoint;
    };

    void paintSigns (juce::Graphics& g, size_t laneIndex) const;
    std::optional<SignPlacement> signPlacement (const Sign& sign, bool selected) const;
    SignPlacement shapePlacement (const Sign& sign, const ShapeSign& shape, const VisibleRange& range,
                                  juce::Rectangle<int> lane, bool selected) const;
    std::optional<SignHit> signAt (juce::Point<float> position) const;
    std::optional<size_t> laneAtY (float y) const;
    void selectSign (std::optional<size_t> index);
    /** Applies and reports the content after an edit of its Signs, then selects this one, or none. */
    void applySignEdit (const ScoreContent& edited, std::optional<size_t> signToSelect);
    void startSignDrag (SignHit hit, juce::Point<float> position);
    void dragSign (juce::Point<float> position);
    void finishSignDrag (bool commit);
    void showSignMenu (const juce::MouseEvent& event, std::optional<size_t> index);
    void showSignEditor (Sign draft, std::optional<size_t> index, juce::Point<int> anchor);
    void positionSignEditor();
    void closeSignEditor (std::optional<size_t> id = std::nullopt);

    struct SignEdit
    {
        Sign draft;
        std::optional<size_t> index;
        size_t id;
    };

    struct SignDrag
    {
        size_t index;
        std::optional<SignTiming::Endpoint> endpoint;
        juce::Point<float> startPosition;
        Sign draft;
    };

    /** A drag of a divider under way. */
    struct DividerDrag
    {
        size_t dividerIndex;
        Layout layoutAtStart; // the drag always starts from it, so rounding never builds up over many mouse moves
        float startY;
    };

    /** A drag of a Layer's grip under way. */
    struct GripDrag
    {
        size_t laneIndex;
        LayerKind kind;
        Lane::Grip grip;
        Layout layoutAtStart; // as for a divider
    };

    /** An edit of a Layer's opacity or colours in a callout, under way. */
    struct LayerEdit
    {
        Layout layoutAtStart; // to report the Layout only if it changed
        int id; // the callout of this edit ends it, never a later one
    };

    SourceAnalyses& analyses;
    Lanes lanes;
    ScoreContent scoreContent;
    std::vector<std::unique_ptr<Lane>> laneList; // top to bottom, as in the Layout
    bool layoutEditable = false;
    bool sourceIsStereo = false; // the Lane menu offers Waveform L and R only for a stereo Source
    std::optional<DividerDrag> dividerDrag;
    std::optional<GripDrag> gripDrag;
    std::optional<LayerEdit> layerEdit;
    juce::Component::SafePointer<juce::CallOutBox> layerEditor; // the callout of layerEdit, while open
    int lastLayerEditId = 0;
    std::optional<Sign> copiedSign;
    std::optional<size_t> selectedSign;
    std::optional<SignDrag> signDrag;
    std::optional<SignEdit> signEdit;
    juce::Component::SafePointer<juce::CallOutBox> signEditor;
    size_t lastSignEditId = 0;
    size_t sheetRevision = 0; // invalidates asynchronous choices when their target may have changed
    // What the Lanes and listeners were last told, so they hear only of changes.
    std::optional<VisibleRange> notifiedRange;
    std::optional<double> paintedPlayhead; // as a fraction of the width
    bool notifiedFollowing = true;
    bool notifiedCanZoom = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LanesView)
};
} // namespace diffuscore
