#pragma once

#include "Project.h"

namespace diffuscore
{
/** The open Score's edit history (ADR-0013). Each entry holds the Layout and its Signs together. */
class ScoreHistory
{
public:
    /** Applies a completed edit. An unchanged Score leaves both stacks intact. */
    bool apply (Score& score, const ScoreContent& content);

    bool canUndo() const noexcept { return ! past.empty(); }
    bool canRedo() const noexcept { return ! future.empty(); }
    bool undo (Score& score);
    bool redo (Score& score);

private:
    static bool restore (Score& score, std::vector<ScoreContent>& from, std::vector<ScoreContent>& to);

    std::vector<ScoreContent> past;
    std::vector<ScoreContent> future;
};
} // namespace diffuscore
