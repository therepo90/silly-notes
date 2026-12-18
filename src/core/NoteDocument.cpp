#include "core/NoteDocument.h"

#include "core/AttachmentStore.h"

#include <QFont>
#include <QFontDatabase>
#include <QImage>
#include <QTextBlock>
#include <QTextCursor>
#include <QUrl>

NoteDocument::NoteDocument(const AttachmentStore& attachments, QObject* parent)
    : QTextDocument(parent), m_attachments(attachments) {
    setDefaultFont(bodyFont());
    setDocumentMargin(12);
}

QFont NoteDocument::bodyFont() {
    // The system UI font (Segoe UI / San Francisco), in points so the PDF matches the screen.
    QFont font = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    font.setPointSizeF(kBodyPointSize);
    return font;
}

bool NoteDocument::isCodeBlock(const QTextBlock& block) {
    const QTextBlockFormat format = block.blockFormat();
    return format.nonBreakableLines() ||
           (format.hasProperty(QTextFormat::BackgroundBrush) && format.background().color() == kCodeBackground);
}

void NoteDocument::setNoteHtml(const QString& html) {
    setHtml(html);
    QTextCursor cursor(this);
    for (QTextBlock block = begin(); block.isValid(); block = block.next()) {
        if (isCodeBlock(block) && !block.blockFormat().nonBreakableLines()) {
            QTextBlockFormat format = block.blockFormat();
            format.setNonBreakableLines(true);
            cursor.setPosition(block.position());
            cursor.setBlockFormat(format);
        }
    }
}

QVariant NoteDocument::loadResource(int type, const QUrl& url) {
    if (type == QTextDocument::ImageResource) {
        const QString name = AttachmentStore::nameFromUrl(url.toString());
        if (!name.isEmpty()) {
            const QImage image(m_attachments.pathOf(name));
            if (!image.isNull()) {
                addResource(type, url, image); // cached: the file is read once per document
                return image;
            }
        }
    }
    return QTextDocument::loadResource(type, url);
}
