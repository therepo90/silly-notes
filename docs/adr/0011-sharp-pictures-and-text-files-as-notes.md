# 0011. Sharp pictures, and text files as notes

- Status: Amended by 0015
- Date: 2026-12-19

## Context

On the owner's 141 % screen pasted pictures and the video/file cards looked blurry: they were laid out with one
logical pixel per picture pixel, so the screen stretched them 1.41×. The owner also wants text files (.txt, .sh,
files without an extension…) dropped or pasted into SillyNotes to become new notes instead of file cards.

## Decision

- **Pictures** are shown one picture pixel per screen pixel: their logical width is pixels ÷ the screen's
  `devicePixelRatio`. Wider than `NoteEditor::kMaxImageWidth` logical pixels: a smoothly scaled copy with exactly the
  pixels the screen shows is stored and displayed (JPEG for JPEG originals, else PNG), linked to the untouched
  original, which a double-click opens.
- **Cards** (video, file) are drawn at the screen's pixel ratio (`AttachmentCard::video/file(…, pixelRatio)`), with
  the same logical size as before.
- **Text files** (`TextFileImport`): a file is text when its MIME type inherits `text/plain` (txt, sh, md, py, json,
  source code…) or, without a known type (no or unknown extension), when its bytes contain no NUL and decode as text.
  Pictures, video, audio and files over 2 MB stay attachments. Each text file becomes a note in the open note's
  folder, titled with the file name: Markdown as formatted text (its own first heading stays the title), code in a
  code block, other text as paragraphs. UTF-8 (with BOM) first, else the system's 8-bit encoding.

## Consequences

Pictures pasted on one screen and shown on a screen with another scaling are scaled once more (rarely visible).
Notes saved before this keep their old (blurry) sizes until the picture is pasted again. A binary file without an
extension stays an attachment.
