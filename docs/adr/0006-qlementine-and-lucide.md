# 0006. Qlementine style and Lucide icons for a Mac-like look

- Status: Accepted, Amended by 0007
- Date: 2026-12-18

## Context

The first UI (plain Qt Widgets, a menu bar, Unicode symbols as icons) looked like Windows of the 90s; the owner wants
a modern, elegant look like on a Mac. Options compared with screenshots: Qlementine (a QStyle for Widgets, MIT),
Qt Quick with the macOS style (native only on macOS; would mean rewriting the UI), Fluent Widgets (Windows 11 look;
the C++ edition is sold). The owner chose Qlementine + Lucide.

## Decision

- Qlementine 1.6.0 as the application style (light theme, accent `#E5A50A`, Inter font bundled with it,
  `AutoIconColor::TextColor`), installed by `Theme::install` in `main` only; tests keep Qt's default style.
- `MainWindow` is a Qlementine `UnifiedWindow`: the sidebar is its leading widget over the full height, list | editor
  in the central widget, tools in the title bar. No menu bar: the menus are under the "…" button; their shortcuts
  are window actions.
- Windows/Linux get Mac-like round window buttons (`WindowDots`); Qlementine's own caption buttons are hidden.
  macOS keeps its native traffic lights.
- Icons: Lucide 1.94.0 SVGs (ISC), only the used ones, in `assets/icons/` with `LICENSE-lucide.txt`.
- The sidebar rows and the note list are painted by SillyNotes (Qlementine paints item backgrounds from its theme
  and ignores palettes).

## Consequences

Qt Svg is now a dependency. Fonts from the style may have only a pixel size: code that changes font sizes must use
`QFontInfo` when `pointSizeF()` is -1. Snap layouts on Windows 11 work through Qlementine's backend; the Mac dots do
not show the Windows 11 snap flyout.
