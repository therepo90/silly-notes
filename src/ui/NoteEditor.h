#pragma once

#include "ui/UiModels.h"

#include <QImage>
#include <QTextEdit>

class AttachmentStore;
class CodeHighlighter;
class NoteDocument;
class NotePicture;

// The rich-text editor of one window. Pasting (Ctrl+V) or dropping pictures, videos and files stores them as
// attachments; a click on a checklist box ticks it; a double-click on a picture, video or file card opens it.
class NoteEditor final : public QTextEdit {
    Q_OBJECT

public:
    // Widest picture size saved in a note (fits an A4 page of the PDF). The editor shows pictures as wide as the note
    // allows (NotePicture).
    static constexpr int kMaxImageWidth = 560;
    static constexpr double kMinZoom = 0.5;
    static constexpr double kMaxZoom = 3.0;
    static constexpr double kZoomStep = 0.1;

    NoteEditor(const AttachmentStore& attachments, const MainWindowOptions& options, QWidget* parent = nullptr);

    NoteDocument& noteDocument() { return *m_document; }
    // Replaces the content without counting as an edit (no `edited` signal, fresh undo history).
    void loadHtml(const QString& html);
    void clearNote();

    // What a paste or a drop does with files: pictures inline, videos and other files as cards, text files become
    // notes of their own (`textFilesDropped`).
    void insertFiles(const QStringList& paths);
    void insertImageData(const QImage& image);

    // Attachment under a point of the viewport, empty when there is none.
    QString attachmentAt(const QPoint& viewportPos) const;
    bool openAttachment(const QString& name) const;

    // View zoom of the note (ADR 0010): text of every size and pictures grow together; the note itself (and its PDF)
    // does not change. Ctrl+wheel and View → Zoom In/Out/Actual Size.
    [[nodiscard]] double zoom() const { return m_zoom; }
    // Screen pixels per logical pixel.
    [[nodiscard]] qreal pixelRatio() const;
    void setZoom(double zoom);
    void zoomInNote() { setZoom(m_zoom + kZoomStep); }
    void zoomOutNote() { setZoom(m_zoom - kZoomStep); }
    // Size of body text (text without a size of its own) in points; the setting from View / Settings (ADR 0013).
    void setBodyPointSize(qreal points);

signals:
    // The user changed the note (typing, formatting, pasting).
    void edited();
    void videoThumbnailReady();
    void zoomChanged(double zoom);
    // Text files (.txt, .sh, .md, code, text without an extension) pasted or dropped: each becomes a new note.
    void textFilesDropped(const QStringList& paths);

protected:
    bool event(QEvent* event) override;
    bool canInsertFromMimeData(const QMimeData* source) const override;
    void insertFromMimeData(const QMimeData* source) override;
    void dropEvent(QDropEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    // Text is pasted without its formatting (ADR 0014); pictures of notes stay.
    void insertAsPlainText(const QMimeData* source);
    void insertImageAttachment(const QString& name, const QSizeF& logicalSize, const QString& linkName);
    void insertPicture(const QString& originalName, const QSize& pixels);
    void insertVideo(const QString& path);
    void insertFileCard(const QString& path);
    void replaceImage(const QString& oldName, const QString& newName);
    static QStringList localFiles(const QMimeData* source);

    const AttachmentStore& m_attachments;
    MainWindowOptions m_options;
    NoteDocument* m_document = nullptr;
    CodeHighlighter* m_highlighter = nullptr;
    NotePicture* m_pictures = nullptr;
    bool m_loading = false;
    bool m_movingOwnText = false; // a drop of text dragged from this same editor
    bool m_swallowRelease = false; // the press ticked a checkbox; the release must not move the cursor
    double m_zoom = 1.0;
    // The device the note is laid out for: same as the screen, with its DPI multiplied by the zoom.
    QImage m_zoomDevice;
};
