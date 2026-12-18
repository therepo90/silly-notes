# 0004. Own small highlighter for code blocks

- Status: Accepted
- Date: 2026-12-18

## Context

"Monospaced" paragraphs should be coloured like code. The library choice would be KDE's KSyntaxHighlighting, but it
has no prebuilt Windows binaries without KDE Craft and needs extra-cmake-modules to build from source.

## Decision

`CodeHighlighter` (a `QSyntaxHighlighter`) colours keywords of common languages, strings, numbers and comments in
code blocks only. Blocks carry no language. The colours are layout formats and are never saved.

## Consequences

Good enough for snippets; no per-language grammar. Switch to KSyntaxHighlighting if a prebuilt package appears or
languages per block are wanted.
