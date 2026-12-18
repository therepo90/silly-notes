#include "core/NoteText.h"

#include "core/AttachmentStore.h"

#include <QRegularExpression>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextFragment>

namespace {

// A tag starts with '#' at the start of the text or after whitespace and runs over letters (any script, so Polish
// "#żółw" works), digits, '_' and '-'. A regex because Qt has no tokenizer for this; "a#b" and "#" alone are no tags.
const QRegularExpression kHashtag(QStringLiteral(R"((?:^|(?<=\s))#([\p{L}\p{N}_-]+))"),
                                  QRegularExpression::UseUnicodePropertiesOption);

QStringList nonEmptyLines(const QString& text, int count) {
    QStringList lines;
    for (const QStringView line : QStringView(text).split(u'\n')) {
        const QString trimmed = line.trimmed().toString();
        if (!trimmed.isEmpty()) {
            lines.append(trimmed);
            if (lines.size() == count) {
                break;
            }
        }
    }
    return lines;
}

} // namespace

QString NoteText::plainTextOf(const QTextDocument& document) {
    QString text = document.toPlainText();
    text.remove(QChar::ObjectReplacementCharacter);
    text.replace(QChar::Nbsp, u' ');
    return text;
}

QString NoteText::titleOf(const QString& plainText) {
    const QStringList lines = nonEmptyLines(plainText, 1);
    return lines.isEmpty() ? QString() : lines.first().left(kMaxTitleLength);
}

QString NoteText::snippetOf(const QString& plainText) {
    const QStringList lines = nonEmptyLines(plainText, 2);
    return lines.size() < 2 ? QString() : lines.at(1).left(kMaxSnippetLength);
}

QStringList NoteText::hashtags(const QString& plainText) {
    QStringList tags;
    auto matches = kHashtag.globalMatch(plainText);
    while (matches.hasNext()) {
        const QString tag = matches.next().captured(1).toLower();
        if (!tags.contains(tag)) {
            tags.append(tag);
        }
    }
    return tags;
}

QString NoteText::firstImage(const QTextDocument& document) {
    for (QTextBlock block = document.begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat format = it.fragment().charFormat();
            if (format.isImageFormat()) {
                const QString name = AttachmentStore::nameFromUrl(format.toImageFormat().name());
                if (!name.isEmpty()) {
                    return name;
                }
            }
        }
    }
    return {};
}

NoteContent NoteText::contentOf(const QTextDocument& document) {
    NoteContent content;
    content.html = document.toHtml();
    content.plainText = plainTextOf(document);
    content.title = titleOf(content.plainText);
    content.snippet = snippetOf(content.plainText);
    content.thumbnail = firstImage(document);
    return content;
}
