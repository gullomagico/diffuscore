#include "RecentProjectsView.h"

#include <algorithm>

namespace diffuscore
{
namespace
{
constexpr int headingHeight = 28;
constexpr int rowTopHeight = 29;
}

class RecentProjectsView::Row final : public juce::Component
{
public:
    Row (RecentProjectsView& owner, juce::File projectFolder) : parent (owner), folder (std::move (projectFolder))
    {
        setWantsKeyboardFocus (true);
        setMouseClickGrabsKeyboardFocus (true);
        setTitle (folder.getFileName() + ", " + folder.getFullPathName());
        setDescription (folder.isDirectory() ? "Open Project" : "Missing Project; Remove from context menu");
    }

    void paint (juce::Graphics& g) override
    {
        const auto text = getLookAndFeel().findColour (juce::Label::textColourId);
        const auto available = folder.isDirectory();
        const auto colour = text.withAlpha (available ? 1.0f : 0.45f);
        auto area = getLocalBounds().reduced (10, 4);

        if (hasKeyboardFocus (false))
        {
            g.setColour (getLookAndFeel().findColour (juce::TextButton::buttonOnColourId).withAlpha (0.25f));
            g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), 4.0f);
        }

        g.setColour (colour);
        g.setFont (juce::FontOptions (16.0f).withStyle ("Bold"));
        auto nameArea = area.removeFromTop (25);

        if (! available)
        {
            auto missing = nameArea.removeFromRight (64);
            g.setFont (12.0f);
            g.drawText ("Missing", missing, juce::Justification::centredRight);
            g.setFont (juce::FontOptions (16.0f).withStyle ("Bold"));
        }

        g.drawFittedText (folder.getFileName(), nameArea, juce::Justification::centredLeft, 1);
        pathLayout (colour, getWidth()).draw (g, area.withTrimmedTop (2).toFloat());
    }

    int preferredHeight (int width) const
    {
        return rowTopHeight + juce::roundToInt (pathLayout (juce::Colours::white, width).getHeight()) + 10;
    }

    void mouseUp (const juce::MouseEvent& event) override
    {
        if (event.mods.isPopupMenu())
            showContextMenu();
        else if (folder.isDirectory() && parent.onOpen)
            parent.onOpen (folder);
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key.getKeyCode() == juce::KeyPress::returnKey)
        {
            if (folder.isDirectory() && parent.onOpen)
                parent.onOpen (folder);

            return true;
        }

        if (key.getKeyCode() == juce::KeyPress::F10Key && key.getModifiers().isShiftDown())
        {
            showContextMenu();
            return true;
        }

        return false;
    }

    bool keyStateChanged (bool isKeyDown) override
    {
        // JUCE sends the context-menu key as a key-state change, without a KeyPress.
       #if JUCE_WINDOWS
        constexpr int menuKey = 0x1005d; // VK_APPS and JUCE's Windows extended-key flag
       #elif JUCE_LINUX
        constexpr int menuKey = 0x10000067; // XK_Menu
       #else
        constexpr int menuKey = 0;
       #endif
        if (isKeyDown && menuKey != 0 && juce::KeyPress::isKeyCurrentlyDown (menuKey))
        {
            showContextMenu();
            return true;
        }

        return false;
    }

    void focusGained (FocusChangeType) override
    {
        parent.showRow (*this);
        repaint();
    }
    void focusLost (FocusChangeType) override { repaint(); }

private:
    juce::TextLayout pathLayout (juce::Colour colour, int width) const
    {
        juce::AttributedString text;
        text.setWordWrap (juce::AttributedString::byChar);
        text.append (folder.getFullPathName(), juce::Font (juce::FontOptions (13.0f)), colour);
        juce::TextLayout layout;
        layout.createLayout (text, static_cast<float> (std::max (1, width - 20)));
        return layout;
    }

    void showContextMenu()
    {
        juce::PopupMenu menu;
        menu.addItem (1, "Remove");
        juce::Component::SafePointer<RecentProjectsView> safeParent (&parent);
        const auto path = folder;
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                            [safeParent, path] (int result)
                            {
                                if (result == 1 && safeParent != nullptr && safeParent->onRemove)
                                    safeParent->onRemove (path);
                            });
    }

    RecentProjectsView& parent;
    juce::File folder;
};

RecentProjectsView::RecentProjectsView()
{
    viewport.setViewedComponent (&list, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
}

RecentProjectsView::~RecentProjectsView()
{
    viewport.setViewedComponent (nullptr, false);
}

void RecentProjectsView::setProjects (const RecentProjects& projects)
{
    rows.clear();
    viewport.setVisible (! projects.paths().isEmpty());

    for (const auto& path : projects.paths())
    {
        auto row = std::make_unique<Row> (*this, juce::File (path));
        list.addAndMakeVisible (*row);
        rows.push_back (std::move (row));
    }

    resized();
    repaint();
}

void RecentProjectsView::resized()
{
    viewport.setBounds (getLocalBounds().withTrimmedTop (headingHeight));
    const auto width = std::max (1, viewport.getMaximumVisibleWidth() - viewport.getScrollBarThickness());
    int height = 0;

    for (auto& row : rows)
    {
        const auto rowHeight = row->preferredHeight (width);
        row->setBounds (0, height, width, rowHeight);
        height += rowHeight;
    }

    list.setSize (width, height);
}

void RecentProjectsView::showRow (const Row& row)
{
    const auto top = row.getY();
    const auto bottom = row.getBottom();
    const auto viewTop = viewport.getViewPositionY();
    const auto viewBottom = viewTop + viewport.getViewHeight();

    if (row.getHeight() >= viewport.getViewHeight() || top < viewTop)
        viewport.setViewPosition (0, top);
    else if (bottom > viewBottom)
        viewport.setViewPosition (0, bottom - viewport.getViewHeight());
}

void RecentProjectsView::paint (juce::Graphics& g)
{
    const auto text = getLookAndFeel().findColour (juce::Label::textColourId);
    g.setColour (text);
    g.setFont (juce::FontOptions (17.0f).withStyle ("Bold"));
    g.drawText ("Recent Projects", getLocalBounds().removeFromTop (headingHeight), juce::Justification::centredLeft);

    if (rows.empty())
    {
        g.setColour (text.withAlpha (0.65f));
        g.setFont (14.0f);
        g.drawText ("No recent Projects", getLocalBounds().withTrimmedTop (headingHeight + 4), juce::Justification::topLeft);
    }
}
} // namespace diffuscore
