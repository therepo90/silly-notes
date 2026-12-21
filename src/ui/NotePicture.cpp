#include "ui/NotePicture.h"

#include "core/AttachmentStore.h"
#include "ui/NoteEditor.h"

#include <QMimeDatabase>
#include <QPainter>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextList>
#include <QTextTable>
#include <QUrl>

#include <algorithm>
#include <cmath>

NotePicture::NotePicture(const NoteEditor& editor, QTextObjectInterface& fallback, QObject* parent)
    : QObject(parent), m_editor(editor), m_fallback(fallback) {}

QImage NotePicture::original(const QTextDocument& document, const QTextFormat& format) {
    const QString url = format.toCharFormat().anchorHref();
    const QString name = AttachmentStore::nameFromUrl(url);
    // Cards link to a video or another file: never try to read those as pictures.
    if (name.isEmpty() || !QMimeDatabase()
                               .mimeTypeForFile(name, QMimeDatabase::MatchExtension)
                               .name()
                               .startsWith(QStringLiteral("image/"))) {
        return {};
    }
    return qvariant_cast<QImage>(document.resource(QTextDocument::ImageResource, QUrl(url)));
}

qreal NotePicture::availableWidth(QTextDocument& document, int position) {
    const qreal textWidth = document.textWidth();
    if (textWidth <= 0) {
        return NoteEditor::kMaxImageWidth; // not laid out for a window yet
    }
    // Called while the note is being laid out: a QTextCursor would ask for the layout again and never return.
    const QTextBlock block = document.findBlock(position);
    const QTextList* list = block.textList();
    const int indents = block.blockFormat().indent() + (list ? list->format().indent() : 0);
    const qreal room = textWidth - 2 * document.documentMargin() - indents * document.indentWidth();
    // A table grows with its content: a big picture must not push the other columns out of the window.
    const qreal limit = qobject_cast<QTextTable*>(document.frameAt(position)) ? std::min<qreal>(room, NoteEditor::kMaxImageWidth) : room;
    return std::max<qreal>(std::floor(limit), 1);
}

QSizeF NotePicture::intrinsicSize(QTextDocument* document, int position, const QTextFormat& format) {
    const QImage picture = original(*document, format);
    if (picture.isNull()) {
        return m_fallback.intrinsicSize(document, position, format);
    }
    const qreal ratio = m_editor.pixelRatio();
    const qreal fit = std::min<qreal>(1, availableWidth(*document, position) * ratio / picture.width());
    // Whole screen pixels, so that drawing needs no further scaling.
    const QSizeF pixels = QSizeF(picture.size()) * fit * m_editor.zoom();
    return QSizeF(std::max(1.0, std::floor(pixels.width() + 1e-6)), std::max(1.0, std::round(pixels.height()))) /
           ratio;
}

void NotePicture::drawObject(QPainter* painter, const QRectF& rect, QTextDocument* document, int position,
                             const QTextFormat& format) {
    const QImage picture = original(*document, format);
    if (picture.isNull()) {
        m_fallback.drawObject(painter, rect, document, position, format);
        return;
    }
    const qreal ratio = painter->device()->devicePixelRatioF();
    const QSize pixels = (rect.size() * ratio).toSize().expandedTo(QSize(1, 1));
    QImage shown = picture;
    if (pixels != picture.size()) {
        QImage& scaled = m_scaled[format.toCharFormat().anchorHref()];
        if (scaled.size() != pixels) {
            scaled = picture.scaled(pixels, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        }
        shown = scaled;
    }
    shown.setDevicePixelRatio(ratio);
    // Start on a whole screen pixel: between two pixels the picture would be blurred or lose lines.
    const QPointF corner = painter->deviceTransform().map(rect.topLeft());
    const QPointF shift = QPointF(corner.toPoint()) - corner;
    painter->drawImage(rect.topLeft() + shift / ratio, shown);
}
