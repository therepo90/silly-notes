# Architecture decision records

New decisions: copy [template.md](template.md) to `NNNN-kebab-title.md`, add it here. Never rewrite an accepted ADR:
mark it `Superseded by NNNN` / `Amended by NNNN`.

| ADR | Title | Status |
|---|---|---|
| [0001](0001-cpp-and-qt-widgets.md) | C++20 and Qt 6 Widgets, Windows first, macOS later | Accepted |
| [0002](0002-prebuilt-dependencies-in-deps.md) | Prebuilt Qt and source releases in `deps/` | Accepted |
| [0003](0003-sqlite-store-and-several-instances.md) | One SQLite file, several windows and processes | Accepted |
| [0004](0004-own-code-highlighting.md) | Own small highlighter for code blocks | Accepted |
| [0005](0005-google-keep-through-the-clipboard.md) | Google Keep through the clipboard and keep.new | Superseded by 0009 |
| [0006](0006-qlementine-and-lucide.md) | Qlementine style and Lucide icons for a Mac-like look | Amended by 0007 |
| [0007](0007-native-title-bar-and-folder-tree.md) | Native title bar and a folder tree instead of a note list | Amended by 0008, 0012 |
| [0008](0008-menu-bar-system-font-private-data-and-diagnostics.md) | Menu bar, system font, private notes folder, logs and resource monitor | Amended by 0009, 0012, 0013 |
| [0009](0009-fewer-menus-pinned-section-about.md) | Fewer menus, a Pinned section, an About with the folders | Amended by 0016 |
| [0010](0010-interface-size-and-note-zoom.md) | Interface size and note zoom | Amended by 0013 |
| [0011](0011-sharp-pictures-and-text-files-as-notes.md) | Sharp pictures, and text files as notes | Amended by 0015 |
| [0012](0012-notes-folder-recent-view-drag-and-drop.md) | "Notes" folder, a Recent view, dragging notes, no flicker | Amended by 0016 |
| [0013](0013-bold-h1-h2-and-text-size-setting.md) | Bold, H1 and H2 on the toolbar; text size as a setting | Amended by 0014 |
| [0014](0014-plain-text-paste-and-remove-formatting.md) | Pasting plain text; a Remove Formatting button | Accepted |
| [0015](0015-pictures-as-wide-as-the-note.md) | Pictures as wide as the note, drawn from the original | Accepted |
| [0016](0016-pinned-as-a-folder-no-recent.md) | Pinned works like a folder; no Recent | Accepted |
