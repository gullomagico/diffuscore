# A Project is a self-contained folder

A performer creates, opens and shares a Project: a plain folder holding a copy of each of its Sources, as the original audio file (WAV stays WAV, FLAC stays FLAC), in `Sources/`, and one XML project file, `<Project name>.diffuscore`, with its Scores and their Layouts (and Signs, once they exist), referring to the Sources by relative path. The folder is everything a Score needs, so copying it to another disk or another performer loses nothing, and a Score never depends on an audio file elsewhere that may be moved, renamed or missing on the day of the concert. This refines ADR-0010's "Scores are plain files that can be shared": what is shared is the Project folder, and the Scores live in its project file.

## Considered Options

- **Referencing the audio file where it is, relinking it when missing** (EAnalysis, with "Export project without media"): small Score files and no copy, but a moved file or a shared Score without its audio leaves a Score that can't be read until relinked by hand, a risk DiffuScore shouldn't carry onto a stage.
- **Embedding the audio in a single Score file**: self-contained too, but every save rewrites hundreds of MB, and the file can't be read or diffed as text.
- **Copying the decoded audio**: one format to read, but 32-bit float (ADR-0003) turns a 50 MB FLAC into about 700 MB on disk.
- **A Project that exists only once saved, with its audio left outside until then** (REAPER): the copy would move to the first Save, and "unsaved" would mean two different things. Instead New Project asks for a name and location first and creates the folder; the Source is copied in when added (unless an identical file is there already) and the project file saved at once, so unsaved changes are only ever changes to Scores.
- **A bundle** (a macOS package or a zip with its own extension): one icon to move around, but nothing like it on Linux, and it hides the Sources from the file manager.

## Consequences

- Each Source costs a second copy of the piece on disk. Only one: when the chosen file is already in `Sources/`, or has the same bytes as a file there, listed or not, Add, Locate and Replace Source… use that file under the name it has instead of copying it again. A symbolic link in `Sources/` does not count as an identical file, as the audio it leads to may be outside the Project. Before copying, DiffuScore checks the free space and refuses with a message if the copy won't fit, as it refuses a Source that won't fit in RAM (ADR-0003).
- A Project's name is its folder's name. "Save Project As…" copies the whole folder, Sources included, and carries on in the copy; "Save" rewrites only the project file.
- A Source missing from its Project folder doesn't stop the Project opening: DiffuScore says which one is missing and offers to locate a replacement, copied in unless an identical file is there already, warning if its channels, sample rate or length differ.
- The project file carries a format version. Every version of DiffuScore opens files from earlier versions, using defaults for anything missing, and refuses a file from a newer one rather than open it partly and lose data on the next save.
- A Project holds each Source once and any number of Scores can be built on the same Source, though for now a Project holds one Source and one Score.
