#include "core/TextFileImport.h"

#include "core/LogCategories.h"
#include "core/NoteDocument.h"
#include "core/NoteText.h"

#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QMimeDatabase>
#include <QStringDecoder>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

namespace {

bool isMedia(const QMimeType& mime) {
    const QString name = mime.name();
    return name.startsWith(QStringLiteral("image/")) || name.startsWith(QStringLiteral("video/")) ||
           name.startsWith(QStringLiteral("audio/"));
}

std::optional<QByteArray> readSmallFile(const QString& path) {
    QFile file(path);
    if (file.size() > TextFileImport::kMaxBytes || !file.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    return file.readAll();
}

QTextCharFormat titleFormat() {
    QTextCharFormat format;
    format.setFontPointSize(NoteDocument::kTitlePointSize);
    format.setFontWeight(QFont::Bold);
    return format;
}

// The file name as the note's title, in the same style as the editor's "Title".
void insertTitle(QTextCursor& cursor, const QString& title) {
    QTextBlockFormat heading;
    heading.setHeadingLevel(1);
    cursor.setBlockFormat(heading);
    cursor.setBlockCharFormat(titleFormat());
    cursor.insertText(title, titleFormat());
}

} // namespace

bool TextFileImport::looksLikeText(const QByteArray& bytes) {
    if (bytes.contains('\0')) {
        return false;
    }
    QStringDecoder utf8(QStringDecoder::Utf8);
    const QString text = utf8.decode(bytes);
    if (!utf8.hasError()) {
        return true;
    }
    // Not UTF-8: an 8-bit text has letters and whitespace, not control characters.
    for (const char c : bytes) {
        const auto byte = static_cast<unsigned char>(c);
        if (byte < 0x20 && byte != '\n' && byte != '\r' && byte != '\t' && byte != '\f') {
            return false;
        }
    }
    return true;
}

bool TextFileImport::isTextFile(const QString& path) {
    const QFileInfo info(path);
    if (!info.isFile() || info.size() > kMaxBytes) {
        return false;
    }
    const QMimeType mime = QMimeDatabase().mimeTypeForFile(path);
    if (isMedia(mime)) {
        return false;
    }
    if (mime.inherits(QStringLiteral("text/plain"))) {
        return true;
    }
    // No (known) type: "a file without an extension is a note too", when its content is text.
    const std::optional<QByteArray> bytes = readSmallFile(path);
    return bytes && !bytes->isEmpty() && looksLikeText(*bytes);
}

TextFileImport::Kind TextFileImport::kindOf(const QString& path) {
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix == QStringLiteral("md") || suffix == QStringLiteral("markdown")) {
        return Kind::Markdown;
    }
    const QString mime = QMimeDatabase().mimeTypeForFile(path).name();
    if (suffix.isEmpty() || mime == QStringLiteral("text/plain") || mime == QStringLiteral("text/csv") ||
        suffix == QStringLiteral("txt") || suffix == QStringLiteral("log")) {
        return Kind::Plain;
    }
    return Kind::Code;
}

QString TextFileImport::decode(const QByteArray& bytes) {
    QStringDecoder utf8(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless | QStringDecoder::Flag::ConvertInitialBom);
    QString text = utf8.decode(bytes);
    if (utf8.hasError()) {
        QStringDecoder system(QStringDecoder::System);
        text = system.decode(bytes);
    }
    if (text.startsWith(QChar(0xFEFF))) {
        text.remove(0, 1);
    }
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.replace(u'\r', u'\n');
    return text;
}

std::optional<NoteContent> TextFileImport::noteFromFile(const QString& path) {
    const std::optional<QByteArray> bytes = readSmallFile(path);
    if (!bytes || !looksLikeText(*bytes)) {
        qCWarning(lcFiles).noquote() << "not imported as a note (unreadable or not text):" << QFileInfo(path).fileName();
        return std::nullopt;
    }
    QString text = decode(*bytes);
    while (text.endsWith(u'\n')) {
        text.chop(1);
    }
    const QString title = QFileInfo(path).fileName();

    QTextDocument document;
    document.setDefaultFont(NoteDocument::bodyFont());
    QTextCursor cursor(&document);
    switch (kindOf(path)) {
    case Kind::Markdown: {
        document.setMarkdown(text);
        // Keep the file's own first heading as the title; otherwise put the file name on top.
        if (document.firstBlock().blockFormat().headingLevel() == 0) {
            cursor.movePosition(QTextCursor::Start);
            cursor.insertBlock();
            cursor.movePosition(QTextCursor::Start);
            insertTitle(cursor, title);
        }
        break;
    }
    case Kind::Code: {
        insertTitle(cursor, title);
        QTextBlockFormat code;
        code.setNonBreakableLines(true);
        code.setBackground(NoteDocument::kCodeBackground);
        QTextCharFormat mono;
        mono.setFontFamilies(QFontDatabase::systemFont(QFontDatabase::FixedFont).families());
        mono.setFontFixedPitch(true);
        mono.setFontPointSize(NoteDocument::kCodePointSize);
        cursor.insertBlock(code, mono);
        cursor.insertText(text, mono);
        break;
    }
    case Kind::Plain: {
        insertTitle(cursor, title);
        cursor.insertBlock(QTextBlockFormat(), QTextCharFormat());
        cursor.insertText(text, QTextCharFormat());
        break;
    }
    }
    qCInfo(lcFiles).noquote() << "text file imported as a note:" << bytes->size() << "bytes";
    return NoteText::contentOf(document);
}
