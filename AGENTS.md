# AGENTS.md – SillyNotes

A very simple clone of Apple Notes for Windows (macOS later) by RepoGamesStudio: folders with notes, a rich-text
editor, Pinned, Recently Deleted, pasting pictures/videos/files with Ctrl+V, checklists, tables, code blocks with
colours, PDF export, several processes on the same notes at once. C++20, Qt 6.11 Widgets, Qlementine style, Lucide
icons, the system font (Segoe UI). Logs, crash dumps and a resource monitor overlay as the global rules require.
Decisions: [docs/adr/](docs/adr/README.md) — read them before changing what they cover.
Repository: https://github.com/therepo90/silly-notes (`main`, public). License: all rights reserved (`LICENSE`) – the
owner rejected MIT; never add an open-source license or license headers that grant rights.

## Working with the owner

- Answer in Polish; everything in the project is English. Commit only when told ("zrób commit"); never push.
- Every commit updates [CHANGELOG.md](CHANGELOG.md) in the same commit; uncommitted work goes under `## Unreleased`.
- **Keep it very simple.** The owner rejected: a custom title bar (wants the system's own), a note list with date
  sections ("Today", "Previous 7 Days"), tags in the sidebar, "On My Computer", a "New Folder" button, a "…" menu
  button instead of a menu bar, a table button, a dropdown behind "T", icon-only "Share", the Inter font ("boring"), Nunito ("blurry"; wants a standard font), "Recent" as the name of the default folder (it is "Notes" again), a "Recent" list (ADR 0016), Google Keep, Copy as Text, New Window, Format and
  Note menus (ADR 0009). The owner confirmed: PDF export and Ctrl+V pasting work. Font: Segoe UI (system).
  Toolbar now: New Note, B, H1, H2, Remove Formatting, lists, attach, "Share" (ADR 0013, 0014); the rest is in the menu bar. Rejected too: a
  text size box on the toolbar, new notes starting in the bold "Title" style (big cursor). Text size is a setting
  (`view/textSize`, View and File → Settings). The left
  column works like Claude Code's session list (ADR 0007). Show a screenshot before larger UI changes.
- The notes are private (`PrivateFolder`, ADR 0008): never loosen the folder's ACL, never log note text.
- The agent does everything itself (downloads, builds, tests); tests never show windows or dialogs on the desktop.
- Commands for the owner are zsh (Git Bash) syntax.

## Build, test, run

Requirements (installed on the owner's machine): Visual Studio 2026 with C++, CMake ≥ 3.28, Python 3 (`py -3`, only
to unpack Qt's .7z). `scripts/deps.sh` fills `deps/` (Qt 6.11.3 msvc2022_64 qtbase+qtsvg+qtmultimedia, Qlementine
1.6.0 source; ADR 0002). Lucide SVGs are committed in `assets/icons/`.

```powershell
$root = 'C:\path\to\silly-notes'   # this repository's folder
$env:Path = [Environment]::GetEnvironmentVariable('Path','Machine') + ';' + [Environment]::GetEnvironmentVariable('Path','User')
cmake -S $root --preset windows
cmake --build "$root\build\windows" --config Debug      # or Release (the app the owner runs)
ctest --test-dir "$root\build\windows" -C Debug --timeout 120
& "$root\build\windows\Release\SillyNotes.exe" --data-dir C:\some\test\folder --settings C:\some\test\a.ini
```

`scripts/*.sh` (bash, for the owner): `deps.sh`, `build.sh`, `test.sh`, `run.sh`. The agent uses the PowerShell lines
above (bash hangs in the agent's shell).

- Real data lives in `~/SillyNotes` (`notes.db`, `attachments/`, private ACL). When running the app yourself, always
  pass `--data-dir` and `--settings` pointing at a scratch folder.
- Logs: `%LOCALAPPDATA%\SillyNotes\logs\sillynotes-<time>-<pid>.log` (Help → Open Log Folder), dumps in
  `logs\dumps\`. Read them first when something went wrong. A killed process (Stop-Process) writes no "stop" line.
- Resource monitor: View → Resource Monitor (Ctrl+Shift+M), settings key `options/resourceMonitor`; put
  `[options]` `resourceMonitor=true` in the scratch `.ini` to start with it shown.
- A Release build fails to link while the owner has `SillyNotes.exe` open: never kill their process; rename the
  running exe to `SillyNotes.old.exe` (a running exe can be renamed), then build.
- `sillynotes-icon-export <out.png|out.ico> [size]` writes the icon (drawn in code by `AppIcon`). Run it **without**
  `QT_QPA_PLATFORM=offscreen`: the offscreen platform has no fonts (the "silly" lettering came out as boxes).
  `assets/sillynotes.ico` (committed, sizes 16–256 as PNGs, `AppIcon::icoData`) is embedded in the exe by
  `src/app/sillynotes.rc`: regenerate it with `sillynotes-icon-export assets/sillynotes.ico` after changing
  `AppIcon`, then rebuild. If Explorer still shows an old icon, its cache is stale: `ie4uinit.exe -show`.
- Screenshots without disturbing the owner: start the app on a scratch `--data-dir`, capture its window with
  `PrintWindow` (after `SetProcessDPIAware()`), close it. Seed sample notes with a small Python `sqlite3` script.

## Architecture

| Layer | Files | What |
|---|---|---|
| core (no widgets) | `src/core` | `AppLog` (log files), `LogCategories`, `ResourceMonitor` + `ResourceSampler` (interface) + `ResourceModels.h`, `NoteStore` (SQLite, revisions, conflict refusal, `PRAGMA data_version` polling; ADR 0003), `NoteModels.h`, `NoteText` (title, snippet, hashtags, share text), `NoteDocument` (`attachment:` images, code blocks restored from their background), `AttachmentStore` (SHA-256 named files), `AttachmentCard` (video/file cards), `VideoThumbnailer` (QMediaPlayer, silent), `CodeHighlighter` (ADR 0004), `PdfExporter` |
| platform | `src/platform` | the only OS calls: `ResourceSampler.win.cpp`, `CrashHandler` (minidumps), `PrivateFolder` (ACL / chmod 700); `*.generic.cpp` elsewhere |
| ui | `src/ui` | `MainWindow` (QMainWindow, native frame and menu bar; tree, toolbar, editor; autosave; conflict copies), `ResourceOverlay`, `NoteTree` (folder headers + notes, "…"/"+" buttons, own painting), `NoteEditor` (paste/drop of images, videos, files; checkbox clicks; Enter after headings), `EditorFormatting`, `AboutDialog` (studio, folders, click copies the path), `Theme` (installs Qlementine), `Icons` (Lucide by name), `AppIcon` |
| app | `src/app` | `main.cpp` (log first, crash handler, private folders, monitor; `--data-dir`, `--settings`), `IconExport.main.cpp` |

Conventions (as Clipforge): Qt naming, one class per file, types in `*Models.h`, `enum class`, results not exceptions.
Tests: Qt Test next to the code (`X.test.cpp`, `MainWindow.integration.test.cpp`), offscreen, temp folders,
`settingsFile` option. A second `NoteStore` on the same file stands for a second process.

## Gotchas found

- Qt writes "Monospaced" paragraphs as `<pre>` but reads `<pre>` back without non-breaking lines: code blocks are
  recognised by their background colour (`NoteDocument::kCodeBackground`) and restored in `setNoteHtml`.
- A null `QString` binds as SQL NULL: `NoteStore` binds `text(...)` (empty, not null).
- Qlementine gives fonts a pixel size (`pointSizeF()` is -1) and paints item-view rows from its theme, ignoring
  palettes: SillyNotes paints the tree rows and panel backgrounds itself.
- `QTreeView::drawRow` does not get the selection in its option: ask `selectionModel()->isSelected(index)`.
- download.qt.io redirects to mirrors that may be unreachable (ftp.icm.edu.pl timed out): `deps.sh` tries mirrors and
  checks the SHA1 from download.qt.io. Use `curl --ca-native` (HTTPS is intercepted).
- The owner's windows may be on another virtual desktop: full-screen screenshots do not show them.
- Before handing over, build **every target in both configurations** (`scripts/run.sh` builds all of Release, tests
  included): with `/WX`, code that is fine in Debug can fail in Release (debug-CRT macros vanish and leave unused
  variables – `NoErrorDialogs.cpp` once broke `run.sh` this way).
- A `QSplitter` turns every child widget into a pane: overlays belong to the window, not to the splitter.
- `QTextEdit` passes its widget font to the document: the editor sets `NoteDocument::bodyFont()` explicitly.
- Qt's `QFileInfo::permission(ReadOther)` does not reflect a protected Windows ACL: `PrivateFolderTest` checks SIDs
  (`PrivateFolder::grantedSids`).
- Ctrl+Shift+M is the resource monitor (global rules); "Code" paragraphs use Ctrl+Shift+C. Ctrl+= / Ctrl+- / Ctrl+0 zoom
  the note, Ctrl+Alt+= / - / 0 the interface, Ctrl+] / Ctrl+[ change the text size (ADR 0010). Every new action with a
  shortcut is added to the window (`make` in `buildActions`), so Help → Keyboard Shortcuts lists it by itself.
- Note zoom works by giving the document layout a paint device with a higher DPI (`NoteEditor::setZoom`); never zoom
  by changing fonts in the document (that would change the note and its PDF).
- Interface size: a scaled copy of the Qlementine theme (`InterfaceZoom`); sizes SillyNotes sets itself must follow
  `InterfaceZoom::changed` (see `MainWindow::applyInterfaceScale`).
- Saving: `MainWindowOptions::autosaveDelayMs` (600 ms after typing pauses) plus `periodicSaveMs` (30 s, owner's
  request) while there are unsaved edits; also on switching notes and closing the window.
- Tree (ADR 0012, 0016): the default folder "Notes" can never be renamed or deleted (store and menu). Pinned works like
  a folder: a pinned note is only there, unpinning puts it into "Notes", moving it unpins it. Last edited first.
  Refreshing the tree must not unfold sections (`rebuild` turns auto-scroll off while it restores the selection). Notes are dragged with the `NoteTree::kNoteMimeType` payload; drops go through
  `MainWindow::dropNote`, the tree never moves its own rows. Keep `setAnimated(false)` and the grey palette: the expand
  animation and white bases were the "white flicker" the owner reported.
- Anything SillyNotes draws or inserts as a picture must respect the screen's `devicePixelRatio` (ADR 0011): the owner
  has 141 % scaling, and 1:1 logical pixels looked blurry. Pictures: logical size = pixels ÷ ratio; cards are drawn at
  the ratio. Pictures are drawn by `NotePicture` from the linked original, 1:1 when they fit the note (ADR 0015); never
  store or show shrunken copies. Text files pasted/dropped become notes (`TextFileImport`), not cards.

- Code called while the document is laid out (`NotePicture::intrinsicSize`) must not use `QTextCursor::setPosition`: it
  asks for the layout again (endless recursion, crash). Use `findBlock` / `frameAt`.
- Text is pasted plain (ADR 0014, `NoteEditor::insertAsPlainText`). A block's char format can hold a table cell's data
  (spans): `EditorFormatting::clearFormatting` leaves it alone when it has an object index.

## State (2026-12-18)

Pushed to `origin/main`: `0b555ea` (ADR 0001–0008) and the commit with ADR 0009 (fewer menus, Pinned, About), ADR
0010 (interface size, note zoom), the public README and the license. Built (Debug + Release, `/WX`) and tested: 13 test executables pass in both
configurations. Not verified by hand in the real app yet:
pasting with Ctrl+V, Recently Deleted, PDF export and two processes at once (covered by tests only); macOS build.
Known look issue: checklist boxes are Qt's plain squares, not round Notes-style circles. Not done from the global C++
rules: ASan runs, `/analyze`, clang-tidy; macOS resource sampler and crash dumps are placeholders.
