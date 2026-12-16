#include "LanesView.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace diffuscore
{
namespace
{
constexpr int textPadding = 5;
constexpr int pointRadius = 5;
constexpr int pointGap = pointRadius + 3;
constexpr int endHandleSize = 9;
constexpr int intervalLineHeight = 2;
constexpr double pointShapeHalfWidthShare = 0.18;

juce::Font signFont (const TextSign& sign, int laneHeight)
{
    const auto height = (float) laneHeight * (float) sign.sizePercent / 100.0f;
    return juce::Font (juce::FontOptions (std::min ((float) laneHeight, std::max (8.0f, height))));
}

juce::Rectangle<int> signLabelBounds (const TextSign& text, const juce::Font& font,
                                      juce::Rectangle<int> area, juce::Point<int> anchor, bool timed)
{
    if (text.text.isEmpty())
        return {};

    const auto preferredWidth = juce::GlyphArrangement::getStringWidthInt (font, text.text) + 2 * textPadding;
    const auto fontHeight = juce::roundToInt (font.getHeight());
    auto height = std::min (area.getHeight(), fontHeight + 4);
    const auto horizontalGap = timed ? 0 : pointGap;
    const auto spaceToRight = area.getRight() - anchor.x - horizontalGap;
    const auto spaceToLeft = anchor.x - horizontalGap - area.getX();
    const auto labelOnLeft = preferredWidth > spaceToRight && spaceToLeft > spaceToRight;
    const auto width = std::clamp (labelOnLeft ? spaceToLeft : spaceToRight, 0, preferredWidth);
    const auto x = labelOnLeft ? anchor.x - horizontalGap - width : anchor.x + horizontalGap;
    auto labelTop = anchor.y - height / 2;
    if (timed)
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

void drawSignLabel (juce::Graphics& g, Lane& lane, const TextSign& text, ArgbColour colour,
                    const juce::Font& font, juce::Rectangle<int> label, bool selected)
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

        g.setColour (juce::Colour (colour));
        g.setFont (font);
        g.drawText (text.text, label.reduced (textPadding, 0), juce::Justification::centredLeft, true);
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

juce::Point<int> separateEndHandle (juce::Point<int> end, juce::Rectangle<int> lane)
{
    const auto above = end.y - lane.getY();
    const auto below = lane.getBottom() - 1 - end.y;
    end.y += above > below ? -std::min (above, 2 * pointGap) : std::min (below, 2 * pointGap);
    return end;
}

// Draw the visible portions of the four quarters. The curve coordinates stay close to the
// view even when an endpoint is far outside it, and the closing edges fall outside the clip.
void addVisibleEllipse (juce::Path& path, double left, double right, double clipLeft, double clipRight, float y, float yRadius)
{
    const auto width = right - left;
    const auto middle = left + width * 0.5;
    const auto first = std::max (left, clipLeft);
    const auto last = std::min (right, clipRight);
    if (first >= last)
        return;

    const auto addQuarter = [&] (double fromX, double toX, bool leftHalf, bool upper)
    {
        if (std::abs (fromX - toX) < 0.0001)
            return;

        const auto angleAt = [&] (double x)
        {
            const auto distance = leftHalf ? x - left : right - x;
            return 2.0 * std::asin (std::sqrt (std::clamp (distance / width, 0.0, 0.5)));
        };
        const auto fromAngle = angleAt (fromX);
        const auto toAngle = angleAt (toX);
        const auto tangentScale = (4.0 / 3.0) * std::tan ((toAngle - fromAngle) * 0.25);
        const auto radiusX = (leftHalf ? 0.5 : -0.5) * width;
        const auto radiusY = upper ? -(double) yRadius : (double) yRadius;
        const auto at = [&] (double x, double angle)
        {
            return juce::Point<float> { (float) x, y + (float) (radiusY * std::sin (angle)) };
        };
        const auto tangent = [&] (double angle)
        {
            return juce::Point<float> { (float) (radiusX * std::sin (angle) * tangentScale),
                                       (float) (radiusY * std::cos (angle) * tangentScale) };
        };
        const auto from = at (fromX, fromAngle);
        const auto to = at (toX, toAngle);
        if (path.isEmpty())
            path.startNewSubPath (from);
        else if (path.getCurrentPosition() != from)
            path.lineTo (from);
        path.cubicTo (from + tangent (fromAngle), to - tangent (toAngle), to);
    };

    const auto split = std::clamp (middle, first, last);
    addQuarter (first, split, true, true);
    addQuarter (split, last, false, true);
    addQuarter (last, split, false, false);
    addQuarter (split, first, true, false);
    path.closeSubPath();
}

struct ShapeChoice
{
    ShapeSign::Form form;
    const char* name;
};

constexpr ShapeChoice shapeChoices[] {
    { ShapeSign::Form::line, "Line" },
    { ShapeSign::Form::arrow, "Arrow" },
    { ShapeSign::Form::rectangle, "Rectangle" },
    { ShapeSign::Form::ellipse, "Ellipse" },
};

class SignEditor final : public juce::Component,
                         private juce::ChangeListener
{
public:
    SignEditor (Sign sign, bool editing)
        : draft (std::move (sign))
        , apply (editing ? "Apply" : "Add")
    {
        setOpaque (true);

        if (const auto* appearance = std::get_if<TextSign> (&draft.appearance))
        {
            addAndMakeVisible (text);
            text.setName ("Text");
            text.setTextToShowWhenEmpty ("Text", juce::Colours::lightgrey);
            text.setText (appearance->text, false);
            text.onTextChange = [this]
            {
                apply.setEnabled (text.getText().trim().isNotEmpty());
                preview();
            };
            text.onReturnKey = [this] { confirm(); };
            text.onEscapeKey = [this] { onCancel(); };
            configureSlider (size, sizeLabel, "Size", TextSign::minimumSizePercent, TextSign::maximumSizePercent, appearance->sizePercent);
            apply.setEnabled (appearance->text.trim().isNotEmpty());
            setSize (280, 220);
        }
        else
        {
            const auto& shape = std::get<ShapeSign> (draft.appearance);
            configureSlider (size, sizeLabel, "Stroke width", ShapeSign::minimumStrokePercent, ShapeSign::maximumStrokePercent, shape.strokePercent);
            if (shape.isClosed())
                configureSlider (geometry, geometryLabel, "Height", ShapeSign::minimumHeightPercent, ShapeSign::maximumHeightPercent, shape.heightPercent);
            else
                configureSlider (geometry, geometryLabel, "Slope", -ShapeSign::maximumSlopePercent, ShapeSign::maximumSlopePercent, shape.risePercent);

            if (shape.form == ShapeSign::Form::arrow)
            {
                addAndMakeVisible (arrowheadLabel);
                addAndMakeVisible (arrowhead);
                arrowhead.setName ("Arrowhead");
                arrowhead.addItem ("Start", 1);
                arrowhead.addItem ("End", 2);
                arrowhead.setSelectedId (shape.arrowhead == SignTiming::Endpoint::start ? 1 : 2, juce::dontSendNotification);
                arrowhead.onChange = [this] { preview(); };
            }
            setSize (280, arrowhead.isVisible() ? 246 : 216);
        }

        addAndMakeVisible (colourLabel);
        addAndMakeVisible (colour);
        colour.setCurrentColour (juce::Colour (draft.colour), juce::dontSendNotification);
        colour.addChangeListener (this);

        addAndMakeVisible (apply);
        addAndMakeVisible (cancel);
        apply.onClick = [this] { confirm(); };
        cancel.onClick = [this] { onCancel(); };
        resized();
    }

    ~SignEditor() override
    {
        colour.removeChangeListener (this);
        if (onCancel != nullptr)
            onCancel();
    }

    void focusText()
    {
        if (text.isVisible())
        {
            text.grabKeyboardFocus();
            text.selectAll();
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (8);
        if (text.isVisible())
        {
            text.setBounds (area.removeFromTop (28));
            area.removeFromTop (4);
        }
        colourLabel.setBounds (area.removeFromTop (20));
        colour.setBounds (area.removeFromTop (88));

        auto sizeRow = area.removeFromTop (30);
        const auto labelWidth = text.isVisible() ? 42 : 91;
        sizeLabel.setBounds (sizeRow.removeFromLeft (labelWidth));
        size.setBounds (sizeRow);

        if (geometry.isVisible())
        {
            auto geometryRow = area.removeFromTop (30);
            geometryLabel.setBounds (geometryRow.removeFromLeft (labelWidth));
            geometry.setBounds (geometryRow);
        }

        if (arrowhead.isVisible())
        {
            auto arrowheadRow = area.removeFromTop (30);
            arrowheadLabel.setBounds (arrowheadRow.removeFromLeft (labelWidth));
            arrowhead.setBounds (arrowheadRow.reduced (0, 3));
        }

        auto buttons = area.removeFromBottom (26);
        apply.setBounds (buttons.removeFromRight (72));
        buttons.removeFromRight (8);
        cancel.setBounds (buttons.removeFromRight (72));
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (findColour (juce::TextButton::buttonColourId).withAlpha (1.0f));
    }

    std::function<void (Sign)> onChange;
    std::function<void (Sign)> onConfirm;
    std::function<void()> onCancel;

private:
    void configureSlider (juce::Slider& slider, juce::Label& label, const juce::String& name, int min, int max, int value)
    {
        addAndMakeVisible (label);
        label.setText (name, juce::dontSendNotification);
        addAndMakeVisible (slider);
        slider.setName (name);
        slider.setRange (min, max, 1);
        slider.setValue (value, juce::dontSendNotification);
        slider.setTextValueSuffix (" %");
        slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 24);
        slider.onValueChange = [this] { preview(); };
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override { preview(); }

    void preview()
    {
        if (onChange != nullptr)
            onChange (readDraft());
    }

    Sign readDraft() const
    {
        auto sign = draft;
        sign.colour = colour.getCurrentColour().getARGB();
        if (auto* appearance = std::get_if<TextSign> (&sign.appearance))
            *appearance = { text.getText().trim(), (int) size.getValue() };
        else
        {
            auto& shape = std::get<ShapeSign> (sign.appearance);
            shape.strokePercent = (int) size.getValue();
            if (shape.isClosed())
                shape.heightPercent = (int) geometry.getValue();
            else
                shape.risePercent = (int) geometry.getValue();
            if (arrowhead.isVisible())
                shape.arrowhead = arrowhead.getSelectedId() == 1 ? SignTiming::Endpoint::start : SignTiming::Endpoint::end;
        }
        return sign;
    }

    void confirm()
    {
        if (apply.isEnabled())
            onConfirm (readDraft());
    }

    const Sign draft;
    juce::TextEditor text;
    juce::Label colourLabel { {}, "Colour" };
    juce::ColourSelector colour { juce::ColourSelector::showColourAtTop | juce::ColourSelector::showColourspace, 2, 4 };
    juce::Label sizeLabel, geometryLabel;
    juce::Slider size { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::Slider geometry { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::Label arrowheadLabel { {}, "Arrowhead" };
    juce::ComboBox arrowhead;
    juce::TextButton apply;
    juce::TextButton cancel { "Cancel" };
};
} // namespace

void LanesView::setSigns (const std::vector<Sign>& newSigns)
{
    if (signs == newSigns)
        return;

    finishSignDrag (false);
    ++sheetRevision;
    closeSignEditor();
    signs = newSigns;
    selectedSign.reset();
    repaint();
}

std::optional<LanesView::SignPlacement> LanesView::signPlacement (const Sign& sign, bool selected) const
{
    const auto& range = lanes.getVisibleRange();
    const auto start = sign.timing.startSeconds;
    const auto end = sign.timing.getEnd();
    if (! range || start > range->getSourceDuration() || sign.laneIndex >= laneList.size())
        return std::nullopt;

    const auto lane = laneList[sign.laneIndex]->getBounds();
    if (lane.isEmpty())
        return std::nullopt;

    if (const auto* shape = std::get_if<ShapeSign> (&sign.appearance))
    {
        const auto pointMargin = lane.getHeight() * pointShapeHalfWidthShare / lane.getWidth() * range->getLength();
        const auto margin = sign.timing.endSeconds ? 0.0 : pointMargin;
        if (end < range->getStart() - margin || start > range->getEnd() + margin)
            return std::nullopt;

        return shapePlacement (sign, *shape, *range, lane, selected);
    }

    if (end < range->getStart() || start > range->getEnd())
        return std::nullopt;

    const auto xAt = [&] (double seconds)
    {
        const auto fraction = std::clamp (range->fractionOf (seconds), 0.0, 1.0);
        return lane.getX() + std::min (lane.getWidth() - 1, juce::roundToInt (fraction * lane.getWidth()));
    };
    const auto y = lane.getY() + std::min (lane.getHeight() - 1, juce::roundToInt (sign.heightShare * lane.getHeight()));
    const juce::Point<int> anchor { xAt (start), y };

    const auto& text = std::get<TextSign> (sign.appearance);
    const auto timed = sign.timing.endSeconds.has_value();
    SignPlacement placement;
    placement.anchor = anchor;
    placement.label = signLabelBounds (text, signFont (text, lane.getHeight()), lane, anchor, timed);

    if (! timed)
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
        const juce::Point<int> handle { endX, y };
        // Separate the handles vertically when a short interval puts them at nearly the same x.
        placement.endHandle = placement.startHandle && endX - anchor.x < pointGap + endHandleSize / 2
                                  ? separateEndHandle (handle, lane) : handle;
    }

    return placement;
}

LanesView::SignPlacement LanesView::shapePlacement (const Sign& sign, const ShapeSign& shape, const VisibleRange& range,
                                                   juce::Rectangle<int> lane, bool selected) const
{
    SignPlacement placement;
    const auto area = lane.toFloat();
    const auto height = area.getHeight();
    const auto timed = sign.timing.endSeconds.has_value();
    const auto xAt = [&] (double time)
    {
        // Preserve the projection for long intervals. Saturate only values that could overflow the geometry.
        return area.getX() + std::clamp (range.fractionOf (time) * area.getWidth(), -1e100, 1e100);
    };
    const auto start = xAt (sign.timing.startSeconds);
    const auto pointHalfWidth = height * pointShapeHalfWidthShare;
    const auto left = timed ? start : start - pointHalfWidth;
    const auto right = timed ? xAt (sign.timing.getEnd()) : start + pointHalfWidth;
    const auto width = std::max (0.5, right - left);
    const auto requestedStroke = std::max (1.0f, height * (float) shape.strokePercent / 100.0f);
    const auto stroke = std::min ({ height, requestedStroke, (float) (width * 0.5) });
    const auto arrow = shape.form == ShapeSign::Form::arrow;
    const auto headLength = std::min (width * 0.6, (double) std::max (3.0f * stroke, height * 0.08f));
    const auto headHalfWidth = headLength * 0.5;
    const auto rise = height * (float) shape.risePercent / 100.0f;
    const auto halfHeight = shape.isClosed() ? std::min (height - stroke, height * (float) shape.heightPercent / 100.0f) * 0.5f
                                             : std::abs (rise) * 0.5f;
    // Keep the entire shape in the Lane when its preferred centre is near an edge.
    const auto inset = std::min (height * 0.5f, halfHeight + std::max (stroke * 0.5f, arrow ? (float) headHalfWidth : 0.0f));
    const auto centre = std::clamp (area.getY() + height * (float) sign.heightShare, area.getY() + inset, area.getBottom() - inset);
    const auto bleed = std::max (8.0, headLength + stroke);
    const auto clipLeft = area.getX() - bleed;
    const auto clipRight = area.getRight() + bleed;
    placement.strokeWidth = stroke;

    const auto pathLeft = left + (double) stroke * 0.5;
    const auto pathRight = left + width - (double) stroke * 0.5;
    auto leftY = centre;
    auto rightY = centre;
    if (shape.isClosed())
    {
        if (shape.form == ShapeSign::Form::ellipse)
            addVisibleEllipse (placement.outline, pathLeft, pathRight, clipLeft, clipRight, centre, halfHeight);
        else
        {
            const auto visibleLeft = std::max (pathLeft, clipLeft);
            const auto visibleRight = std::min (pathRight, clipRight);
            if (visibleRight > visibleLeft)
                placement.outline.addRectangle ((float) visibleLeft, centre - halfHeight, (float) (visibleRight - visibleLeft), 2.0f * halfHeight);
        }
    }
    else
    {
        leftY = centre + rise * 0.5f;
        rightY = centre - rise * 0.5f;
        juce::Point<double> from { pathLeft, leftY };
        juce::Point<double> to { pathRight, rightY };

        if (arrow && from != to)
        {
            const auto atStart = shape.arrowhead == SignTiming::Endpoint::start;
            auto& tip = atStart ? from : to;
            if (tip.x >= clipLeft && tip.x <= clipRight)
            {
                const auto towardTip = tip - (atStart ? to : from);
                const auto length = std::hypot (towardTip.x, towardTip.y);
                const auto unit = towardTip / length;
                const auto base = tip - unit * std::min (length * 0.8, headLength);
                const juce::Point<double> side { -unit.y * headHalfWidth, unit.x * headHalfWidth };
                placement.arrowhead.addTriangle (tip.toFloat(), (base + side).toFloat(), (base - side).toFloat());
                tip = base;
            }
        }

        const auto firstX = std::max (from.x, clipLeft);
        const auto lastX = std::min (to.x, clipRight);
        if (lastX > firstX)
        {
            const auto yAt = [&] (double x) { return (float) std::lerp (from.y, to.y, (x - from.x) / (to.x - from.x)); };
            placement.outline.startNewSubPath ((float) firstX, yAt (firstX));
            placement.outline.lineTo ((float) lastX, yAt (lastX));
        }
    }

    const auto handleAt = [&] (double x, float y)
    {
        const auto pixelX = std::clamp (juce::roundToInt (x), lane.getX(), lane.getRight() - 1);
        const auto pixelY = std::clamp (juce::roundToInt (y), lane.getY(), lane.getBottom() - 1);
        return juce::Point<int> { pixelX, pixelY };
    };
    placement.anchor = handleAt (std::clamp (start, (double) area.getX(), (double) area.getRight()), centre);

    if (selected)
    {
        if (! timed && range.contains (sign.timing.startSeconds))
            placement.endHandle = placement.anchor;
        if (timed)
        {
            if (range.contains (sign.timing.startSeconds))
                placement.startHandle = handleAt (left, leftY);
            if (range.contains (sign.timing.getEnd()))
            {
                const auto end = handleAt (right, rightY);
                placement.endHandle = placement.startHandle && pointBounds (*placement.startHandle).intersects (pointBounds (end))
                                          ? separateEndHandle (end, lane) : end;
            }
        }
    }

    return placement;
}

void LanesView::paintSigns (juce::Graphics& g, size_t laneIndex) const
{
    auto& lane = *laneList[laneIndex];

    const auto paintSign = [&] (const Sign& sign, bool selected)
    {
        if (sign.laneIndex != laneIndex)
            return;

        const auto placement = signPlacement (sign, selected);
        if (! placement)
            return;

        const auto origin = lane.getPosition();
        const auto line = placement->intervalLine - origin;
        const auto colour = juce::Colour (sign.colour);
        const auto* text = std::get_if<TextSign> (&sign.appearance);
        if (text != nullptr)
        {
            if (sign.timing.endSeconds)
            {
                g.setColour (juce::Colour (0xff202020));
                g.fillRect (line.expanded (0, 1));
                g.setColour (colour);
                g.fillRect (line);
            }

            drawSignLabel (g, lane, *text, sign.colour, signFont (*text, lane.getHeight()), placement->label - origin, selected);
        }
        else
        {
            const auto toLane = juce::AffineTransform::translation (-origin.toFloat());
            if (selected)
            {
                g.setColour (juce::Colour (0xff202020));
                g.strokePath (placement->outline, juce::PathStrokeType (placement->strokeWidth + 2.0f), toLane);
            }
            g.setColour (colour);
            g.strokePath (placement->outline, juce::PathStrokeType (placement->strokeWidth), toLane);
            g.fillPath (placement->arrowhead, toLane);
        }

        if (placement->startHandle)
            drawDiamond (g, *placement->startHandle - origin);
        if (placement->endHandle)
        {
            const auto end = *placement->endHandle - origin;
            if (sign.timing.endSeconds)
            {
                if (text != nullptr)
                {
                    g.setColour (colour);
                    g.drawVerticalLine (end.x, (float) std::min (end.y, line.getY()), (float) std::max (end.y, line.getBottom()));
                }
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

    for (size_t i = 0; i < signs.size(); ++i)
    {
        if (signDrag && signDrag->index == i)
            paintSign (signDrag->draft, true);
        else
            paintSign (signEdit && signEdit->index == i ? signEdit->draft : signs[i], selectedSign == i);
    }

    if (signEdit && ! signEdit->index.has_value())
        paintSign (signEdit->draft, true);
}

std::optional<LanesView::SignHit> LanesView::signAt (juce::Point<float> position) const
{
    // The last Sign drawn is on top at an overlap.
    for (size_t i = signs.size(); i > 0; --i)
    {
        const auto& sign = signs[i - 1];
        const auto placement = signPlacement (sign, selectedSign == i - 1);
        if (! placement || ! laneList[sign.laneIndex]->getBounds().toFloat().contains (position))
            continue;

        const auto isOver = [&] (const auto& handle) { return handle && pointBounds (*handle).toFloat().contains (position); };
        const auto* shape = std::get_if<ShapeSign> (&sign.appearance);
        const auto overStart = isOver (placement->startHandle);
        const auto overEnd = isOver (placement->endHandle);
        if (overStart && (! overEnd || position.getDistanceSquaredFrom (placement->startHandle->toFloat())
                                          < position.getDistanceSquaredFrom (placement->endHandle->toFloat())))
            return SignHit { i - 1, SignTiming::Endpoint::start };
        if (overEnd)
            return SignHit { i - 1, SignTiming::Endpoint::end };
        if (shape != nullptr)
        {
            if (placement->arrowhead.contains (position)
                || (shape->isClosed() && placement->outline.contains (position)))
                return SignHit { i - 1, std::nullopt };

            const auto hitWidth = placement->strokeWidth + 8.0f;
            if (placement->outline.getBounds().expanded (hitWidth * 0.5f).contains (position))
            {
                juce::Path hitArea;
                juce::PathStrokeType (hitWidth).createStrokedPath (hitArea, placement->outline);
                if (hitArea.contains (position))
                    return SignHit { i - 1, std::nullopt };
            }
        }
        else if (placement->label.toFloat().contains (position)
                 || (sign.timing.endSeconds && placement->intervalLine.expanded (0, 4).toFloat().contains (position)))
            return SignHit { i - 1, std::nullopt };
    }

    return std::nullopt;
}

std::optional<size_t> LanesView::laneAtY (float y) const
{
    for (size_t i = 0; i < laneList.size(); ++i)
        if (y >= (float) laneList[i]->getY() && y < (float) laneList[i]->getBottom())
            return i;

    return std::nullopt;
}

void LanesView::startSignDrag (SignHit hit, juce::Point<float> position)
{
    endDrag();
    closeSignEditor();
    selectSign (hit.index);
    signDrag = SignDrag { hit.index, hit.endpoint, position, signs[hit.index] };
    change ([] (Lanes& shared) { shared.setFollowSuspended (true); });
}

void LanesView::dragSign (juce::Point<float> position)
{
    const auto& range = lanes.getVisibleRange();
    if (! range || getWidth() <= 0)
        return;

    auto& drag = *signDrag;
    const auto& original = signs[drag.index];
    const auto delta = position - drag.startPosition;
    const auto secondsPerPixel = range->getLength() / getWidth();
    const auto movedInTime = ! juce::exactlyEqual (delta.x, 0.0f);
    auto draft = original;
    if (drag.endpoint)
    {
        const auto endpoint = *drag.endpoint;
        auto seconds = original.timing.getTime (endpoint) + delta.x * secondsPerPixel;
        const auto movingStart = endpoint == SignTiming::Endpoint::start;
        const auto otherTime = movingStart ? original.timing.getEnd() : original.timing.startSeconds;

        // At the displayed precision the handles can meet without their underlying times being equal.
        const auto movingTogether = movingStart ? delta.x > 0.0f : delta.x < 0.0f;
        if (movingTogether && range->contains (otherTime) && std::abs (seconds - otherTime) <= secondsPerPixel)
            seconds = otherTime;

        if (movedInTime)
            draft.timing = original.timing.withEndpoint (endpoint, seconds, range->getSourceDuration());
    }
    else
    {
        const auto duration = range->getSourceDuration();
        if (const auto limit = original.timing.latestStart (duration); limit && movedInTime)
        {
            const auto time = std::clamp (original.timing.startSeconds + delta.x * secondsPerPixel, 0.0, *limit);
            draft.timing = original.timing.startingAt (time, duration);
        }

        draft.laneIndex = laneAtY (position.y).value_or (drag.draft.laneIndex);
        if (! juce::exactlyEqual (delta.y, 0.0f) || draft.laneIndex != original.laneIndex)
        {
            const auto& origin = *laneList[original.laneIndex];
            const auto& target = *laneList[draft.laneIndex];
            const auto y = origin.getY() + original.heightShare * origin.getHeight() + delta.y;
            if (target.getHeight() > 0)
                draft.heightShare = std::clamp ((y - target.getY()) / target.getHeight(), 0.0, 1.0);
        }
    }

    const auto previousLane = drag.draft.laneIndex;
    drag.draft = std::move (draft);
    laneList[previousLane]->repaint();
    if (drag.draft.laneIndex != previousLane)
        laneList[drag.draft.laneIndex]->repaint();
}

void LanesView::finishSignDrag (bool commit)
{
    if (! signDrag)
        return;

    auto drag = std::move (*signDrag);
    signDrag.reset();
    const auto changed = commit && drag.draft != signs[drag.index];
    if (changed)
        signs[drag.index] = std::move (drag.draft);

    change ([] (Lanes& shared) { shared.setFollowSuspended (false); });
    if (changed)
        notifySignsChanged();
    else
        repaint();
}

void LanesView::selectSign (std::optional<size_t> index)
{
    if (selectedSign != index)
    {
        selectedSign = index;
        repaint();
    }
}

void LanesView::notifySignsChanged()
{
    ++sheetRevision;
    repaint();
    if (onSignsChanged != nullptr)
        onSignsChanged (signs);
}

void LanesView::showSignMenu (const juce::MouseEvent& event, std::optional<size_t> index)
{
    const auto laneIndex = laneAtY (event.position.y);
    const auto time = lanes.timeAt (fractionAtX (event.position.x));
    if (! laneIndex || ! time)
        return;

    const auto& lane = *laneList[*laneIndex];
    Sign placement;
    placement.laneIndex = *laneIndex;
    placement.timing.startSeconds = *time;
    placement.heightShare = ((double) event.position.y - lane.getY()) / lane.getHeight();

    std::optional<Sign> pastedSign;
    if (copiedSign)
    {
        const auto duration = lanes.getVisibleRange()->getSourceDuration();
        const auto limit = copiedSign->timing.latestStart (duration);
        if (limit && *time <= *limit)
        {
            pastedSign = *copiedSign;
            pastedSign->laneIndex = placement.laneIndex;
            pastedSign->heightShare = placement.heightShare;
            pastedSign->timing = copiedSign->timing.startingAt (*time, duration);
        }
    }

    setFollowing (false);
    selectSign (index);
    enum MenuItem
    {
        editOrCreateText = 1,
        bringToFront,
        sendToBack,
        deleteSign,
        copy,
        pasteHere,
        firstShape
    };
    juce::PopupMenu menu;
    if (index)
    {
        if (const auto* shape = std::get_if<ShapeSign> (&signs[*index].appearance))
            for (const auto& choice : shapeChoices)
                if (choice.form == shape->form)
                    menu.addItem (editOrCreateText, "Edit " + juce::String (choice.name) + " Sign...");
        if (std::holds_alternative<TextSign> (signs[*index].appearance))
            menu.addItem (editOrCreateText, "Edit Text Sign...");
        menu.addSeparator();
        menu.addItem (bringToFront, "Bring to Front", *index + 1 < signs.size());
        menu.addItem (sendToBack, "Send to Back", *index > 0);
        menu.addItem (deleteSign, "Delete");
        menu.addSeparator();
        menu.addItem (copy, "Copy");
    }
    else
    {
        menu.addItem (editOrCreateText, "Text");
        for (size_t i = 0; i < std::size (shapeChoices); ++i)
            menu.addItem (firstShape + (int) i, shapeChoices[i].name);
        menu.addSeparator();
    }
    menu.addItem (pasteHere, "Paste Here", pastedSign.has_value());

    const auto anchor = event.getPosition();
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (juce::Rectangle<int> (1, 1).withPosition (event.getScreenPosition())),
                        [safeThis = juce::Component::SafePointer (this), placement, pastedSign, index, anchor, revision = sheetRevision] (int result) mutable
                        {
                            if (result == 0 || safeThis == nullptr || safeThis->sheetRevision != revision)
                                return;

                            auto& scoreSigns = safeThis->signs;
                            const auto item = index ? scoreSigns.begin() + static_cast<std::ptrdiff_t> (*index) : scoreSigns.end();
                            switch (result)
                            {
                                case editOrCreateText:
                                    safeThis->showSignEditor (index ? *item : placement, index, anchor);
                                    return;
                                case copy:
                                    safeThis->copiedSign = *item;
                                    return;
                                case pasteHere:
                                    scoreSigns.push_back (std::move (*pastedSign));
                                    safeThis->selectedSign = scoreSigns.size() - 1;
                                    break;
                                case bringToFront:
                                    std::rotate (item, item + 1, scoreSigns.end());
                                    safeThis->selectedSign = scoreSigns.size() - 1;
                                    break;
                                case sendToBack:
                                    std::rotate (scoreSigns.begin(), item, item + 1);
                                    safeThis->selectedSign = 0;
                                    break;
                                case deleteSign:
                                    scoreSigns.erase (item);
                                    safeThis->selectedSign.reset();
                                    break;
                                default:
                                    placement.appearance = ShapeSign { shapeChoices[(size_t) (result - firstShape)].form };
                                    safeThis->showSignEditor (std::move (placement), std::nullopt, anchor);
                                    return;
                            }

                            safeThis->notifySignsChanged();
                        });
}

void LanesView::showSignEditor (Sign draft, std::optional<size_t> index, juce::Point<int> anchor)
{
    closeSignEditor();
    const auto id = ++lastSignEditId;
    auto content = std::make_unique<SignEditor> (draft, index.has_value());
    signEdit = SignEdit { std::move (draft), index, id };
    const auto safeThis = juce::Component::SafePointer (this);
    content->onChange = [safeThis, id] (Sign sign)
    {
        if (safeThis == nullptr || ! safeThis->signEdit || safeThis->signEdit->id != id)
            return;

        const auto* text = std::get_if<TextSign> (&sign.appearance);
        const auto textChanged = text != nullptr && std::get<TextSign> (safeThis->signEdit->draft.appearance).text != text->text;
        safeThis->signEdit->draft = std::move (sign);
        if (textChanged)
            safeThis->positionSignEditor();
        safeThis->repaint();
    };
    content->onCancel = [safeThis, id]
    {
        if (safeThis != nullptr)
            safeThis->closeSignEditor (id);
    };
    content->onConfirm = [safeThis, id, index, revision = sheetRevision] (Sign sign)
    {
        if (safeThis == nullptr || ! safeThis->signEdit || safeThis->signEdit->id != id
            || safeThis->sheetRevision != revision)
            return;

        if (index.has_value())
            safeThis->signs[*index] = std::move (sign);
        else
            safeThis->signs.push_back (std::move (sign));

        safeThis->selectedSign = index.value_or (safeThis->signs.size() - 1);
        safeThis->closeSignEditor (id);
        safeThis->notifySignsChanged();
    };

    auto* editor = content.get();
    signEditor = &juce::CallOutBox::launchAsynchronously (std::move (content), juce::Rectangle<int> (1, 1).withPosition (anchor), this);
    positionSignEditor();
    repaint();
    editor->focusText();
}

void LanesView::positionSignEditor()
{
    if (signEditor == nullptr || ! signEdit)
        return;

    const auto& sign = signEdit->draft;
    const auto placement = signPlacement (sign, true);
    if (! placement)
        return;

    auto target = pointBounds (placement->anchor);
    // Reserve room for the label throughout a slider drag, including if it flips across its anchor.
    const auto lane = laneList[sign.laneIndex]->getBounds();
    if (const auto* text = std::get_if<TextSign> (&sign.appearance))
    {
        if (text->text.isNotEmpty())
        {
            auto previewText = *text;
            for (previewText.sizePercent = TextSign::minimumSizePercent; previewText.sizePercent <= TextSign::maximumSizePercent; ++previewText.sizePercent)
            {
                const auto font = signFont (previewText, lane.getHeight());
                target = target.getUnion (signLabelBounds (previewText, font, lane, placement->anchor, sign.timing.endSeconds.has_value()));
            }
        }
    }
    else
    {
        const auto outline = placement->outline.getBounds().expanded (placement->strokeWidth * 0.5f);
        target = target.getUnion (outline.getIntersection (lane.toFloat()).getSmallestIntegerContainer());
    }

    const auto editorBounds = signEditor->getBounds();
    if (editorBounds.reduced (signEditor->getBorderSize()).intersects (target) || ! getLocalBounds().contains (editorBounds))
        signEditor->updatePosition (target, getLocalBounds());
}

void LanesView::closeSignEditor (std::optional<size_t> id)
{
    if (! signEdit || (id.has_value() && signEdit->id != *id))
        return;

    signEdit.reset();
    if (signEditor != nullptr && signEditor->isCurrentlyModal (false))
        signEditor->dismiss();

    signEditor = nullptr;
    repaint();
}
} // namespace diffuscore
