#include "TaskWindow.h"

namespace diffuscore
{
TaskWindow::TaskWindow (const juce::String& title, juce::Component* parent, Task taskToRun, FinishedCallback callback)
    : ThreadWithProgressWindow (title, true, true, 10000, {}, parent)
    , task (std::move (taskToRun))
    , onFinished (std::move (callback))
{
}

void TaskWindow::run()
{
    task ([this] (double progressSoFar)
          {
              setProgress (progressSoFar);
              return ! threadShouldExit();
          });
}

void TaskWindow::threadComplete (bool userPressedCancel)
{
    // Last statement: onFinished may delete this window.
    onFinished (userPressedCancel);
}
} // namespace diffuscore
