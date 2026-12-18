#pragma once

#include <QImage>
#include <QString>

// The pictures that stand for a video or a file inside a note: the note shows the card, a double-click opens the
// attachment itself.
class AttachmentCard final {
public:
    static constexpr int kVideoWidth = 480;
    static constexpr int kVideoHeight = 270;
    static constexpr int kFileWidth = 360;
    static constexpr int kFileHeight = 64;

    // The cards are kVideoWidth × kVideoHeight / kFileWidth × kFileHeight logical pixels, drawn at `pixelRatio` device
    // pixels per logical pixel (the screen's scaling, e.g. 1.41) so they stay sharp; the image carries that ratio.
    // A video frame (or a dark placeholder while it is not known) with a play button and the file name.
    static QImage video(const QImage& frame, const QString& fileName, qreal pixelRatio = 1.0);
    // A file icon with the file name and size.
    static QImage file(const QString& fileName, qint64 sizeBytes, qreal pixelRatio = 1.0);
    static QString sizeText(qint64 sizeBytes);

private:
    static QImage canvas(const QSize& logicalSize, qreal pixelRatio);
};
