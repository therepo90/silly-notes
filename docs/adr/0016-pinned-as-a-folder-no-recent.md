# 0016. Pinned works like a folder; no Recent

- Status: Accepted
- Date: 2026-12-23
- Amends: 0009, 0012

## Context

The owner asked to remove "Recent" (ADR 0012), to show a pinned note only in Pinned, to put it into "Notes" when it is
unpinned, and to sort the notes of a folder by their last use (the last edit).

## Decision

- The Recent view is gone. Every note has exactly one row in the tree.
- Pinned works like a folder. `NoteStore::setPinned` takes the note out of its folder, both ways: it belongs to the
  default folder ("Notes") underneath, so unpinning puts it there and deleting its former folder does not touch it.
  `NoteStore::moveNote` unpins, so "Move to" and dragging work from Pinned as from any folder.
- Notes pinned by older versions still name their old folder: no migration, `deleteFolder` moves them to the default
  folder instead of deleting them.
- Every section lists the last edited note first (`modified`); opening, moving and pinning do not count as edits.

## Consequences

The folder a note was in before pinning is not remembered.
