#include "ui/NoteEditor.h"

#include "core/AttachmentCard.h"
#include "core/AttachmentStore.h"
#include "core/CodeHighlighter.h"
#include "core/NoteDocument.h"
#include "core/TextFileImport.h"
#include "core/VideoThumbnailer.h"
#include "ui/EditorFormatting.h"

#include <QAbstractTextDocumentLayout>
#include <QBuffer>
#include <QContextMenuEvent>
#include <QDesktopServices>
#include <QFileInfo>
#include <QImageReader>
#include <QMenu>
#include <QMimeData>
#include <QMimeDatabase>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextDocumentFragment>
#include <QTextTable>
#include <QUrl>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace {

QByteArray pngBytes(const QImage& image) {
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

QByteArray encoded(const QImage& image, const char* format) {
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, format, 92);
    return bytes;
}

enum class FileKind { Image, Video, Text, Other };

FileKind kindOf(const QString& path) {
    if (TextFileImport::isTextFile(path)) {
        return FileKind::Text; // becomes a note of its own (MainWindow), not an attachment
    }
    const QString mime = QMimeDatabase().mimeTypeForFile(path).name();
    if (mime.startsWith(QStringLiteral("video/"))) {
        return FileKind::Video;
    }
    // Only pictures Qt can show inline count as images; others (e.g. HEIC without a plugin) become file cards.
    if (mime.startsWith(QStringLiteral("image/")) && QImageReader(path).canRead()) {
        return FileKind::Image;
    }
    return FileKind::Other;
}

} // namespace

NoteEditor::NoteEditor(const AttachmentStore& attachments, const MainWindowOptions& options, QWidget* parent)
    : QTextEdit(parent), m_attachments(attachments), m_options(options) {
    m_document = new NoteDocument(attachments, this);
    setDocument(m_document);
    m_highlighter = new CodeHighlighter(m_document);
    // QTextEdit hands its own font to the document; set it explicitly so the style's (pixel-sized) UI font does not
    // replace the notes' body font, which the PDF uses too.
    setFont(NoteDocument::bodyFont());
    setAcceptRichText(true);
    setTabChangesFocus(false);
    setFrameShape(QFrame::NoFrame);
    connect(this, &QTextEdit::textChanged, this, [this] {
        if (!m_loading) {
            emit edited();
        }
    });
}

void NoteEditor::setZoom(double zoom) {
    const double next = std::clamp(std::round(zoom / kZoomStep) * kZoomStep, kMinZoom, kMaxZoom);
    if (std::abs(next - m_zoom) < 1e-6) {
        return;
    }
    m_zoom = next;
    // The layout turns points into pixels with its paint device's DPI: a device with the screen's DPI times the zoom
    // makes every font size (headings and explicit sizes too) and picture grow by the same factor, while the
    // document's content stays as it is.
    const QPaintDevice* screen = viewport();
    m_zoomDevice = QImage(1, 1, QImage::Format_ARGB32_Premultiplied);
    m_zoomDevice.setDotsPerMeterX(qRound(screen->logicalDpiX() * m_zoom / 0.0254));
    m_zoomDevice.setDotsPerMeterY(qRound(screen->logicalDpiY() * m_zoom / 0.0254));
    m_document->documentLayout()->setPaintDevice(std::abs(m_zoom - 1.0) < 1e-6 ? nullptr : &m_zoomDevice);
    m_document->markContentsDirty(0, m_document->characterCount());
    viewport()->update();
    emit zoomChanged(m_zoom);
}

void NoteEditor::setBodyPointSize(qreal points) {
    QFont font = NoteDocument::bodyFont();
    font.setPointSizeF(points);
    setFont(font); // QTextEdit passes its font to the document as the default font
}

void NoteEditor::wheelEvent(QWheelEvent* event) {
    if (event->modifiers() & Qt::ControlModifier) {
        const int steps = event->angleDelta().y() / QWheelEvent::DefaultDeltasPerStep;
        if (steps != 0) {
            setZoom(m_zoom + steps * kZoomStep);
        }
        event->accept();
        return;
    }
    QTextEdit::wheelEvent(event);
}

void NoteEditor::loadHtml(const QString& html) {
    m_loading = true;
    m_document->setNoteHtml(html);
    m_document->clearUndoRedoStacks();
    m_document->setModified(false);
    m_loading = false;
}

void NoteEditor::clearNote() {
    loadHtml(QString());
}

QStringList NoteEditor::localFiles(const QMimeData* source) {
    QStringList paths;
    if (!source->hasUrls()) {
        return paths;
    }
    for (const QUrl& url : source->urls()) {
        // A web link or a folder is not a file to attach: the whole paste is then ordinary text.
        if (!url.isLocalFile() || !QFileInfo(url.toLocalFile()).isFile()) {
            return {};
        }
        paths.append(url.toLocalFile());
    }
    return paths;
}

bool NoteEditor::canInsertFromMimeData(const QMimeData* source) const {
    return source->hasImage() || !localFiles(source).isEmpty() || QTextEdit::canInsertFromMimeData(source);
}

void NoteEditor::insertFromMimeData(const QMimeData* source) {
    const QStringList files = localFiles(source);
    if (!files.isEmpty()) {
        insertFiles(files);
        return;
    }
    // Word and others put a picture of copied text next to the text: text wins when there is any.
    if (source->hasImage() && (!source->hasText() || source->text().trimmed().isEmpty())) {
        insertImageData(qvariant_cast<QImage>(source->imageData()));
        return;
    }
    if (m_movingOwnText) {
        QTextEdit::insertFromMimeData(source);
        return;
    }
    insertAsPlainText(source);
}

void NoteEditor::insertAsPlainText(const QMimeData* source) {
    const QString html = source->hasHtml() ? source->html() : QString();
    if (html.contains(AttachmentStore::urlFor(QString()))) {
        // Copied from a note with pictures: plain text alone would lose them, so insert everything and clean it.
        QTextCursor inserted = textCursor();
        const int start = inserted.selectionStart();
        inserted.beginEditBlock();
        QTextEdit::insertFromMimeData(source);
        inserted.setPosition(start);
        inserted.setPosition(textCursor().position(), QTextCursor::KeepAnchor);
        EditorFormatting::clearFormatting(inserted);
        inserted.endEditBlock();
        return;
    }
    QMimeData plain;
    plain.setText(source->hasText() ? source->text() : QTextDocumentFragment::fromHtml(html).toPlainText());
    QTextEdit::insertFromMimeData(&plain);
}

void NoteEditor::dropEvent(QDropEvent* event) {
    // Dragging a piece of the note elsewhere in it is a move, not a paste: it keeps its look.
    m_movingOwnText = event->source() && (event->source() == this || event->source() == viewport());
    QTextEdit::dropEvent(event);
    m_movingOwnText = false;
}

void NoteEditor::insertFiles(const QStringList& paths) {
    QStringList textFiles;
    textCursor().beginEditBlock();
    for (const QString& path : paths) {
        switch (kindOf(path)) {
        case FileKind::Image: {
            const QString name = m_attachments.addFile(path);
            if (!name.isEmpty()) {
                insertPicture(name, QImageReader(path).size());
            }
            break;
        }
        case FileKind::Video:
            insertVideo(path);
            break;
        case FileKind::Text:
            textFiles.append(path);
            break;
        case FileKind::Other:
            insertFileCard(path);
            break;
        }
    }
    textCursor().endEditBlock();
    if (!textFiles.isEmpty()) {
        emit textFilesDropped(textFiles);
    }
}

qreal NoteEditor::pixelRatio() const {
    return devicePixelRatioF() > 0 ? devicePixelRatioF() : 1.0;
}

void NoteEditor::insertPicture(const QString& originalName, const QSize& pixels) {
    if (pixels.isEmpty()) {
        insertImageAttachment(originalName, QSizeF(), originalName);
        return;
    }
    // One picture pixel per screen pixel: on a 141 % screen a 1000 px screenshot is 709 logical pixels wide, so the
    // screen shows it 1:1 instead of stretching it (which blurred it).
    const qreal ratio = pixelRatio();
    QSizeF logical = QSizeF(pixels) / ratio;
    QString shown = originalName;
    if (logical.width() > kMaxImageWidth) {
        // Too wide: show a smoothly scaled copy made for exactly the pixels on screen; the original stays attached
        // (double-click opens it) and nothing is lost.
        const QImage original(m_attachments.pathOf(originalName));
        if (!original.isNull()) {
            const QImage copy = original.scaledToWidth(qRound(kMaxImageWidth * ratio), Qt::SmoothTransformation);
            const bool photo = originalName.endsWith(QStringLiteral(".jpg")) ||
                               originalName.endsWith(QStringLiteral(".jpeg"));
            const QString copyName = m_attachments.addData(encoded(copy, photo ? "JPG" : "PNG"),
                                                           photo ? QStringLiteral("jpg") : QStringLiteral("png"));
            if (!copyName.isEmpty()) {
                shown = copyName;
            }
        }
        logical = QSizeF(kMaxImageWidth, logical.height() * kMaxImageWidth / logical.width());
    }
    insertImageAttachment(shown, logical, originalName);
}

void NoteEditor::insertImageData(const QImage& image) {
    if (image.isNull()) {
        return;
    }
    const QString name = m_attachments.addData(pngBytes(image), QStringLiteral("png"));
    if (!name.isEmpty()) {
        insertPicture(name, image.size());
    }
}

void NoteEditor::insertImageAttachment(const QString& name, const QSizeF& logicalSize, const QString& linkName) {
    QTextImageFormat format;
    format.setName(AttachmentStore::urlFor(name));
    if (logicalSize.width() > 0) {
        format.setWidth(logicalSize.width());
        format.setHeight(logicalSize.height());
    }
    if (!linkName.isEmpty()) {
        format.setAnchor(true);
        format.setAnchorHref(AttachmentStore::urlFor(linkName));
    }
    QTextCursor cursor = textCursor();
    // Pictures and cards stand on their own line, as in Notes.
    if (cursor.positionInBlock() > 0) {
        cursor.insertBlock();
    }
    cursor.insertImage(format);
    QTextBlockFormat paragraph = cursor.blockFormat();
    paragraph.setMarker(QTextBlockFormat::MarkerType::NoMarker);
    cursor.insertBlock(paragraph, QTextCharFormat());
    setTextCursor(cursor);
    setCurrentCharFormat(QTextCharFormat());
}

void NoteEditor::insertVideo(const QString& path) {
    const QString videoName = m_attachments.addFile(path);
    if (videoName.isEmpty()) {
        return;
    }
    const QString fileName = QFileInfo(path).fileName();
    const qreal ratio = pixelRatio();
    const QImage placeholder = AttachmentCard::video(QImage(), fileName, ratio);
    const QString cardName = m_attachments.addData(pngBytes(placeholder), QStringLiteral("png"));
    insertImageAttachment(cardName, placeholder.deviceIndependentSize(), videoName);

    auto* thumbnailer = new VideoThumbnailer(this);
    connect(thumbnailer, &VideoThumbnailer::finished, this,
            [this, thumbnailer, cardName, fileName, ratio](const QImage& frame) {
        if (!frame.isNull()) {
            const QString frameCard =
                m_attachments.addData(pngBytes(AttachmentCard::video(frame, fileName, ratio)), QStringLiteral("png"));
            if (!frameCard.isEmpty()) {
                replaceImage(cardName, frameCard);
            }
        }
        thumbnailer->deleteLater();
        emit videoThumbnailReady();
    });
    thumbnailer->start(m_attachments.pathOf(videoName), m_options.videoThumbnailTimeoutMs);
}

void NoteEditor::insertFileCard(const QString& path) {
    const QString fileName = m_attachments.addFile(path);
    if (fileName.isEmpty()) {
        return;
    }
    const QFileInfo info(path);
    const QImage card = AttachmentCard::file(info.fileName(), info.size(), pixelRatio());
    const QString cardName = m_attachments.addData(pngBytes(card), QStringLiteral("png"));
    insertImageAttachment(cardName, card.deviceIndependentSize(), fileName);
}

void NoteEditor::replaceImage(const QString& oldName, const QString& newName) {
    const QString oldUrl = AttachmentStore::urlFor(oldName);
    QTextCursor cursor(m_document);
    cursor.beginEditBlock();
    for (QTextBlock block = m_document->begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment fragment = it.fragment();
            QTextCharFormat format = fragment.charFormat();
            if (format.isImageFormat() && format.toImageFormat().name() == oldUrl) {
                QTextImageFormat image = format.toImageFormat();
                image.setName(AttachmentStore::urlFor(newName));
                cursor.setPosition(fragment.position());
                cursor.setPosition(fragment.position() + fragment.length(), QTextCursor::KeepAnchor);
                cursor.setCharFormat(image);
            }
        }
    }
    cursor.endEditBlock();
}

QString NoteEditor::attachmentAt(const QPoint& viewportPos) const {
    const QString linked = AttachmentStore::nameFromUrl(anchorAt(viewportPos));
    if (!linked.isEmpty()) {
        return linked;
    }
    // A picture without a link: the character next to the nearest cursor position.
    const int position = cursorForPosition(viewportPos).position();
    for (const int candidate : {position, position - 1}) {
        if (candidate < 0) {
            continue;
        }
        QTextCursor probe(m_document);
        probe.setPosition(candidate);
        if (!probe.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor)) {
            continue;
        }
        const QTextCharFormat format = probe.charFormat();
        if (format.isImageFormat()) {
            return AttachmentStore::nameFromUrl(format.toImageFormat().name());
        }
    }
    return {};
}

bool NoteEditor::openAttachment(const QString& name) const {
    if (!m_attachments.contains(name)) {
        return false;
    }
    return QDesktopServices::openUrl(QUrl::fromLocalFile(m_attachments.pathOf(name)));
}

void NoteEditor::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && !isReadOnly()) {
        const QPointF documentPos =
            event->position() + QPointF(horizontalScrollBar()->value(), verticalScrollBar()->value());
        const QTextBlock block = m_document->documentLayout()->blockWithMarkerAt(documentPos);
        if (block.isValid() && EditorFormatting::isChecklistItem(block)) {
            EditorFormatting::toggleChecked(QTextCursor(block));
            m_swallowRelease = true;
            event->accept();
            return;
        }
    }
    QTextEdit::mousePressEvent(event);
}

void NoteEditor::mouseReleaseEvent(QMouseEvent* event) {
    if (m_swallowRelease) {
        m_swallowRelease = false;
        event->accept();
        return;
    }
    QTextEdit::mouseReleaseEvent(event);
}

void NoteEditor::mouseDoubleClickEvent(QMouseEvent* event) {
    const QString name = attachmentAt(event->position().toPoint());
    if (!name.isEmpty() && openAttachment(name)) {
        event->accept();
        return;
    }
    QTextEdit::mouseDoubleClickEvent(event);
}

void NoteEditor::keyPressEvent(QKeyEvent* event) {
    const bool enter = (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) &&
                       !(event->modifiers() & Qt::ShiftModifier);
    if (!enter) {
        QTextEdit::keyPressEvent(event);
        return;
    }
    const QTextBlock before = textCursor().block();
    const bool wasHeading = before.blockFormat().headingLevel() > 0;
    QTextEdit::keyPressEvent(event);
    const QTextBlock now = textCursor().block();
    if (now == before) {
        return;
    }
    // After a title or heading the next paragraph is body text again.
    if (wasHeading && now.text().isEmpty()) {
        EditorFormatting::applyParagraphStyle(*this, ParagraphStyle::Body);
    }
    // A new checklist item starts unticked.
    if (now.blockFormat().marker() == QTextBlockFormat::MarkerType::Checked) {
        EditorFormatting::toggleChecked(textCursor());
    }
}

void NoteEditor::contextMenuEvent(QContextMenuEvent* event) {
    QMenu* menu = createStandardContextMenu(event->pos());
    const QTextCursor clicked = cursorForPosition(event->pos());
    if (clicked.currentTable() && !isReadOnly()) {
        setTextCursor(clicked);
        menu->addSeparator();
        menu->addAction(tr("Add Row Above"), this, [this] { EditorFormatting::insertTableRow(*this, false); });
        menu->addAction(tr("Add Row Below"), this, [this] { EditorFormatting::insertTableRow(*this, true); });
        menu->addAction(tr("Add Column Before"), this, [this] { EditorFormatting::insertTableColumn(*this, false); });
        menu->addAction(tr("Add Column After"), this, [this] { EditorFormatting::insertTableColumn(*this, true); });
        menu->addAction(tr("Delete Row"), this, [this] { EditorFormatting::removeTableRow(*this); });
        menu->addAction(tr("Delete Column"), this, [this] { EditorFormatting::removeTableColumn(*this); });
    }
    const QString attachment = attachmentAt(event->pos());
    if (!attachment.isEmpty()) {
        menu->addSeparator();
        menu->addAction(tr("Open Attachment"), this, [this, attachment] { openAttachment(attachment); });
    }
    menu->exec(event->globalPos());
    delete menu;
}
