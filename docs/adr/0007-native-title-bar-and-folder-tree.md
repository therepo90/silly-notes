# 0007. Native title bar and a folder tree instead of a note list

- Status: Accepted, Amended by 0008, 0012
- Date: 2026-12-18
- Amends: 0006

## Context

After seeing ADR 0006 in the app the owner asked for it to be much simpler: the system's own title bar (no custom
caption buttons), no "On My Computer" header, no tags section, no "New Folder" button, no note list with date
sections, and fewer formatting buttons (only text style, size, lists, headings were asked for). The left column
should work like the session list of Claude Code: folders that fold open, their notes inside.

## Decision

- `MainWindow` is a plain `QMainWindow` with the native frame (no `UnifiedWindow`, no Mac dots, no menu bar).
  Qlementine stays as the style, Lucide as the icons.
- Left: a search field and `NoteTree`: each folder is a grey header with a chevron (click folds it), its notes
  below (pinned first, then newest), Recently Deleted last and folded. "…" on the hovered or selected row opens its
  menu (also on right click); "+" on a folder header makes a note in it. New Folder is in the context menu of the
  tree (empty space or a folder) and in the "…" menu of the toolbar.
- Right: a toolbar with New Note, "Aa" (Title, Heading, Body, Code, bigger/smaller text), lists (bulleted, numbered,
  checklist), table, attachment, then share (PDF, Google Keep, copy) and "…" (New Folder, New Window, About).
  Bold, italic, underline stay as shortcuts only.
- No tags in the UI and no date sections (`NoteGrouping`, `NoteListModel`, `Sidebar`, `WindowDots` were removed).
  `#hashtags` are still read from the text (`NoteText::hashtags`), but nothing shows them.

## Consequences

The note list's preview (date, first line, picture) is gone with the list; the tree shows titles only. Search filters
the tree. Snap layouts and window buttons are the system's own.
