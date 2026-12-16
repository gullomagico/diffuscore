#include "LanesView.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <algorithm>
#include <cmath>

namespace diffuscore
{
namespace
{
constexpr int textPadding = 5;
constexpr int pointRadius = 5;
constexpr int pointGap = pointRadius + 3;
constexpr int endHandleSize = 9;
constexpr int intervalLineHeight = 2;

juce::Font signFont (const TextSign& sign, int laneHeight)
{
    const auto height = (float) laneHeight * (float) sign.sizePercent / 100.0f;
    return juce::Font (juce::FontOptions (std::min ((float) laneHeight, std::max (8.0f, height))));
}

juce::Rectangle<int> signLabelBounds (const TextSign& sign, const juce::Font& font,
                                      juce::Rectangle<int> area, juce::Point<int> anchor)
{
    if (sign.text.isEmpty())
        return {};

    const auto preferredWidth = juce::GlyphArrangement::getStringWidthInt (font, sign.text) + 2 * textPadding;
    const auto fontHeight = juce::roundToInt (font.getHeight());
    auto height = std::min (area.getHeight(), fontHeight + 4);
    const auto horizontalGap = sign.timing.endSeconds ? 0 : pointGap;
    const auto spaceToRight = area.getRight() - anchor.x - horizontalGap;
    const auto spaceToLeft = anchor.x - horizontalGap - area.getX();
    const auto labelOnLeft = preferredWidth > spaceToRight && spaceToLeft > spaceToRight;
    const auto width = std::clamp (labelOnLeft ? spaceToLeft : spaceToRight, 0, preferredWidth);
    const auto x = labelOnLeft ? anchor.x - horizontalGap - width : anchor.x + horizontalGap;
    auto labelTop = anchor.y - height / 2;
    if (sign.timing.endSeconds)
    {
        const auto above = anchor.y - area.getY();
        const auto below = area.getBottom() - anchor.y - intervalLineHeight;
        const auto placeAbove = above >= height + pointGap || above >= below;
        const auto available = placeAbove ? above : below;
        if (available >= fontHeight)
        {
            height = std::min (height, available);
            const auto gap = std::min (pointGap, available - height);
            labelTop = placeAbove ? anchor.y - height - gap : anchor.y + intervalLineHeight + gap;
        }
    }

    const auto y = std::clamp (labelTop, area.getY(), area.getBottom() - height);
    return { x, y, width, height };
}

juce::Rectangle<int> pointBounds (juce::Point<int> anchor)
{
    return juce::Rectangle<int> (2 * pointRadius + 3, 2 * pointRadius + 3).withCentre (anchor);
}

void drawSignLabel (juce::Graphics& g, Lane& lane, const TextSign& sign, const juce::Font& font,
                    juce::Rectangle<int> label, bool selected)
{
    if (! label.isEmpty() && g.clipRegionIntersects (label))
    {
        {
            const juce::Graphics::ScopedSaveState state (g);
            juce::Path backdrop;
            backdrop.addRoundedRectangle (label.toFloat(), 3.0f);
            if (g.reduceClipRegion (backdrop))
            {
                lane.paintBlurredBackground (g, label);
                g.fillAll (juce::Colours::black.withAlpha (0.44f));
            }
        }
        if (selected)
        {
            g.setColour (juce::Colours::white);
            g.drawRoundedRectangle (label.toFloat().reduced (0.5f), 3.0f, 1.0f);
        }

        g.setColour (juce::Colour (sign.colour));
        g.setFont (font);
        g.drawText (sign.text, label.reduced (textPadding, 0), juce::Justification::centredLeft, true);
    }
}

void drawDiamond (juce::Graphics& g, juce::Point<int> anchor)
{
    if (! g.clipRegionIntersects (pointBounds (anchor)))
        return;

    const auto centre = anchor.toFloat();
    juce::Path diamond;
    diamond.startNewSubPath (centre.translated (0.0f, -(float) pointRadius));
    diamond.lineTo (centre.translated ((float) pointRadius, 0.0f));
    diamond.lineTo (centre.translated (0.0f, (float) pointRadius));
    diamond.lineTo (centre.translated (-(float) pointRadius, 0.0f));
    diamond.closeSubPath();
    g.setColour (juce::Colours::white);
    g.fillPath (diamond);
    g.setColour (juce::Colour (0xff202020));
    g.strokePath (diamond, juce::PathStrokeType (1.5f));
}

class TextSignEditor final : public juce::Component,
                            private juce::ChangeListener
{
public:
    TextSignEditor (TextSign sign, bool editing)
        : draft (std::move (sign))
        , apply (editing ? "Apply" : "Add")
    {
        setOpaque (true);

        addAndMakeVisible (text);
        text.setName ("Text");
        text.setTextToShowWhenEmpty ("Text", juce::Colours::lightgrey);
        text.setText (draft.text, false);
        text.onTextChange = [this]
        {
            apply.setEnabled (text.getText().trim().isNotEmpty());
            onChange (readDraft());
        };
        text.onReturnKey = [this] { confirm(); };
        text.onEscapeKey = [this] { onCancel(); };

        addAndMakeVisible (colourLabel);
        addAndMakeVisible (colour);
        colour.setCurrentColour (juce::Colour (draft.colour), juce::dontSendNotification);
        colour.addChangeListener (this);

        addAndMakeVisible (sizeLabel);
        addAndMakeVisible (size);
        size.setName ("Size");
        size.setRange (TextSign::minimumSizePercent, TextSign::maximumSizePercent, 1);
        size.setValue (draft.sizePercent, juce::dontSendNotification);
        size.setTextValueSuffix (" %");
        size.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 24);
        size.onValueChange = [this] { onChange (readDraft()); };

        addAndMakeVisible (apply);
        addAndMakeVisible (cancel);
        apply.setEnabled (draft.text.trim().isNotEmpty());
        apply.onClick = [this] { confirm(); };
        cancel.onClick = [this] { onCancel(); };
        setSize (280, 220);
    }

    ~TextSignEditor() override
    {
        colour.removeChangeListener (this);
        if (onCancel != nullptr)
            onCancel();
    }

    void focusText()
    {
        text.grabKeyboardFocus();
        text.selectAll();
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (8);
        text.setBounds (area.removeFromTop (28));
        area.removeFromTop (4);
        colourLabel.setBounds (area.removeFromTop (20));
        colour.setBounds (area.removeFromTop (88));
        auto sizeRow = area.removeFromTop (30);
        sizeLabel.setBounds (sizeRow.removeFromLeft (42));
        size.setBounds (sizeRow);
        auto buttons = area.removeFromBottom (26);
        apply.setBounds (buttons.removeFromRight (72));
        buttons.removeFromRight (8);
        cancel.setBounds (buttons.removeFromRight (72));
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (findColour (juce::TextButton::buttonColourId).withAlpha (1.0f));
    }

    std::function<void (TextSign)> onChange;
    std::function<void (TextSign)> onConfirm;
    std::function<void()> onCancel;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        onChange (readDraft());
    }

    TextSign readDraft() const
    {
        auto sign = draft;
        sign.text = text.getText().trim();
        sign.colour = colour.getCurrentColour().getARGB();
        sign.sizePercent = (int) size.getValue();
        return sign;
    }

    void confirm()
    {
        if (auto sign = readDraft(); sign.text.isNotEmpty())
            onConfirm (std::move (sign));
    }

    const TextSign draft;
    juce::TextEditor text;
    juce::Label colourLabel { {}, "Colour" };
    juce::ColourSelector colour { juce::ColourSelector::showColourAtTop | juce::ColourSelector::showColourspace, 2, 4 };
    juce::Label sizeLabel { {}, "Size" };
    juce::Slider size { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::TextButton apply;
    juce::TextButton cancel { "Cancel" };
};
} // namespace

void LanesView::setTextSigns (const std::vector<TextSign>& signs)
{
    if (textSigns == signs)
        return;

    finishSignDrag (false);
    ++sheetRevision;
    closeTextSignEditor();
    textSigns = signs;
    selectedSign.reset();
    repaint();
}

std::optional<LanesView::SignPlacement> LanesView::signPlacement (const TextSign& sign) const
{
    const auto& range = lanes.getVisibleRange();
    const auto start = sign.timing.startSeconds;
    const auto end = sign.timing.getEnd();
    if (! range || end < range->getStart() || start > range->getEnd() || sign.laneIndex >= laneList.size())
        return std::nullopt;

    const auto lane = laneList[sign.laneIndex]->getBounds();
    if (lane.isEmpty())
        return std::nullopt;

    const auto font = signFont (sign, lane.getHeight());
    const auto xAt = [&] (double seconds)
    {
        const auto fraction = std::clamp (range->fractionOf (seconds), 0.0, 1.0);
        return lane.getX() + std::min (lane.getWidth() - 1, juce::roundToInt (fraction * lane.getWidth()));
    };
    const auto y = lane.getY() + std::min (lane.getHeight() - 1, juce::roundToInt (sign.heightShare * lane.getHeight()));
    const juce::Point<int> anchor { xAt (start), y };
    SignPlacement placement { anchor, signLabelBounds (sign, font, lane, anchor), {}, {}, {} };

    if (! sign.timing.endSeconds)
    {
        placement.endHandle = anchor;
        return placement;
    }

    const auto endX = xAt (end);
    placement.intervalLine = { anchor.x, y, endX - anchor.x + 1, intervalLineHeight };
    if (range->contains (start))
        placement.startHandle = anchor;

    if (range->contains (end))
    {
        auto endY = y;
        if (placement.startHandle && endX - anchor.x < pointGap + endHandleSize / 2)
        {
            // Separate the handles vertically when a short interval puts them at nearly the same x.
            const auto above = y - lane.getY();
            const auto below = lane.getBottom() - 1 - y;
            endY += above > below ? -std::min (above, 2 * pointGap) : std::min (below, 2 * pointGap);
        }
        placement.endHandle = juce::Point<int> (endX, endY);
    }

    return placement;
}

void LanesView::paintTextSigns (juce::Graphics& g, size_t laneIndex) const
{
    auto& lane = *laneList[laneIndex];

    const auto paintSign = [&] (const TextSign& sign, bool selected)
    {
        if (sign.laneIndex != laneIndex)
            return;

        const auto placement = signPlacement (sign);
        if (! placement)
            return;

        const auto origin = lane.getPosition();
        const auto line = placement->intervalLine - origin;
        if (sign.timing.endSeconds)
        {
            g.setColour (juce::Colour (0xff202020));
            g.fillRect (line.expanded (0, 1));
            g.setColour (juce::Colour (sign.colour));
            g.fillRect (line);
        }

        drawSignLabel (g, lane, sign, signFont (sign, lane.getHeight()), placement->label - origin, selected);

        if (placement->startHandle)
            drawDiamond (g, *placement->startHandle - origin);
        if (placement->endHandle)
        {
            const auto end = *placement->endHandle - origin;
            if (sign.timing.endSeconds)
            {
                g.setColour (juce::Colour (sign.colour));
                g.drawVerticalLine (end.x, (float) std::min (end.y, line.getY()), (float) std::max (end.y, line.getBottom()));
                const auto handle = juce::Rectangle<int> (endHandleSize, endHandleSize).withCentre (end);
                g.setColour (juce::Colours::white);
                g.fillRect (handle);
                g.setColour (juce::Colour (0xff202020));
                g.drawRect (handle);
            }
            else
                drawDiamond (g, end);
        }
    };

    for (size_t i = 0; i < textSigns.size(); ++i)
    {
        if (signDrag && signDrag->index == i)
        {
            auto sign = textSigns[i];
            sign.timing = signDrag->timing;
            paintSign (sign, true);
        }
        else
            paintSign (textSignEdit && textSignEdit->index == i ? textSignEdit->draft : textSigns[i], selectedSign == i);
    }

    if (textSignEdit && ! textSignEdit->index.has_value())
        paintSign (textSignEdit->draft, true);
}

std::optional<LanesView::SignHit> LanesView::signAt (juce::Point<float> position) const
{
    // The last Sign drawn is on top at an overlap.
    for (size_t i = textSigns.size(); i > 0; --i)
    {
        const auto& sign = textSigns[i - 1];
        const auto placement = signPlacement (sign);
        if (! placement || ! laneList[sign.laneIndex]->getBounds().toFloat().contains (position))
            continue;

        const auto isOver = [&] (const auto& handle) { return handle && pointBounds (*handle).toFloat().contains (position); };
        const auto overStart = isOver (placement->startHandle);
        const auto overEnd = isOver (placement->endHandle);
        if (overStart && (! overEnd || position.getDistanceSquaredFrom (placement->startHandle->toFloat())
                                          < position.getDistanceSquaredFrom (placement->endHandle->toFloat())))
            return SignHit { i - 1, SignTiming::Endpoint::start };
        if (overEnd)
            return SignHit { i - 1, SignTiming::Endpoint::end };
        if (placement->label.toFloat().contains (position)
            || (sign.timing.endSeconds && placement->intervalLine.expanded (0, 4).toFloat().contains (position)))
            return SignHit { i - 1, std::nullopt };
    }

    return std::nullopt;
}

void LanesView::startSignDrag (size_t index, SignTiming::Endpoint endpoint, float x)
{
    endDrag();
    closeTextSignEditor();
    selectSign (index);
    signDrag = SignDrag { index, endpoint, x, textSigns[index].timing };
    change ([] (Lanes& shared) { shared.setFollowSuspended (true); });
}

void LanesView::dragSign (float x)
{
    const auto& range = lanes.getVisibleRange();
    if (! range || getWidth() <= 0)
        return;

    auto& drag = *signDrag;
    const auto& original = textSigns[drag.index].timing;
    const auto delta = x - drag.startX;
    const auto secondsPerPixel = range->getLength() / getWidth();
    auto seconds = original.getTime (drag.endpoint) + delta * secondsPerPixel;
    const auto movingStart = drag.endpoint == SignTiming::Endpoint::start;
    const auto otherTime = movingStart ? original.getEnd() : original.startSeconds;

    // At the displayed precision the handles can meet without their underlying times being equal.
    const auto movingTogether = movingStart ? delta > 0.0f : delta < 0.0f;
    if (movingTogether && range->contains (otherTime) && std::abs (seconds - otherTime) <= secondsPerPixel)
        seconds = otherTime;

    drag.timing = original.withEndpoint (drag.endpoint, seconds, range->getSourceDuration());
    laneList[textSigns[drag.index].laneIndex]->repaint();
}

void LanesView::finishSignDrag (bool commit)
{
    if (! signDrag)
        return;

    const auto drag = *signDrag;
    signDrag.reset();
    auto& sign = textSigns[drag.index];
    const auto changed = commit && drag.timing != sign.timing;
    if (changed)
    {
        sign.timing = drag.timing;
        ++sheetRevision;
    }

    repaint();
    change ([] (Lanes& shared) { shared.setFollowSuspended (false); });
    if (changed && onTextSignsChanged != nullptr)
        onTextSignsChanged (textSigns);
}

void LanesView::selectSign (std::optional<size_t> index)
{
    if (selectedSign != index)
    {
        selectedSign = index;
        repaint();
    }
}

void LanesView::showSignMenu (const juce::MouseEvent& event, std::optional<size_t> index)
{
    const auto lane = std::find_if (laneList.begin(), laneList.end(), [&] (const auto& candidate)
                                    { return candidate->getBounds().toFloat().contains (event.position); });
    const auto time = lanes.timeAt (fractionAtX (event.position.x));
    if (lane == laneList.end() || ! time.has_value())
        return;

    TextSign draft;
    if (index.has_value())
        draft = textSigns[*index];
    else
    {
        draft.laneIndex = (size_t) std::distance (laneList.begin(), lane);
        draft.timing.startSeconds = *time;
        draft.heightShare = ((double) event.position.y - (*lane)->getY()) / (*lane)->getHeight();
    }

    setFollowing (false);
    selectSign (index);
    juce::PopupMenu menu;
    menu.addItem (1, index.has_value() ? "Edit Text Sign..." : "Text");
    const auto anchor = event.getPosition();
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (juce::Rectangle<int> (1, 1).withPosition (event.getScreenPosition())),
                        [safeThis = juce::Component::SafePointer (this), draft, index, anchor, revision = sheetRevision] (int result)
                        {
                            if (result == 1 && safeThis != nullptr && safeThis->sheetRevision == revision)
                                safeThis->showTextSignEditor (draft, index, anchor);
                        });
}

void LanesView::showTextSignEditor (TextSign draft, std::optional<size_t> index, juce::Point<int> anchor)
{
    closeTextSignEditor();
    const auto id = ++lastTextSignEditId;
    auto content = std::make_unique<TextSignEditor> (draft, index.has_value());
    textSignEdit = TextSignEdit { std::move (draft), index, id };
    const auto safeThis = juce::Component::SafePointer (this);
    content->onChange = [safeThis, id] (TextSign sign)
    {
        if (safeThis == nullptr || ! safeThis->textSignEdit || safeThis->textSignEdit->id != id)
            return;

        const auto textChanged = safeThis->textSignEdit->draft.text != sign.text;
        safeThis->textSignEdit->draft = std::move (sign);
        if (textChanged)
            safeThis->positionTextSignEditor();
        safeThis->repaint();
    };
    content->onCancel = [safeThis, id]
    {
        if (safeThis != nullptr)
            safeThis->closeTextSignEditor (id);
    };
    content->onConfirm = [safeThis, id, index, revision = sheetRevision] (TextSign sign)
    {
        if (safeThis == nullptr || ! safeThis->textSignEdit || safeThis->textSignEdit->id != id
            || safeThis->sheetRevision != revision)
            return;

        if (index.has_value())
            safeThis->textSigns[*index] = std::move (sign);
        else
            safeThis->textSigns.push_back (std::move (sign));

        ++safeThis->sheetRevision;
        safeThis->selectedSign = index.value_or (safeThis->textSigns.size() - 1);
        safeThis->closeTextSignEditor (id);
        if (safeThis->onTextSignsChanged != nullptr)
            safeThis->onTextSignsChanged (safeThis->textSigns);
    };

    auto* editor = content.get();
    textSignEditor = &juce::CallOutBox::launchAsynchronously (std::move (content), juce::Rectangle<int> (1, 1).withPosition (anchor), this);
    positionTextSignEditor();
    repaint();
    editor->focusText();
}

void LanesView::positionTextSignEditor()
{
    if (textSignEditor == nullptr || ! textSignEdit)
        return;

    auto sign = textSignEdit->draft;
    const auto placement = signPlacement (sign);
    if (! placement)
        return;

    auto target = pointBounds (placement->anchor);
    // Reserve room for the label throughout a slider drag, including if it flips across its anchor.
    if (sign.text.isNotEmpty())
    {
        const auto lane = laneList[sign.laneIndex]->getBounds();
        for (sign.sizePercent = TextSign::minimumSizePercent; sign.sizePercent <= TextSign::maximumSizePercent; ++sign.sizePercent)
        {
            const auto font = signFont (sign, lane.getHeight());
            target = target.getUnion (signLabelBounds (sign, font, lane, placement->anchor));
        }
    }

    const auto editorBounds = textSignEditor->getBounds();
    if (editorBounds.reduced (textSignEditor->getBorderSize()).intersects (target) || ! getLocalBounds().contains (editorBounds))
        textSignEditor->updatePosition (target, getLocalBounds());
}

void LanesView::closeTextSignEditor (std::optional<size_t> id)
{
    if (! textSignEdit || (id.has_value() && textSignEdit->id != *id))
        return;

    textSignEdit.reset();
    if (textSignEditor != nullptr && textSignEditor->isCurrentlyModal (false))
        textSignEditor->dismiss();

    textSignEditor = nullptr;
    repaint();
}
} // namespace diffuscore
