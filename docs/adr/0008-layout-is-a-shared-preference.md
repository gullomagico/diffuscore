---
status: superseded by ADR-0010
---

# The Layout is a Preference shared by both modes

Performers arrange the Lanes to suit their practice (ADR-0004, ADR-0007): which Lanes there are, their order and heights, and the Layers each one holds with their places, sizes and colours. This Layout is one Preference shared by Editor mode and Performance mode, like the Amplitude scale, because it shapes what the Score looks like: the performer should read in concert the same picture they built in rehearsal. It can only be changed in Editor mode, so nothing is rearranged by accident on stage.

## Considered Options

- **A Preference per mode**, like Follow: would allow a large Spectrogram while editing and only the Waveform on stage, but the Score would then look different in concert from how it was learned.
- **Part of the Score**, a Layout per piece: plausible, since pieces differ (one dense in spectrum, another in dynamics), but Scores are not saved yet. Most likely to come later as a per-Score override of this Preference, not as a replacement.
- **A Spectrogram Layer per Channel**, alongside the Waveform of one Channel: rejected. The Spectrogram sums the Channels on purpose so material in antiphase stays visible, and a second analysis would double the memory spent on it while the whole Source is already held in RAM (ADR-0003).

## Consequences

- The Layout outlives the Source: a Layout with Layers for L or R shows the Mono Channel in them for a mono Source, and is unchanged for the next stereo one.
- A Layout is never empty: at least one Layer somewhere, so there is always something to read under the Playhead and somewhere to click to seek. A Lane may hold no Layers, leaving a blank band of the Sheet.
- Each analysis runs once per Source, however many Layers show it.
