# 0015. Pictures as wide as the note, drawn from the original

- Status: Accepted
- Date: 2026-12-21
- Amends: 0011

## Context

ADR 0011 stored a scaled copy of every picture wider than 560 logical pixels and showed that copy. A pasted 855 px
screenshot of text (684 logical pixels at 125 %) was shrunk to 700 px although the note had room for it: small text
shrunk by a fifth is blurry however well it is scaled.

## Decision

- The editor draws pictures itself (`NotePicture`, a text object handler of the document's layout) from the linked
  original: one picture pixel per screen pixel whenever the note is wide enough, starting on a whole screen pixel.
- Only a picture wider than the note is scaled, smoothly, in memory, to exactly the pixels shown. It follows the window's
  width, the screen's scaling and the note zoom. In a table the limit stays 560 logical pixels.
- No scaled copies are stored any more. The size saved in the note's HTML (at most 560) is only for the PDF, so
  a picture never runs off the page; the PDF gets the original's pixels.
- Video and file cards, and pictures without their file, stay with Qt's own handler.

## Consequences

Notes saved before this become sharp by themselves: they link the original. Their PDFs still use the stored copy.
Pictures wider than the note are still made smaller, so their small text is softer; a wider window or a double-click
(opens the original) shows it. In a narrow window pictures shrink instead of making the note scroll sideways.
