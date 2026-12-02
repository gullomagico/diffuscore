#pragma once

#include <optional>
#include <vector>

namespace diffuscore
{
/** One display a Lane can draw. */
enum class LayerKind
{
    /** The Waveform of every Channel. */
    waveform,
    /** The Waveform of L alone, drawn like mono (the Mono Channel for a mono Source). */
    waveformLeft,
    /** The Waveform of R alone, drawn like mono (the Mono Channel for a mono Source). */
    waveformRight,
    /** The Spectrogram, both Channels added. */
    spectrogram
};

/** One Lane of a Layout: its share of the height, relative to the other Lanes', and its Layers in drawing order:
    the first is drawn first, at the bottom, and each next one over it. */
struct LaneLayout
{
    int heightShare = 1;
    std::vector<LayerKind> layers;

    bool operator== (const LaneLayout&) const = default;
};

/** The performer's arrangement of the Lanes, top to bottom (ADR-0008). Always valid: see make(). */
class Layout
{
public:
    /** A Waveform Lane above a Spectrogram Lane, at 1:3. */
    static const Layout& getDefault();

    /** A Layout of these Lanes, top to bottom, or none if they break a rule of every Layout: at least one Lane;
        in each Lane, a positive height share and at least one Layer, each kind at most once, with the
        Spectrogram (opaque), if there, as the bottom Layer. The same kind may appear in several Lanes. */
    static std::optional<Layout> make (std::vector<LaneLayout> lanesTopToBottom);

    /** The Lanes, top to bottom. */
    const std::vector<LaneLayout>& getLanes() const noexcept { return lanes; }

    /** The height of each Lane, top to bottom, when they share this total height (in pixels, not counting the
        dividers) by their height shares. Adds up to the total height exactly. */
    std::vector<int> getLaneHeights (int totalHeight) const;

    /** This Layout after dragging the divider below the Lane at dividerIndex (top is 0) by this distance, down
        when positive, with the Lanes sharing this total height as in getLaneHeights(). Height moves only between
        the two Lanes beside the divider, and stops where either would be shorter than minimumHeight; the
        other Lanes keep their heights. The heights stay proportions: they scale with the total height. */
    Layout withDividerDragged (int totalHeight, size_t dividerIndex, int distance, int minimumHeight) const;

    bool operator== (const Layout&) const = default;

private:
    explicit Layout (std::vector<LaneLayout> lanesTopToBottom);

    std::vector<LaneLayout> lanes;
};
} // namespace diffuscore
