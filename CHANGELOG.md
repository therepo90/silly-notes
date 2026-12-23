# Changelog

All notable changes to SillyNotes. Format: [Keep a Changelog](https://keepachangelog.com), newest first.

## 2026-12-23 – feat: Pinned works like a folder, no Recent (ADR 0016)

### Changed

- Pinned works like a folder: a pinned note is shown only there, and unpinning puts it into Notes. "Move to" on a
  pinned note moves it out of Pinned.

### Removed

- Recent. Notes in every folder are sorted by the last edit, the newest first.

### Fixed

- Deleting a note no longer unfolds Recently Deleted: it stays folded or open, as you left it. Other folders you folded
  also stay folded when the list refreshes.
- Deleting a folder no longer deletes notes that were pinned from it.

## 2026-12-21 – d3dc456 fix: sharp pictures drawn from the original (ADR 0015)

### Fixed

- Pasted screenshots are sharp: a picture is shown in its real size whenever the note is wide enough, instead of always
  being shrunk to 560 pixels. Pictures in existing notes become sharp too, without pasting them again.

### Changed

- Pictures wider than the note follow the width of the window (ADR 0015).

## 2026-12-21 – 92ad2af feat: plain text pasting and a Remove Formatting button (ADR 0014)

### Added

- Remove Formatting button on the toolbar (Ctrl+\): makes the selected text, or the whole note when nothing is
  selected, plain again. Lists, checkboxes, tables and pictures stay.

### Changed

- Pasted text comes without its formatting (no headings, links, colours or fonts from web pages and mail).

## 2026-12-19 – 0b6d36a feat: bold/H1/H2 toolbar, text size setting, 30-second autosave (ADR 0013)

### Added

- Bold, H1 and H2 buttons on the toolbar; they light up for the text under the cursor.
- File → Settings (Ctrl+,): text size of notes and interface size.
- Autosave every 30 seconds as well, so even long stretches of typing without a pause are saved.

### Changed

- New notes start as plain text: the first line is no longer bold and the cursor has the normal size.
- Text size is a setting instead of a box on the toolbar: View → Bigger / Smaller / Default Text Size
  (Ctrl+] / Ctrl+[ / Ctrl+Shift+0).

### Removed

- The text size box on the toolbar.

## 2026-12-19 – 2eaa2fe feat: dragging notes, Recent, Notes folder, sharp pictures, text files as notes (ADR 0011, 0012)

### Added

- Text files (.txt, .sh, .md, code, files without an extension) pasted or dropped into a note become new notes of
  their own, titled with the file name, instead of file cards.
- Drag a note in the list onto another folder to move it, onto Pinned to pin it, or onto Recently Deleted.
- Recent: the five notes you edited last, under Pinned.

### Changed

- The default folder is called "Notes" again (it was "Recent"); it cannot be renamed or deleted.

### Fixed

- Pasted pictures and the video and file cards are sharp on scaled screens (they were blurry at 141 %). Very wide
  pictures show a sharp copy; double-click still opens the full original.
- No more white flicker when opening a folder or after changes in the list.

## 2026-12-19 – 5358192 fix: embed the SillyNotes icon in the .exe

### Fixed

- SillyNotes.exe shows the SillyNotes icon in Explorer and on the taskbar (it showed the generic program icon).

## 2026-12-19 – 92f7b89 feat: Pinned, About, interface and note zoom, simpler menus, license (ADR 0009, 0010)

### Added

- Pinned: pinning a note moves it to a "Pinned" section at the top of the list.
- About shows RepoGamesStudio (therepo90.github.io) and where your notes and logs are; click a folder to copy its
  path.
- Interface size: View → Bigger / Smaller / Actual Interface Size (Ctrl+Alt+= / Ctrl+Alt+- / Ctrl+Alt+0) makes every
  control, icon and label bigger or smaller at once; remembered.
- Note zoom: Ctrl + mouse wheel, Ctrl+= / Ctrl+- / Ctrl+0 (also in View) zoom the open note, headings and pictures
  included, without changing the note; remembered.
- Help → Keyboard Shortcuts (Ctrl+/) lists every shortcut.

### Changed

- Bigger / Smaller Text is now Ctrl+] / Ctrl+[ (Ctrl+= and Ctrl+- zoom the note).
- The README is written for a public repository: screenshots, features, shortcuts, where the notes are, building.
- License: all rights reserved – the code is public to read, but using, copying or changing it needs permission from
  RepoGamesStudio.

### Removed

- Send to Google Keep, Copy Note as Text, New Window, and the Format and Note menus (the toolbar, the keys and the
  note's own menu cover them). Share now exports a PDF directly.

## 2026-12-18 – 0b555ea feat: SillyNotes, a simple notes app (ADR 0001–0008)

### Added

- SillyNotes, a simple notes app for Windows (macOS later): folders with notes on the left, the note on the right.
- Notes save themselves while you type; empty new notes disappear when you leave them.
- Recently Deleted: deleted notes can be recovered or removed for good; deleting a folder moves its notes there.
- Text styles (title, heading, body, code), bigger/smaller text, bulleted and numbered lists, checklists (click the
  box), tables, and colours in code blocks.
- Pictures, videos and files are pasted with Ctrl+V (or dropped, or attached); a video shows a frame of itself, a
  double-click opens the attachment.
- Search over all notes.
- Export a note to PDF; send it to Google Keep (it is copied and keep.new opens; press Ctrl+V there).
- Several windows and several SillyNotes processes can be open at once: they follow each other's changes, and when
  two edit the same note at the same time, one version is kept as a "conflict copy" instead of being overwritten.
- The icon: a note sheet with "silly" written across it.
- A modern, simple look (Qlementine style, Lucide icons, the system font) with the system's own title bar
  and menu bar, a folder tree like Claude Code's session list, and a short toolbar: new note, text size, lists,
  attachment, Share.
- The first folder is called "Recent".
- The notes folder (`~/SillyNotes`) is private: only you (and the system) can open it.
- Log files (Help → Open Log Folder), crash reports with a memory dump, and a resource monitor showing memory, CPU,
  threads and handles in the corner (View → Resource Monitor, Ctrl+Shift+M).
