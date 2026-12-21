# 0014. Pasting plain text; a Remove Formatting button

- Status: Accepted
- Date: 2026-12-21
- Amends: 0013

## Context

Text pasted from web pages and mail brought its headings, blue links, colours and fonts into the notes. The owner wants
pasted text without formatting, and a button that removes the formatting already in a note.

## Decision

- Ctrl+V and drops insert text only; it takes the look of the place it is pasted into. Pictures, videos and files are
  pasted as before.
- Text copied from a note together with pictures keeps the pictures (they would be lost by cut and paste); its text
  is cleaned. Dragging text within the open note is a move and keeps its look.
- Toolbar: a Remove Formatting button after H2 (Ctrl+\). It works on the selection, or on the whole note when nothing
  is selected, in one undo step. Bold, colours, fonts, links, headings, code and paragraph looks go; lists, ticks,
  tables and pictures are content and stay.

## Consequences

Lists and tables copied without pictures, also from another note, arrive as plain lines. The address behind a link's
text is lost when pasting or cleaning; an address written out as text stays.
