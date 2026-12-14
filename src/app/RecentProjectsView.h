#pragma once

#include <RecentProjects.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

namespace diffuscore
{
/** Scrollable, keyboard-accessible entries for the start screen. */
class RecentProjectsView final : public juce::Component
{
public:
    RecentProjectsView();
    ~RecentProjectsView() override;

    std::function<void (const juce::File&)> onOpen;
    std::function<void (const juce::File&)> onRemove;

    void setProjects (const RecentProjects& projects);
    void resized() override;
    void paint (juce::Graphics& g) override;

private:
    class Row;
    void showRow (const Row& row);
    juce::Viewport viewport;
    juce::Component list;
    std::vector<std::unique_ptr<Row>> rows;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RecentProjectsView)
};
} // namespace diffuscore
