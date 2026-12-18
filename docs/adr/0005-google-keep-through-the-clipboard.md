# 0005. Google Keep through the clipboard and keep.new

- Status: Superseded by 0009 (the owner removed Google Keep)
- Date: 2026-12-18

## Context

The owner wants to send a note to Google Keep easily. The official Keep API is for Google Workspace accounts only
(admin, domain-wide delegation) and does not work with personal Gmail accounts
(developers.google.com/workspace/keep, Workspace Updates 2021-05). Unofficial libraries need the account's master
token, which SillyNotes must not handle. `https://keep.new` opens an empty Keep note, but no URL parameter fills it.

## Decision

"Send to Google Keep" puts the note on the clipboard as plain text (list items keep •, 1., ☐/☑) and opens
`https://keep.new` in the default browser; the status bar tells the user to press Ctrl+V.

## Consequences

One paste by the user; no credentials, no API. Pictures are not carried over.
