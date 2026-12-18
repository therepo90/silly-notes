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

    // A video frame (or a dark placeholder while it is not known) with a play button and the file name.
    static QImage video(const QImage& frame, const QString& fileName);
    // A file icon with the file name and size.
    static QImage file(const QString& fileName, qint64 sizeBytes);
    static QString sizeText(qint64 sizeBytes);
};
