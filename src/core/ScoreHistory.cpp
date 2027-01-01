#include "ScoreHistory.h"

namespace diffuscore
{
bool ScoreHistory::apply (Score& score, const ScoreContent& content)
{
    if (score.content == content)
        return false;

    past.push_back (std::move (score.content));
    score.content = content;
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

bool ScoreHistory::restore (Score& score, std::vector<ScoreContent>& from, std::vector<ScoreContent>& to)
{
    if (from.empty())
        return false;

    to.push_back (std::move (score.content));
    score.content = std::move (from.back());
    from.pop_back();
    return true;
}
} // namespace diffuscore
