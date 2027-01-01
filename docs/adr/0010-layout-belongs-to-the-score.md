# The Layout belongs to the Score

A Sign is anchored at a time in the Source, in one Lane, at a height given as a share of that Lane's height, so it is drawn over a particular picture of the Source. Each Score therefore owns its Layout, together with the scales that shape the picture (Amplitude scale, Decibel floor, Frequency scale): changing the picture for one piece must not move the picture under the Signs of every other piece. A new Score starts from a copy of the default Layout, a Preference the performer sets from any Score ("use this Layout as default for new Scores") and can reset to the factory default (a Waveform Lane above a Spectrogram Lane); from then on the Score's Layout is changed only for that Score, in Editor mode. Its Lanes and Layers are arranged on its own Sheet, only under Layout editing; its three scales can be changed without Layout editing. Scores are personal but are plain files that can be shared: another performer opening a Score sees it exactly as its author does, Layout included. This supersedes ADR-0008, after the survey in [docs/research/layout-ownership.md](../research/layout-ownership.md) (#51), where every tool that places annotations over a picture saves the arrangement with the document, usually seeded from a user default.

## Considered Options

- **A performer-wide Layout** (ADR-0008): one picture in rehearsal and concert for every piece, but rearranging it for one piece moves, or removes, the Lanes under the Signs of every Score; no surveyed tool that places annotations over a picture does this.
- **A Layout per mode** (already rejected in ADR-0008): a large Spectrogram while editing and only the Waveform on stage, but the Score, and the picture under its Signs, would look different in concert from how it was learned.
- **A per-Score override of a live Preference**: Scores left on the Preference would follow later changes to it, so an old Score would change under its Signs when the performer changes their default, and would look different to every performer who opens it. Its one benefit, opening someone else's Score with one's own Layout, is out of scope, since the Signs would lose the picture they were placed over.
- **A Sign anchored at a share of the whole Sheet's height** (as first planned): any change to the Layout, even within one Score, moves the picture under every Sign. Anchoring to a Lane lets Signs follow their Lane when it is resized or moved.
- **A Sign anchored in the Source's coordinates (time and frequency)**, as in the Acousmographe: exact over the Spectrogram, but meaningless over the Waveform or a blank Lane, and diffusion Signs rarely point at a frequency.
- **Re-applying the default Layout to an existing Score**, as Dorico's "Reset to Saved Defaults": its Lanes would change and its Signs would lose their place. A Score's Layout is changed by hand instead.

## Consequences

- A Sign belongs to exactly one Lane, cannot cross into another and scales with it, as Layers do. A blank Lane is a band for Signs away from the picture.
- Deleting a Lane deletes its Signs, after a confirmation that says how many.
- The Overview, Follow and the Playhead position stay Preferences of the performer: no Sign is placed over them.
- The Layout still changes only in Editor mode, so the Score reads the same in rehearsal and in concert (the reason behind ADR-0008 still holds, per Score).
- A default Layout with Layers for L or R, copied into a Score on a mono Source, shows the Mono Channel in them.
- These consequences of ADR-0008 still hold: a Layout is never empty (at least one Layer somewhere, so there is always something to read under the Playhead and somewhere to click to seek), and each analysis runs once per Source, however many Layers show it.
