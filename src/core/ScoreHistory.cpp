#include "ScoreHistory.h"

namespace diffuscore
{
bool ScoreHistory::apply (Score& score, const Layout& layout, const std::vector<Sign>& signs)
{
    if (score.layout == layout && score.signs == signs)
        return false;

    Content edited { layout, signs };
    past.emplace_back (std::move (score.layout), std::move (score.signs));
    score.layout = std::move (edited.layout);
    score.signs = std::move (edited.signs);
    future.clear();
    return true;
}

bool ScoreHistory::undo (Score& score)
{
    return restore (score, past, future);
}

bool ScoreHistory::redo (Score& score)
{
    return restore (score, future, past);
}

bool ScoreHistory::restore (Score& score, std::vector<Content>& from, std::vector<Content>& to)
{
    if (from.empty())
        return false;

    to.emplace_back (std::move (score.layout), std::move (score.signs));
    score.layout = std::move (from.back().layout);
    score.signs = std::move (from.back().signs);
    from.pop_back();
    return true;
}
} // namespace diffuscore
