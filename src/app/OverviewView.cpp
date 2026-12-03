#include "OverviewView.h"

#include "SpectrogramImage.h"
#include "WaveformImage.h"

#include <Layout.h>

namespace diffuscore
{
namespace
{
constexpr double minimumMarkWidth = 6.0; // logical pixels, so the mark stays visible and grabbable zoomed far in
} // namespace

OverviewView::OverviewView()
{
    setOpaque (true);
}

void OverviewView::setAnalyses (const Waveform* analysedWaveform, const Spectrogram* analysedSpectrogram)
{
    const auto changesDrawnAnalysis = drawnFrom == OverviewDrawnFrom::waveform ? analysedWaveform != waveform
                                                                               : analysedSpectrogram != spectrogram;
    waveform = analysedWaveform;
    spectrogram = analysedSpectrogram;

    // The other analysis finishing leaves what is drawn, and a press in progress, as they are.
    if (changesDrawnAnalysis)
        redraw();
}

void OverviewView::setDrawnFrom (OverviewDrawnFrom analysis)
{
    if (analysis == drawnFrom)
        return;

    drawnFrom = analysis;
    redraw();
}

void OverviewView::setAmplitudeScale (AmplitudeScale scale, DecibelFloor floor)
{
    if (scale == amplitudeScale && floor == decibelFloor)
        return;

    amplitudeScale = scale;
    decibelFloor = floor;

    if (drawnFrom == OverviewDrawnFrom::waveform)
    {
        image = {};
        repaint();
    }
}

void OverviewView::setFrequencyScale (FrequencyScale scale)
{
    if (scale == frequencyScale)
        return;

    frequencyScale = scale;

    if (drawnFrom == OverviewDrawnFrom::spectrogram)
    {
        image = {};
        repaint();
    }
}

bool OverviewView::hasDrawnAnalysis() const noexcept
{
    return drawnFrom == OverviewDrawnFrom::waveform ? waveform != nullptr : spectrogram != nullptr;
}

void OverviewView::redraw()
{
    // What is drawn changed, or went: a press in progress ends, as the Overview may no longer take presses.
    image = {};
    drag.reset();
    updateMouseCursor();
    repaint();
}

juce::Image OverviewView::renderImage (int width, int height) const
{
    const VisibleRange wholeSource (visibleRange->getSourceDuration(), 0.0, 0.0);

    if (drawnFrom == OverviewDrawnFrom::spectrogram)
        return renderSpectrogramImage (*spectrogram, wholeSource, width, height, frequencyScale);

    // Over the Waveform's background, in the Waveform Layer's default colours: the Overview has no colours of its own.
    const auto colours = getDefaultColours (LayerKind::waveform);
    const ChannelColours channelColours { juce::Colour (colours[0]), juce::Colour (colours[1]) };
    juce::Image waveformImage (juce::Image::ARGB, width, height, false);

    {
        juce::Graphics g (waveformImage); // done drawing once it goes
        g.fillAll (waveformColours::background);
        g.drawImageAt (renderWaveformImage (*waveform, wholeSource, width, height, amplitudeScale, decibelFloor, channelColours), 0, 0);
    }

    return waveformImage;
}

void OverviewView::setVisibleRange (std::optional<VisibleRange> range)
{
    if (range == visibleRange)
        return;

    visibleRange = range;
    repaint();
}

void OverviewView::setPlayhead (std::optional<double> secondsInSource)
{
    if (playheadX (secondsInSource) != playheadX (playhead))
        repaint();

    playhead = secondsInSource;
}

std::optional<int> OverviewView::playheadX (std::optional<double> secondsInSource) const
{
    if (! isActive() || ! secondsInSource.has_value() || visibleRange->getSourceDuration() <= 0.0)
        return std::nullopt;

    return juce::roundToInt (*secondsInSource / visibleRange->getSourceDuration() * getWidth());
}

OverviewMark OverviewView::getMark() const
{
    return markVisibleRange (*visibleRange, getWidth(), minimumMarkWidth);
}

void OverviewView::requestVisibleRange (const VisibleRange& moved)
{
    // The Visible Range comes back through setVisibleRange, which repaints the mark.
    if (onMoveVisibleRange != nullptr)
        onMoveVisibleRange (moved.getStart());
}

void OverviewView::mouseMove (const juce::MouseEvent& event)
{
    const auto overMark = isActive() && getMark().contains (event.position.x);
    setMouseCursor (overMark ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void OverviewView::mouseDown (const juce::MouseEvent& event)
{
    if (! isActive())
        return;

    auto moved = *visibleRange;
    drag.emplace (moved, event.position.x, getWidth(), minimumMarkWidth);
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    requestVisibleRange (moved);
}

void OverviewView::mouseDrag (const juce::MouseEvent& event)
{
    if (! drag.has_value() || ! isActive())
        return;

    auto moved = *visibleRange;
    drag->dragTo (moved, event.position.x);
    requestVisibleRange (moved);
}

void OverviewView::mouseUp (const juce::MouseEvent& event)
{
    drag.reset();
    mouseMove (event);
}

void OverviewView::paint (juce::Graphics& g)
{
    const auto width = (float) getWidth();
    const auto height = (float) getHeight();

    g.fillAll (juce::Colours::black);

    if (isActive() && getHeight() > 1)
    {
        const auto area = getLocalBounds().withTrimmedBottom (1);
        const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        const auto imageWidth = juce::roundToInt ((float) area.getWidth() * scale);
        const auto imageHeight = juce::roundToInt ((float) area.getHeight() * scale);

        if (! image.isValid() || image.getWidth() != imageWidth || image.getHeight() != imageHeight)
            image = renderImage (imageWidth, imageHeight);

        g.drawImage (image, area.toFloat());

        // Outside the Visible Range dimmed, the Visible Range itself outlined.
        const auto mark = getMark();
        const auto markArea = juce::Rectangle<float>::leftTopRightBottom ((float) mark.left, 0.0f, (float) mark.right, (float) area.getHeight());
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRect (area.toFloat().withRight (markArea.getX()));
        g.fillRect (area.toFloat().withLeft (markArea.getRight()));
        g.setColour (juce::Colours::white);
        g.drawRect (markArea, 1.0f);

        if (const auto x = playheadX (playhead))
            g.fillRect (juce::Rectangle<float> ((float) *x - 0.5f, 0.0f, 1.0f, (float) area.getHeight()));
    }

    g.setColour (juce::Colours::grey);
    g.fillRect (0.0f, height - 1.0f, width, 1.0f);
}
} // namespace diffuscore
