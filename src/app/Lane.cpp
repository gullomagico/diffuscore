#include "Lane.h"

namespace diffuscore
{
Lane::Lane()
{
    // The LanesView handles the mouse over every Lane; a Lane's own children (e.g. a progress bar) still catch clicks.
    setInterceptsMouseClicks (false, true);
}

void Lane::canDrawChanged()
{
    if (onCanDrawChanged != nullptr)
        onCanDrawChanged();
}
} // namespace diffuscore
