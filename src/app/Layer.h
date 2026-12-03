#pragma once

#include "SourceAnalyses.h"

#include <AmplitudeScale.h>
#include <FrequencyScale.h>
#include <Layout.h>
#include <VisibleRange.h>

#include <juce_gui_basics/juce_gui_basics.h>

namespace diffuscore
{
/** One display drawn in a Lane, from one of the shared SourceAnalyses: it never analyses anything itself.
    It keeps what it last drew, so a repaint with the same size, Visible Range and settings costs only a blit. */
class Layer
{
public:
    virtual ~Layer() = default;

    /** Whether the analysis this Layer draws from has finished. */
    virtual bool isReady (const SourceAnalyses& analyses) const = 0;

    /** How far that analysis has got, from 0 to 1. */
    virtual double getProgress (const SourceAnalyses& analyses) const = 0;

    /** Shown on the progress bar while that analysis runs. */
    virtual juce::String describeProgress() const = 0;

    /** Draws this Layer over the Visible Range into the area, in the colours of layout (its own entry in the Layout),
        over whatever is drawn under it, which shows through or not as the kind of Layer says; only once isReady().
        Its opacity is for the Lane to apply. */
    virtual void paint (juce::Graphics& g, juce::Rectangle<int> area, const LayerLayout& layout, const SourceAnalyses& analyses,
                        const VisibleRange& range) = 0;

    /** How the Waveform maps amplitude to height; returns whether this Layer must be drawn again. */
    virtual bool setAmplitudeScale (AmplitudeScale, DecibelFloor) { return false; }

    /** How the Spectrogram maps frequency to height; returns whether this Layer must be drawn again. */
    virtual bool setFrequencyScale (FrequencyScale) { return false; }

    /** Forgets what it last drew: the results it was drawn from have gone. */
    virtual void forgetDrawing() = 0;
};

/** A Layer of this kind. */
std::unique_ptr<Layer> makeLayer (LayerKind kind);

/** The name of a Layer of this kind, as menus show it: "Waveform", "Waveform L", "Waveform R" or "Spectrogram". */
juce::String describeLayer (LayerKind kind);
} // namespace diffuscore
