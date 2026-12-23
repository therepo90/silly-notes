<p align="center">
  <img src="docs/media/icon.png" width="112" alt="SillyNotes icon">
</p>

<h1 align="center">SillyNotes</h1>

<p align="center">
  A small, private notes app for Windows, in the spirit of Apple Notes.<br>
  Folders and notes on the left, the note on the right – nothing else in the way.
</p>

![SillyNotes with a pinned note, folders and a checklist](docs/media/screenshot.png)

![A note with a checklist and a code block with syntax colours](docs/media/screenshot-code.png)

## Features

- **Folders and notes in one tree** – folders fold open and closed, the note you edited last comes first, pinned
  notes sit on top in *Pinned*, and deleted notes wait in *Recently Deleted* until you recover them or delete them for
  good. Drag a note onto another folder to move it.
- **Simple rich text** – bold, two heading sizes, bulleted and numbered lists, checklists you tick with a click,
  tables, and code blocks with syntax colours. The text size of notes is a setting (*View* or *File → Settings*).
- **Paste anything** – pictures, videos (shown with a frame of the video) and files go into a note with Ctrl+V or by
  dragging them in; double-click to open them. Text files (.txt, .md, scripts, code) become notes of their own.
  Text is pasted without its formatting.
- **Search** across all notes as you type.
- **Share as PDF** – one click on *Share* writes the note to a PDF with its pictures.
- **Saves as you type** – shortly after you stop typing and at least every 30 seconds; no save button. Empty new
  notes disappear when you leave them.
- **Open it twice** – several SillyNotes windows can run at once (also on different virtual desktops). They follow
  each other's changes, and if two of them edit the same note at the same moment, nothing is overwritten: the second
  version is kept as a *conflict copy*.
- **Zoom** – make the note bigger with Ctrl + mouse wheel, or the whole interface with *View → Interface*.
- **Private by default** – notes stay on your computer, in a folder only your Windows account can open.

## Keyboard shortcuts

All of them are also listed in *Help → Keyboard Shortcuts* (Ctrl+/).

| Action | Keys |
|---|---|
| New note / new folder | Ctrl+N / Ctrl+Shift+N |
| Search | Ctrl+F |
| Heading 1 / heading 2 / body / code | Ctrl+Shift+T / Ctrl+Shift+H / Ctrl+Shift+B / Ctrl+Shift+C |
| Text size bigger / smaller / default | Ctrl+] / Ctrl+[ / Ctrl+Shift+0 (also in *File → Settings*, Ctrl+,) |
| Bold / italic / underline | Ctrl+B / Ctrl+I / Ctrl+U |
| Remove formatting (selection or whole note) | Ctrl+\ |
| Bulleted list / numbered list / checklist | Ctrl+Shift+7 / Ctrl+Shift+9 / Ctrl+Shift+L |
| Tick a checklist item | Ctrl+Shift+U (or click the box) |
| Insert a table | Ctrl+Alt+T |
| Attach a file | Ctrl+Shift+A (or paste with Ctrl+V) |
| Pin / unpin note | Ctrl+Shift+P |
| Delete note / recover note | Ctrl+Shift+Backspace (Delete in the list) / Ctrl+Shift+R |
| Export as PDF | Ctrl+Shift+E |
| Zoom the note in / out / reset | Ctrl+= / Ctrl+- / Ctrl+0, or Ctrl + mouse wheel |
| Interface bigger / smaller / reset | Ctrl+Alt+= / Ctrl+Alt+- / Ctrl+Alt+0 |
| Resource monitor | Ctrl+Shift+M |

## Where your notes are

| What | Where |
|---|---|
| Notes and attachments | `%USERPROFILE%\SillyNotes` (`notes.db` and `attachments\`) |
| Log files and crash reports | `%LOCALAPPDATA%\SillyNotes\logs` |

*Help → About* shows both folders; click one to copy its path. The notes folder is made private every time
SillyNotes starts: only your account (and Windows itself) may open it. The logs record what the app does – never
the text of your notes.

## Building from source

SillyNotes is C++20 with Qt 6 Widgets. Windows is the supported platform today; the code is kept portable for macOS.

Requirements:

- Visual Studio 2026 with the *Desktop development with C++* workload
- CMake 3.28 or newer
- Python 3 (only to unpack the Qt archives)
- Git Bash (for the scripts)

```bash
scripts/deps.sh     # once: downloads Qt 6.11.3 and Qlementine into deps/ (checksums verified)
scripts/test.sh     # builds the debug configuration and runs the tests
scripts/run.sh      # builds the release configuration and starts SillyNotes
```

Or with CMake directly:

```bash
cmake --preset windows
cmake --build --preset windows-release
ctest --preset windows-debug
```

The app is `build/windows/Release/SillyNotes.exe`; the build copies the Qt libraries next to it. Useful options:
`--data-dir <folder>` keeps notes somewhere else (handy for trying things out), `--settings <file.ini>` uses a
separate settings file.

## How it is built

| Part | What |
|---|---|
| `src/core` | notes storage (SQLite), note documents, attachments, PDF export, logging – no widgets |
| `src/platform` | the only operating-system code: private folders, crash dumps, resource numbers |
| `src/ui` | the window, the note tree, the editor, dialogs |
| `src/app` | `main.cpp` |

Design decisions are written down as architecture decision records in [docs/adr](docs/adr/README.md); notes for
contributors (and coding agents) are in [AGENTS.md](AGENTS.md), changes in [CHANGELOG.md](CHANGELOG.md).

## Credits

Made by **RepoGamesStudio** – [therepo90.github.io](https://therepo90.github.io).

Built with [Qt](https://www.qt.io) (LGPL v3), [Qlementine](https://github.com/oclero/qlementine) (MIT) for the
modern widget style and [Lucide](https://lucide.dev) icons (ISC, see `assets/icons/LICENSE-lucide.txt`).

## License

Copyright © 2026 RepoGamesStudio. **All rights reserved** – see [LICENSE](LICENSE). The source code is public so it can be
read, but it may not be used, copied, modified or distributed without written permission from RepoGamesStudio
(contact: [therepo90.github.io](https://therepo90.github.io)). The libraries and icons above keep their own licenses.
