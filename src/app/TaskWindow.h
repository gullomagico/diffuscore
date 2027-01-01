#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace diffuscore
{
/** Runs a task on a background thread, showing a progress bar with a Cancel button: bringing a Source into
    a Project, decoding it, or copying a whole Project. */
class TaskWindow final : public juce::ThreadWithProgressWindow
{
public:
    /** Called with the progress so far (0 to 1); returns false once the performer has pressed Cancel. */
    using ProgressCallback = std::function<bool (double progress)>;

    /** Runs on the background thread, reporting its progress, and stops early once told to. */
    using Task = std::function<void (const ProgressCallback& onProgress)>;

    /** Called on the message thread once the task has returned, telling whether the performer pressed Cancel. The
        callback may delete this window. */
    using FinishedCallback = std::function<void (bool userPressedCancel)>;

    TaskWindow (const juce::String& title, juce::Component* parent, Task task, FinishedCallback onFinished);

private:
    void run() override;
    void threadComplete (bool userPressedCancel) override;

    const Task task;
    const FinishedCallback onFinished;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TaskWindow)
};
} // namespace diffuscore
