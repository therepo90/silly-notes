# 0009. Fewer menus, a Pinned section, an About with the folders

- Status: Amended by 0016
- Date: 2026-12-18
- Supersedes: 0005 · Amends: 0008

## Context

After using the app (pasting and PDF work) the owner asked to remove "Send to Google Keep", "Copy Note as Text",
"New Window" and the Format and Note menus; pinning should put notes into a "Pinned" section; About should name
RepoGamesStudio (therepo90.github.io) and show where the notes and the logs are, copying a path on click. Font: Segoe
UI (the system font, ADR 0008) stays.

## Decision

- Gone: Google Keep (`KeepShare`, `NoteText::shareText`), Copy Note as Text, New Window (more processes still work:
  start SillyNotes again), the Format and Note menus. Menu bar: File (New Note, New Folder, Export as PDF, Close,
  Quit), Edit, View (Resource Monitor), Help (Open Log Folder, About). "Share" on the toolbar exports a PDF directly.
- Formatting stays on the toolbar (text size, lists, attachment) and on keys (Title Ctrl+Shift+T, Heading
  Ctrl+Shift+H, Body Ctrl+Shift+B, Code Ctrl+Shift+C, table Ctrl+Alt+T, bold/italic/underline); note actions are in
  the tree's menu ("…" or right click): Pin/Unpin, Move to, Export as PDF, Delete, Recover.
- `NoteTree` shows "Pinned" first (pinned notes of every folder, hidden when empty, folds like a folder, no "+"/"…");
  a pinned note is not listed again in its folder.
- `AboutDialog`: icon, version, "by RepoGamesStudio – therepo90.github.io" (opens the browser), the notes and log
  folders as links that copy the path to the clipboard and say "Copied".

## Consequences

Sharing is PDF only. Opening a second window needs a second process.
