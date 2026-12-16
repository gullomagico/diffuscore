# DiffuScore

A desktop application where performers of acousmatic music build personal diffusion scores: visual representations of a fixed stereo (or mono) piece, used to guide its spatialization over a loudspeaker orchestra (acousmonium). During the concert, DiffuScore also plays the piece to the diffusion desk.

## Documents

**Project**:
What a performer creates, opens and shares: a folder holding its own copies of its Sources and the Scores built on them. It is self-contained, so copying the folder shares everything in it. For now a Project holds one Source and one Score.
_Avoid_: Session, document, workspace

**Score**:
What a performer builds in a Project for one piece: its Signs and its Layout. A Score is built on exactly one of its Project's Sources; several Scores can be built on the same Source. Scores are personal, but another performer can open the Project and see them exactly as their author does.
_Avoid_: Project, session, track

**Source**:
The stereo or mono PCM audio a Score is built on. A Project holds each of its Sources once, as a copy of the original audio file made when the Source was added.
_Avoid_: Track, clip, file, audio

**Playlist** _(planned)_:
An ordered selection of a Project's Scores, e.g. the movements of a long work or the programme of a concert.
_Avoid_: Setlist, project

## Scoring

**Sign** _(planned)_:
A visual instruction in the performer's own notation, placed on their Score to guide the diffusion at an instant or over a time span in the Source (see ADR-0012). A Sign belongs to one Lane, is placed at a share of that Lane's height, and stays within the Lane and scales with it (see ADR-0010).
_Avoid_: Mark, marker, symbol, annotation

## Modes

**Editor mode**:
The mode in which the performer builds and changes their Score, typically at home or in rehearsal.
_Avoid_: Edit view, authoring mode

**Performance mode** _(planned)_:
The mode in which the performer reads their Score while the Transport plays it to the diffusion desk during the concert. The Score cannot be changed in this mode.
_Avoid_: Live mode, concert mode, show mode

## Audio

**Channel**:
One signal of a Source: L and R for stereo, or a single Mono channel.
_Avoid_: Track, canal

**Transport**:
Playing the Source to the audio device: Play/Pause, Stop (back to the start), jumping to a point, and the position reached. At the end of the Source, playback stops there; the next Play starts from the beginning.
_Avoid_: Player, deck

## Display

**Sheet**:
The scrolling area under the time ruler on which the Score is read and written: the Lanes as a picture of the Source, and the Signs over them.
_Avoid_: Canvas, paper, page, view

**Lane**:
One horizontal band of the Sheet that holds Layers, or none (a blank band, e.g. for Signs, as long as another Lane holds one), and the Signs placed in it, stacked with the other Lanes under the time ruler as the Layout sets; it draws nothing itself. Every Lane shows the same Visible Range (see ADR-0007). A Lane whose only Layer is the Waveform at full height is called the Waveform Lane, and likewise for the Spectrogram.
_Avoid_: Section, panel, track, row

**Layer**:
One display placed in a Lane: the Waveform, the Waveform of one Channel, or the Spectrogram. Each Layer spans the full width and takes its own share of the Lane's height, at its own place in it, with its own colours and opacity; where Layers overlap, they are drawn in the Lane's order.
_Avoid_: Overlay, display, view

**Layout**:
A Score's arrangement of its picture of the Source: which Lanes there are, their order and heights, each one's Layers with their places, sizes and colours, and the Amplitude scale, Decibel floor and Frequency scale. It belongs to the Score, so the picture under its Signs is the same in rehearsal and in concert, and changes only for that Score (see ADR-0010). A new Score starts from the default Layout, a Preference; by factory default, a Waveform Lane above a Spectrogram Lane.
_Avoid_: Arrangement, preset, view

**Layout editing**:
A toggle in Editor mode under which the performer rearranges the Layout on the Sheet itself; off, the Sheet shows no Layout controls.
_Avoid_: Layout mode, edit layout mode

**Waveform**:
The amplitude of each Channel of a Source over time, as shown in the main window. For stereo, L's magnitude rises above a zero line and R's falls below it, each in its own colour; for mono, the single Channel's signed waveform fills the whole height. How height maps to amplitude is set by the Amplitude scale, with full scale at the edge. A Layer can also show the Waveform of a single Channel of a stereo Source, drawn like mono.
_Avoid_: Oscillogram, envelope, peaks

**Amplitude scale**:
How the Waveform maps amplitude to height: *Linear* (the default), or *Decibel*, where the zero line stands for the Decibel floor and the edge for 0 dBFS, and anything quieter than the floor is drawn as silence. In Decibel, mono shows its Channel's magnitude mirrored above and below the zero line. Part of the Score's Layout.
_Avoid_: dB view, waveform scale, log mode

**Decibel floor**:
The quietest level the Waveform shows when its Amplitude scale is Decibel; part of the Score's Layout, −60 dBFS by default.
_Avoid_: Noise floor, threshold, range

**Spectrogram**:
The levels of a whole Source over time and frequency, as shown in the main window. For stereo, the two Channels' energies are added, so material in antiphase between L and R stays visible. Frequency runs bottom to top from 20 Hz to 20 kHz, spaced as the Frequency scale sets (see ADR-0006).
_Avoid_: Sonogram, waveform

**Frequency scale**:
How the Spectrogram maps frequency to height: *Mel* (the default), roughly linear below 700 Hz and logarithmic above (see ADR-0006), or *Linear*, in proportion to frequency, which gives everything below 1 kHz only the bottom few percent. Part of the Score's Layout.
_Avoid_: Frequency axis mode, log mode, Hz view

**Zoom**:
How much of the Source's duration the Lanes show across their width, from the whole Source down to fine detail. Zoom acts on time only; the frequency axis always shows the full range.
_Avoid_: Magnification, scale

**Visible Range**:
The stretch of the Source, from one time to another, that the Lanes currently show.
_Avoid_: Viewport, window, view, selection

**Follow**:
The Visible Range keeping the Playhead in view while the Transport plays.
_Avoid_: Auto-scroll, lock, chase, track

**Page turn**:
A style of Follow in which the Visible Range jumps one full width forward when the Playhead reaches its right edge, so the Playhead starts again from the left edge.
_Avoid_: Paging, page flip, jump scroll

**Continuous scrolling**:
A style of Follow in which the Playhead stays at a fixed position across the width while the Lanes move under it; near the start and end of the Source the Visible Range stops and the Playhead moves instead.
_Avoid_: Smooth scroll, auto-scroll, chase

**Overview**:
The whole Source in miniature, with the Visible Range marked on it. Drawn from the Spectrogram (the default) or the Waveform, as the performer chooses: one Preference shared by both modes, so the Score looks the same in rehearsal and in concert. Drawn from the Waveform, it follows the Amplitude scale like any Waveform; drawn from the Spectrogram, the Frequency scale. Blank until the analysis it is drawn from is ready.
_Avoid_: Minimap, navigator

**Playhead**:
The line across the Lanes marking the Transport's position in the Source.
_Avoid_: Cursor, marker

## Customisation

**Preferences**:
The performer's choices of how DiffuScore behaves where it is a matter of practice or taste (ADR-0004), such as the Follow style and Playhead position, set separately for each mode; saved across launches and changed in the Preferences window.
_Avoid_: Options, configuration (Audio Settings, the audio device choice, is separate)
