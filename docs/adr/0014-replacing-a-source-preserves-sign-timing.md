# Replacing a Source preserves Sign timing

When a Source is replaced, its Scores keep the original elapsed times of their Signs. The replacement may be temporary, and rescaling or trimming the saved times would lose the performer's timing if the original Source were restored. If a replacement is shorter, DiffuScore warns about Signs that extend beyond its end and draws only the parts that fall within the current Source.

In Editor mode, the performer can use **Replace Source…** for a Source that is present, including to restore the original after using a substitute. The replacement is copied into the Project, unless an identical file is already in `Sources/`, and format differences are reported, as when locating a missing Source (ADR-0011).

The replaced Source's copy stays in `Sources/`, though the project file no longer lists it: it may be the performer's only copy of the original. Restoring the original uses that copy again, under its own name, as does choosing any file identical to one in `Sources/` (ADR-0011). The cost is disk space for each different replacement, which "Save Project As…" copies too.
