#pragma once

#include <Source.h>
#include <VisibleRange.h>

#include <juce_gui_basics/juce_gui_basics.h>

namespace diffuscore
{
/** One Lane: a horizontal band showing the Source over the Visible Range, stacked with the others in a LanesView.
    A Lane only draws its display; the LanesView owns the Visible Range, Follow and the Playhead (ADR-0007),
    handles zoom, scroll and clicks over every Lane, and draws the Playhead across all of them. So a Lane
    never receives mouse events itself. */
class Lane : public juce::Component
{
public:
    Lane();

    /** Starts showing this Source, or nothing when nullptr. Must stop any work on the previous Source first,
        so the LanesView can call setSource (nullptr) before that Source is destroyed. */
    virtual void setSource (const Source* source) = 0;

    /** The Visible Range to draw, or none without a Source. */
    virtual void setVisibleRange (const std::optional<VisibleRange>& range) = 0;

    /** Whether the Lane has something to draw for its Source (e.g. once its analysis has finished). */
    virtual bool canDraw() const = 0;

    /** Set by the LanesView: to be called whenever canDraw() changes. */
    std::function<void()> onCanDrawChanged;

protected:
    void canDrawChanged();
};
} // namespace diffuscore
