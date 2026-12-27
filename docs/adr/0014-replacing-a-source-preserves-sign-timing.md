# Replacing a Source preserves Sign timing

When a Source is replaced, its Scores keep the original elapsed times of their Signs. The replacement may be temporary, and rescaling or trimming the saved times would lose the performer's timing if the original Source were restored. If a replacement is shorter, DiffuScore warns about Signs that extend beyond its end and draws only the parts that fall within the current Source.

In Editor mode, the performer can use **Replace Source…** for a Source that is present, including to restore the original after using a substitute. The replacement is copied into the Project and format differences are reported, as when locating a missing Source (ADR-0011).

The replaced Source's copy stays in `Sources/`, though the project file no longer lists it: it may be the performer's only copy of the original. The cost is disk space for each replacement, which "Save Project As…" copies too.
