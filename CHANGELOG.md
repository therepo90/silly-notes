# Changelog

All notable changes to SillyNotes. Format: [Keep a Changelog](https://keepachangelog.com), newest first.

## 2026-12-18 – feat: SillyNotes, a simple notes app (ADR 0001–0008)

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
