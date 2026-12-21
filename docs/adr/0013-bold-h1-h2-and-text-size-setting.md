# 0013. Bold, H1 and H2 on the toolbar; text size as a setting

- Status: Amended by 0014
- Date: 2026-12-19
- Amends: 0008, 0010

## Context

The owner found the text size box on the toolbar ugly, wanted bold, H1 and H2 there instead, did not want the first
line of a new note to be bold, and found the cursor of a new note too big (it stood in a 22 pt "Title" paragraph).
Text size should be a setting, changed from Settings or from View (bigger / smaller).

## Decision

- New notes start as plain body text; the first line is still the note's title in the list (`NoteText::titleOf`).
- Toolbar: New Note, **B** (Ctrl+B), **H1** (Ctrl+Shift+T), **H2** (Ctrl+Shift+H), lists, attach, Share. B, H1 and H2
  are toggles and show the state under the cursor; H1/H2 on a heading of that level turn it back into body text.
- The text size box and per-selection font sizes are gone (`EditorFormatting::changeFontSize/setFontSize` removed).
  The body text size of notes is a setting (`view/textSize`, 8–24 pt, default 11): View → Bigger / Smaller / Default
  Text Size (Ctrl+] / Ctrl+[ / Ctrl+Shift+0) and File → Settings… (Ctrl+,), which also holds the interface size.
  It is the editor's font (`NoteEditor::setBodyPointSize`), so headings and text with a size of their own keep theirs;
  PDF export uses it too.

## Consequences

Text in older notes with an explicit size (set with the old box) keeps that size.
