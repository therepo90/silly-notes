#pragma once

#include "ui/UiModels.h"

#include <QTextEdit>

class AttachmentStore;
class CodeHighlighter;
class NoteDocument;

// The rich-text editor of one window. Pasting (Ctrl+V) or dropping pictures, videos and files stores them as
// attachments; a click on a checklist box ticks it; a double-click on a picture, video or file card opens it.
class NoteEditor final : public QTextEdit {
    Q_OBJECT

public:
    static constexpr int kMaxImageWidth = 560;

    NoteEditor(const AttachmentStore& attachments, const MainWindowOptions& options, QWidget* parent = nullptr);

    NoteDocument& noteDocument() { return *m_document; }
    // Replaces the content without counting as an edit (no `edited` signal, fresh undo history).
    void loadHtml(const QString& html);
    void clearNote();

    // What a paste or a drop does with files: pictures inline, videos and other files as cards.
    void insertFiles(const QStringList& paths);
    void insertImageData(const QImage& image);

    // Attachment under a point of the viewport, empty when there is none.
    QString attachmentAt(const QPoint& viewportPos) const;
    bool openAttachment(const QString& name) const;

signals:
    // The user changed the note (typing, formatting, pasting).
    void edited();
    void videoThumbnailReady();

protected:
    bool canInsertFromMimeData(const QMimeData* source) const override;
    void insertFromMimeData(const QMimeData* source) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    void insertImageAttachment(const QString& name, const QSize& size, const QString& linkName);
    void insertVideo(const QString& path);
    void insertFileCard(const QString& path);
    void replaceImage(const QString& oldName, const QString& newName);
    static QStringList localFiles(const QMimeData* source);

    const AttachmentStore& m_attachments;
    MainWindowOptions m_options;
    NoteDocument* m_document = nullptr;
    CodeHighlighter* m_highlighter = nullptr;
    bool m_loading = false;
    bool m_swallowRelease = false; // the press ticked a checkbox; the release must not move the cursor
};
