#pragma once

namespace diffuscore
{
/** How the Spectrogram maps frequency to height, from the bottom to the top of its axis (20 Hz to 20 kHz)
    (a Preference shared by both modes, ADR-0004). Either way, it is drawn from the same mel-spaced rows, so changing it
    needs no new analysis; with Linear, the wide rows high up span a few pixel rows each. */
enum class FrequencyScale
{
    /** Height in proportion to mel: roughly linear below 700 Hz and logarithmic above (ADR-0006). */
    mel,
    /** Height in proportion to frequency. */
    linear
};
} // namespace diffuscore
