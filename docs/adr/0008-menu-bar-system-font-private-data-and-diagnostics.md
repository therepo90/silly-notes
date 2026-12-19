# 0008. Menu bar, system font, private notes folder, logs and resource monitor

- Status: Accepted, Amended by 0009, 0012, 0013
- Date: 2026-12-18
- Amends: 0007

## Context

After ADR 0007 the owner asked for: a normal menu bar (File → New Note / New Folder) instead of the "…" button; no
table button and no menu behind the "T" (it should just be the text size); "Share" as a word; a less boring default
font; the notes folder in the user's folder and private. The global rules gained "Logging and resource monitoring"
(log files, crash handler, a resource overlay) and "C++ code" (warnings as errors).

## Decision

- Window: native title bar plus a native menu bar (File, Edit, Format, Note, View, Help). Toolbar: New Note, text size
  (T + a number box), lists (bulleted, numbered, checklist), attach, and a "Share" text button (PDF, Google Keep,
  copy). Headings, code, table, bold/italic/underline are in the Format menu and on keys.
- Font: the system's standard UI font (Segoe UI on Windows, San Francisco on macOS) for the UI and the notes, instead
  of Qlementine's Inter ("boring"). Nunito was tried and rejected as blurry: it has no hinting, and full hinting made
  the letter spacing uneven. The editor's font is set explicitly (`NoteDocument::bodyFont`, 11 pt), otherwise the
  style's pixel-sized UI font would replace it.
- The default folder is called "Recent" (schema 2 renames the old default "Notes"). Notes stay in `~/SillyNotes`. `PrivateFolder::ensure` makes it private at every start: Windows ACL with only the
  user and SYSTEM, protected from inheritance (files inside inherit it); chmod 700 elsewhere. The log folder too.
- Logs: `AppLog`, one file per run `%LOCALAPPDATA%\SillyNotes\logs\sillynotes-<time>-<pid>.log` (the newest 20 kept),
  lines `ISO-time level [tN] category: message`, categories `sillynotes.app|store|files|ui|resources`. Store writes,
  attachments, PDF export and user actions are logged with ids, results and durations, never note text. Debug
  messages are off in release unless `QT_LOGGING_RULES` turns them on. Help → Open Log Folder.
- Crashes: `CrashHandler` (Windows: unhandled exceptions, std::terminate, abort → log line + minidump in
  `logs/dumps/`).
- Resource monitor: `ResourceSampler` (Windows: GetProcessMemoryInfo, GetProcessTimes, handle count, Toolhelp thread
  count; elsewhere uptime only for now) → `ResourceMonitor` (1 s while an overlay shows, else 60 s; a log line every
  60 s and at exit) → `ResourceOverlay` (top-right, below the toolbar, transparent for the mouse). View → Resource
  Monitor, Ctrl+Shift+M, off by default, remembered. "Code" paragraphs moved to Ctrl+Shift+C.
- Platform code lives in `src/platform` (`*.win.cpp` / `*.generic.cpp`), the only place with OS calls.
- `/W4 /WX` for SillyNotes' own code.

## Consequences

Not done from the C++ rules yet: AddressSanitizer runs, `/analyze` and clang-tidy. The macOS sampler and crash dumps
are placeholders (uptime only, log line only).
