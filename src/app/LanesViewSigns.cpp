#include "LanesView.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <algorithm>

namespace diffuscore
{
namespace
{
constexpr int textPadding = 5;
constexpr int pointRadius = 5;
constexpr int pointGap = pointRadius + 3;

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
    const auto height = std::min (area.getHeight(), juce::roundToInt (font.getHeight()) + 4);
    const auto spaceToRight = area.getRight() - anchor.x - pointGap;
    const auto spaceToLeft = anchor.x - pointGap - area.getX();
    const auto labelOnLeft = preferredWidth > spaceToRight && spaceToLeft > spaceToRight;
    const auto width = std::clamp (labelOnLeft ? spaceToLeft : spaceToRight, 0, preferredWidth);
    const auto x = labelOnLeft ? anchor.x - pointGap - width : anchor.x + pointGap;
    const auto y = std::clamp (anchor.y - height / 2, area.getY(), area.getBottom() - height);
    return { x, y, width, height };
}

juce::Rectangle<int> pointBounds (juce::Point<int> anchor)
{
    return juce::Rectangle<int> (2 * pointRadius + 3, 2 * pointRadius + 3).withCentre (anchor);
}

void drawTextSign (juce::Graphics& g, Lane& lane, const TextSign& sign, const juce::Font& font,
                   juce::Point<int> anchor, juce::Rectangle<int> label, bool selected)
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

    if (g.clipRegionIntersects (pointBounds (anchor)))
    {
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

    ++sheetRevision;
    closeTextSignEditor();
    textSigns = signs;
    selectedSign.reset();
    repaint();
}

std::optional<LanesView::SignPlacement> LanesView::signPlacement (const TextSign& sign) const
{
    const auto& range = lanes.getVisibleRange();
    if (! range.has_value() || ! range->contains (sign.startSeconds) || sign.laneIndex >= laneList.size())
        return std::nullopt;

    const auto lane = laneList[sign.laneIndex]->getBounds();
    if (lane.isEmpty())
        return std::nullopt;

    const auto font = signFont (sign, lane.getHeight());
    const auto x = lane.getX() + std::min (lane.getWidth() - 1, juce::roundToInt (range->fractionOf (sign.startSeconds) * lane.getWidth()));
    const auto y = lane.getY() + std::min (lane.getHeight() - 1, juce::roundToInt (sign.heightShare * lane.getHeight()));
    const juce::Point<int> anchor { x, y };
    return SignPlacement { anchor, signLabelBounds (sign, font, lane, anchor) };
}

void LanesView::paintTextSigns (juce::Graphics& g, size_t laneIndex) const
{
    auto& lane = *laneList[laneIndex];

    const auto paintSign = [&] (const TextSign& sign, bool selected)
    {
        if (sign.laneIndex != laneIndex)
            return;

        if (const auto placement = signPlacement (sign))
            drawTextSign (g, lane, sign, signFont (sign, lane.getHeight()), placement->anchor - lane.getPosition(),
                          placement->label - lane.getPosition(), selected);
    };

    for (size_t i = 0; i < textSigns.size(); ++i)
    {
        const auto& sign = textSignEdit && textSignEdit->index == i ? textSignEdit->draft : textSigns[i];
        paintSign (sign, selectedSign == i);
    }

    if (textSignEdit && ! textSignEdit->index.has_value())
        paintSign (textSignEdit->draft, true);
}

std::optional<size_t> LanesView::signAt (juce::Point<float> position) const
{
    // The last Sign drawn is on top at an overlap.
    for (size_t i = textSigns.size(); i > 0; --i)
    {
        const auto& sign = textSigns[i - 1];
        const auto placement = signPlacement (sign);
        if (placement && laneList[sign.laneIndex]->getBounds().toFloat().contains (position)
            && (placement->label.toFloat().contains (position) || pointBounds (placement->anchor).toFloat().contains (position)))
            return i - 1;
    }

    return std::nullopt;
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
        draft.startSeconds = *time;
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
