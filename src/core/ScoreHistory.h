#pragma once

#include "Project.h"

namespace diffuscore
{
/** The open Score's edit history (ADR-0013). Each entry holds the Layout and its Signs together. */
class ScoreHistory
{
public:
    /** Applies a completed edit. An unchanged Score leaves both stacks intact. */
    bool apply (Score& score, const Layout& layout, const std::vector<Sign>& signs);

    bool canUndo() const noexcept { return ! past.empty(); }
    bool canRedo() const noexcept { return ! future.empty(); }
    bool undo (Score& score);
    bool redo (Score& score);

private:
    struct Content
    {
        Layout layout;
        std::vector<Sign> signs;
    };

    static bool restore (Score& score, std::vector<Content>& from, std::vector<Content>& to);

    std::vector<Content> past;
    std::vector<Content> future;
};
} // namespace diffuscore
