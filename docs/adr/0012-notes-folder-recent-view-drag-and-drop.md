# 0012. "Notes" folder, a Recent view, dragging notes, no flicker

- Status: Amended by 0016
- Date: 2026-12-19
- Amends: 0007, 0008

## Context

The owner asked to name the default folder "Notes" again (ADR 0008 had called it "Recent"), to add "Recent", to make
"Notes" and "Recent" impossible to rename, to drag notes in the left column into another folder, and reported a white
flicker when expanding folders and on other actions.

## Decision

- The default folder (the first one, `NoteStore::defaultFolderId`) is "Notes": schema 3 renames the schema-2
  "Recent" back. `NoteStore` refuses to rename or delete it, and its menu offers neither.
- "Recent" is a view, not a folder: the `NoteTree::kRecentCount` (5) last edited notes of every folder, under
  Pinned. It has no menu, no "+", and takes no drops; its notes stay listed in their folders too. Clicking a note in
  Recent keeps it selected there (the tree prefers the row that was clicked).
- Notes can be dragged in the tree (`QDrag` with the note id) onto a folder (moves it; a pinned note is unpinned, a
  deleted one recovered), onto Pinned (pins it) or onto Recently Deleted (deletes it). The target header is
  highlighted; the tree never moves its own rows: the store changes and the tree is rebuilt.
- Flicker: `QTreeView`'s expand animation drew the rows on the view's white background first; animation is off, the
  view's palette uses the sidebar's grey, and rebuilds happen with updates disabled and keep the scroll position.

## Consequences

A note can appear twice in the tree (Recent and its folder); `visibleNoteIds` counts it once.
