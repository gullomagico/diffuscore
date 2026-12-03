# Layers are placed within Lanes, arranged under Layout editing

Performers want finer control over the picture of the Source than whole Lanes allow, for example a small Waveform across the top of a full-height Spectrogram. A Lane is therefore a container that draws nothing itself, and every display, the Spectrogram included, is a Layer with its own place and height within its Lane (as shares of the Lane's height, always the full width, since the Lanes share one time axis, ADR-0007), its own colours and opacity. Layers may overlap and are drawn in the Lane's order. All of this is changed directly on the Sheet, but only under Layout editing, a toggle in Editor mode: outside it the Sheet shows no Layout controls, so arranging the picture never gets in the way of reading and writing the Score.

## Considered Options

- **Layers as free rectangles on the Sheet, without Lanes**: the most flexible, but every common change ("make the spectrum part bigger") becomes several precise drags, and minimum sizes and small windows have no natural rule. Lanes keep these coarse changes to one divider drag, and the default Layout works as before.
- **Layout controls always on the Sheet**: quicker to reach, but every click on the Sheet becomes ambiguous between arranging the picture, seeking and (later) placing Signs.

## Consequences

- A Layer scales with its Lane; it has a minimum height while being resized, but shrinks with its Lane when the window is small, as Lanes do.
- A Lane holds each kind of Layer at most once; a new Layer starts at the Lane's full height, drawn on top.
- Under Layout editing, the topmost Layer takes the click where Layers overlap; the Lane's menu lists its Layers in drawing order to reorder and select them. Clicking where no Layer is still seeks.
- Colours belong to each Layer rather than being a Waveform-wide Preference.
