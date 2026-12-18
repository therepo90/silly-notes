# SillyNotes

A very simple notes app in the spirit of Apple Notes, for Windows (macOS later). C++20, Qt 6, Qlementine, Lucide.

![SillyNotes](docs/media/ui-preview.png)

- Folders and notes in a tree on the left; right-click (or "…" on a row) for the rest; File → New Note / New Folder.
- Titles, headings, lists, checklists, tables, code blocks; paste pictures, videos and files with Ctrl+V.
- Recently Deleted, search, PDF export, send to Google Keep.
- Open it twice, in several windows or processes: they stay in step and never overwrite each other.

Notes live in `~/SillyNotes` (`notes.db` and `attachments/`), readable only by you. Logs:
`%LOCALAPPDATA%\SillyNotes\logs` (Help → Open Log Folder).

## Build and run (Git Bash / zsh)

```bash
scripts/deps.sh     # once: Qt 6.11.3 and Qlementine into deps/
scripts/test.sh     # build (debug) and run the tests
scripts/run.sh      # build (release) and start SillyNotes
```

Requirements: Visual Studio 2026 with C++, CMake ≥ 3.28, Python 3. See [AGENTS.md](AGENTS.md) and
[docs/adr](docs/adr/README.md).

## Licences

Qt (LGPL v3), Qlementine (MIT), Lucide icons (ISC, `assets/icons/LICENSE-lucide.txt`).
