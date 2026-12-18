#pragma once

#include <QImage>
#include <QMediaPlayer>
#include <QObject>
#include <QTimer>
#include <QVideoSink>

// Reads one frame of a video (about a second in) for its card in the note. Silent: the player has no audio output.
// Emits `finished` exactly once, with a null image when the file has no readable video or the timeout passed.
class VideoThumbnailer final : public QObject {
    Q_OBJECT

public:
    explicit VideoThumbnailer(QObject* parent = nullptr);

    void start(const QString& path, int timeoutMs);

signals:
    void finished(const QImage& frame);

private:
    void finish(const QImage& frame);

    QMediaPlayer m_player;
    QVideoSink m_sink;
    QTimer m_timeout;
    bool m_seeked = false;
    bool m_done = false;
};
