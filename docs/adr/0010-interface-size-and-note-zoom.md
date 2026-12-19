# 0010. Interface size and note zoom

- Status: Accepted, Amended by 0013
- Date: 2026-12-18

## Context

The owner asked for a menu option that makes the whole interface bigger or smaller (all elements and fonts), for
Ctrl+zoom on the note itself, and for the shortcuts to be listed in the menus.

## Decision

- **Interface size** (View → Bigger / Smaller / Actual Interface Size, Ctrl+Alt+= / Ctrl+Alt+- / Ctrl+Alt+0, 80–200 %
  in 10 % steps): `InterfaceZoom` gives the Qlementine style a copy of the base theme with every size multiplied
  (fonts, control heights, spacing, icon sizes, radii, scroll bars). The style re-applies fonts and palette to all
  windows at once, live, no restart. SillyNotes' own sizes follow its `changed` signal: toolbar icons, tree rows and
  buttons (`NoteTree::setScale`), sidebar width. Remembered as `view/interfaceSize`.
  QT_SCALE_FACTOR was rejected: it needs a restart for every step.
- **Note zoom** (View → Zoom Note In / Out / Actual Note Size, Ctrl+= or Ctrl++ / Ctrl+- / Ctrl+0, Ctrl+mouse wheel,
  50–300 %): `NoteEditor::setZoom` lays the document out for a paint device with the screen's DPI times the zoom, so
  every text size (headings and explicit sizes too) and the pictures grow together, and the note's content and its
  PDF stay unchanged. `QTextEdit::zoomIn` was rejected: it changes only text without an explicit size. Remembered as
  `view/noteZoom`.
- Bigger / Smaller Text moved to Ctrl+] / Ctrl+[ (as in Word) to free Ctrl+= and Ctrl+-.
- Shortcuts are shown next to the View and File entries, and Help → Keyboard Shortcuts (Ctrl+/) lists every
  shortcut of the window, read from its actions (`ShortcutsDialog`), including the ones without a menu entry.

## Consequences

The interface size is per user settings, shared by all windows of a process. The note zoom is a view setting, not
saved in notes.
