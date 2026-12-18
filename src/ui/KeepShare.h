#pragma once

#include <QString>
#include <QUrl>

class QMimeData;
class QTextDocument;

// "Send to Google Keep" (ADR 0005). Keep has no API for personal Google accounts and no URL that fills a note, so
// SillyNotes puts the note on the clipboard and opens a new Keep note in the browser; the user presses Ctrl+V.
class KeepShare final {
public:
    static QUrl newNoteUrl();
    // Plain text (Keep's note body keeps no formatting); the first line becomes the note's first line.
    static QMimeData* clipboardData(const QTextDocument& document);
    // Copies the note and opens Keep; false when no browser could be opened.
    static bool send(const QTextDocument& document);
};
