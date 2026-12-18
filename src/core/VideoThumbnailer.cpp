#include "core/VideoThumbnailer.h"

#include <QUrl>
#include <QVideoFrame>

namespace {

constexpr qint64 kFramePositionMs = 1000;

} // namespace

VideoThumbnailer::VideoThumbnailer(QObject* parent) : QObject(parent) {
    m_player.setVideoSink(&m_sink);
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this] { finish({}); });
    connect(&m_player, &QMediaPlayer::errorOccurred, this, [this] { finish({}); });
    connect(&m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if (status == QMediaPlayer::InvalidMedia) {
            finish({});
        } else if (status == QMediaPlayer::LoadedMedia && !m_seeked) {
            m_seeked = true;
            if (!m_player.hasVideo()) {
                finish({});
                return;
            }
            // A second in skips black lead-in frames; short clips use their middle.
            const qint64 duration = m_player.duration();
            m_player.setPosition(duration > 0 ? qMin(kFramePositionMs, duration / 2) : 0);
            m_player.play();
        }
    });
    connect(&m_sink, &QVideoSink::videoFrameChanged, this, [this](const QVideoFrame& frame) {
        if (!m_seeked || !frame.isValid()) {
            return;
        }
        const QImage image = frame.toImage();
        if (!image.isNull()) {
            finish(image);
        }
    });
}

void VideoThumbnailer::start(const QString& path, int timeoutMs) {
    m_timeout.start(timeoutMs);
    m_player.setSource(QUrl::fromLocalFile(path));
}

void VideoThumbnailer::finish(const QImage& frame) {
    if (m_done) {
        return;
    }
    m_done = true;
    m_timeout.stop();
    m_player.stop();
    emit finished(frame);
}
