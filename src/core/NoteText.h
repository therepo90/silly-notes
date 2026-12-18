#pragma once

#include "core/NoteModels.h"

#include <QString>
#include <QStringList>

class QTextDocument;

// What a note's document says about itself: title, preview line, tags, first picture, shareable text.
class NoteText final {
public:
    static constexpr int kMaxTitleLength = 120;
    static constexpr int kMaxSnippetLength = 160;

    // HTML plus everything the list and search need, derived from the document.
    static NoteContent contentOf(const QTextDocument& document);
    // The note's text without the object placeholders images leave in it.
    static QString plainTextOf(const QTextDocument& document);
    // First non-empty line; empty for an empty note (the list then shows "New Note").
    static QString titleOf(const QString& plainText);
    // The non-empty line after the title.
    static QString snippetOf(const QString& plainText);
    // `#tags` in the text, lower case, without '#', each once, in order of appearance.
    static QStringList hashtags(const QString& plainText);
    // Attachment name of the first picture in the document, empty when there is none.
    static QString firstImage(const QTextDocument& document);
    // Plain text for other apps (Google Keep, the clipboard): list items keep "•", "1." and "☐"/"☑" markers.
    static QString shareText(const QTextDocument& document);
};
