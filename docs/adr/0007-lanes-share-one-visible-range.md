# Lanes share one Visible Range

The main window shows the Source as stacked Lanes (the Waveform Lane above the Spectrogram Lane), and every Lane shows the same Visible Range. The Playhead runs across all Lanes, and zooming, scrolling and clicking to seek on any Lane act on that one shared Visible Range. The Visible Range, Zoom, Follow and the Playhead therefore belong to the main window, not to any single Lane; until now they lived in the Spectrogram view.

Lanes are separate so that performers can later arrange them to suit their practice (ADR-0004), for example Waveform only, Spectrogram only, smaller Lanes, or a Waveform Lane per Channel. One time axis keeps all of these readable on stage: a Playhead at the same x in every Lane, and no Lane that can drift away from the others.

## Considered Options

- **The Waveform drawn inside the Spectrogram view**: less restructuring now, but it ties the Waveform to the Spectrogram and makes rearranging the layout later a rewrite.
- **Each Lane with its own Visible Range**: allows side-by-side detail and overview, but two time axes are confusing during a concert, and the Overview already shows the whole Source.

## Consequences

- Zoom becomes available as soon as the first Lane can be drawn (the Waveform, whose analysis is much faster), instead of waiting for the Spectrogram analysis. A Lane still being analysed shows its own progress.
- The deepest Zoom stays fixed by the Spectrogram's resolution, even though the Waveform could go deeper. This is deliberate (#36): 10 s across the display is already a few milliseconds per pixel, finer than any diffusion gesture or cue needs, and going deeper would mean drawing the Spectrogram below its resolution and letting the deepest Zoom depend on which Lanes are shown.
- **Planned:** Lanes that the performer can rearrange and resize; a Waveform Lane per Channel; Layers, where one Lane draws several displays on top of each other (e.g. a Waveform over the Spectrogram). The Layout is a Preference shared by both modes (ADR-0008).
