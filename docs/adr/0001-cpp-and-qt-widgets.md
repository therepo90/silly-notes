# 0001. C++20 and Qt 6 Widgets, Windows first, macOS later

- Status: Accepted
- Date: 2026-12-18

## Context

SillyNotes is a simple clone of Apple Notes for Windows and, later, macOS. The owner's native apps use C++/Qt and
ready-made libraries (global rules, "Native apps"). Qt already has what a notes app needs: rich-text editing
(`QTextEdit`/`QTextDocument` with lists, checkboxes, tables, images), a PDF writer, SQLite, multimedia, clipboard.

## Decision

C++20, Qt 6.11 Widgets, CMake presets (`windows`: Visual Studio 2026; `macos`: Ninja, not verified yet). No Win32
calls in business code; platform differences live in the libraries (Qt, Qlementine). Layers: `src/core` (no widgets:
store, documents, PDF, attachments), `src/ui` (widgets), `src/app` (composition roots).

## Consequences

The editor is `QTextEdit`, so its HTML is the note format (ADR 0003). Qt Quick was rejected for the editor: its text
editing is weaker for pasting media, checklists and tables.
