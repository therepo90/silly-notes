# 0003. One SQLite file, several windows and processes

- Status: Accepted
- Date: 2026-12-18

## Context

The owner runs several windows and several SillyNotes processes at once (on different desktops). No data may be
lost or silently overwritten.

## Decision

- `~/SillyNotes/notes.db` (SQLite, WAL, busy timeout 5 s): tables `folders` and `notes`. A note stores Qt's rich-text
  HTML plus plain text, title, snippet and first picture (for the list and search). `deleted_at` marks Recently
  Deleted. Tags are `#hashtags` read from the text, not stored.
- Attachments: `~/SillyNotes/attachments/<sha256-prefix>.<ext>`, referenced as `attachment:<name>` in the HTML;
  the same file pasted twice is stored once.
- Every window saves ~0.6 s after typing stops with `UPDATE … WHERE revision = <revision it loaded>`. If another
  window or process saved (or deleted) the note meanwhile, nothing is written and the window saves its text as a new
  note "… (conflict copy)". The revision counts content saves only (moving or pinning does not conflict).
- Each process polls `PRAGMA data_version` every second and refreshes when another connection committed; windows
  of one process share one store and refresh on its `changed()` signal. An open note without unsaved edits reloads.
- Code blocks are saved as `<pre>` with a fixed background; Qt does not read `<pre>` back as non-breaking lines, so
  `NoteDocument::setNoteHtml` restores them from that background.

## Consequences

No server, no lock files, no single-instance logic. Two people editing the very same note at the same second get two
notes instead of a merge.
