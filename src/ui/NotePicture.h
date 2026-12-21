#pragma once

#include <QHash>
#include <QImage>
#include <QObject>
#include <QTextObjectInterface>

class NoteEditor;

// Shows the pictures of a note in the editor (ADR 0015): the linked original, one picture pixel per screen pixel, made
// smaller only when the note is too narrow for it. The size saved in the note is not used here; it is for the PDF.
// Everything else (video and file cards, missing pictures) is left to Qt's own image handler.
class NotePicture final : public QObject, public QTextObjectInterface {
    Q_OBJECT
    Q_INTERFACES(QTextObjectInterface)

public:
    NotePicture(const NoteEditor& editor, QTextObjectInterface& fallback, QObject* parent);

    QSizeF intrinsicSize(QTextDocument* document, int position, const QTextFormat& format) override;
    void drawObject(QPainter* painter, const QRectF& rect, QTextDocument* document, int position,
                    const QTextFormat& format) override;
    // Forgets the scaled pictures of the previous note.
    void clearCache() { m_scaled.clear(); }

private:
    // The original of a pasted picture; null for cards and pictures whose file is missing.
    static QImage original(const QTextDocument& document, const QTextFormat& format);
    // Room for a picture at this place of the note, in logical pixels.
    static qreal availableWidth(QTextDocument& document, int position);

    const NoteEditor& m_editor;
    QTextObjectInterface& m_fallback;
    QHash<QString, QImage> m_scaled; // by attachment URL, in the size last drawn
};
