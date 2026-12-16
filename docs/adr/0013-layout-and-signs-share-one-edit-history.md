# Layout and Signs share one edit history

Each Score has a single undo and redo history for edits to its Layout and Signs. A Sign depends on its Lane, so separate histories could restore an edit to a Sign after its Lane has been removed. Deleting a Lane and its Signs is one edit, and undo restores the Lane and its Signs together.
