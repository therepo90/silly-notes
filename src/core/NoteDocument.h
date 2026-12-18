#pragma once

#include <QColor>
#include <QTextDocument>

class AttachmentStore;

// A note's rich text. Resolves `attachment:` image URLs from the attachment store, so the HTML never holds pictures
// itself and the same document renders in the editor and in a PDF.
class NoteDocument final : public QTextDocument {
    Q_OBJECT

public:
    explicit NoteDocument(const AttachmentStore& attachments, QObject* parent = nullptr);

    // Default font and page look of every note (editor and PDF alike).
    static QFont bodyFont();
    static constexpr qreal kBodyPointSize = 11.0;
    // "Title" paragraphs and code blocks (the editor's styles and imported text files use the same sizes).
    static constexpr qreal kTitlePointSize = 22.0;
    static constexpr qreal kCodePointSize = 10.0;
    // Background of "Monospaced" (code) paragraphs. Qt writes them as <pre> but does not read <pre> back as
    // non-breaking lines, so the background is what marks a code block in the saved HTML.
    static inline const QColor kCodeBackground{0xF3, 0xF3, 0xF5};

    // setHtml plus restoring what Qt's HTML reader drops (code blocks' non-breaking lines).
    void setNoteHtml(const QString& html);
    static bool isCodeBlock(const QTextBlock& block);

protected:
    QVariant loadResource(int type, const QUrl& url) override;

private:
    const AttachmentStore& m_attachments;
};
