#include "core/AppLog.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <atomic>
#include <memory>
#include <mutex>

namespace {

constexpr auto kFilePattern = "sillynotes-*.log";

// One logger per process; the handler Qt calls is a plain function, so the state lives here.
struct LogState {
    std::mutex mutex;
    std::unique_ptr<QFile> file;
    QString path;
    QString folder;
    QtMessageHandler previous = nullptr;
};

LogState& state() {
    static LogState instance;
    return instance;
}

char levelLetter(QtMsgType type) {
    switch (type) {
    case QtDebugMsg:
        return 'D';
    case QtInfoMsg:
        return 'I';
    case QtWarningMsg:
        return 'W';
    case QtCriticalMsg:
        return 'E';
    case QtFatalMsg:
        return 'F';
    }
    return '?';
}

// Short thread numbers (t1, t2…) read better than raw thread ids.
int threadNumber() {
    static std::atomic<int> next{1};
    thread_local const int number = next.fetch_add(1);
    return number;
}

void appendLine(QtMsgType type, const char* category, const QString& message) {
    LogState& log = state();
    const QByteArray line =
        AppLog::formatLine(type, QDateTime::currentDateTime(), threadNumber(), category, message).toUtf8() + '\n';
    const std::lock_guard lock(log.mutex);
    if (!log.file || !log.file->isOpen()) {
        return;
    }
    log.file->write(line);
    log.file->flush();
}

void handler(QtMsgType type, const QMessageLogContext& context, const QString& message) {
    appendLine(type, context.category != nullptr ? context.category : "default", message);
    if (QtMessageHandler previous = state().previous) {
        previous(type, context, message);
    }
}

} // namespace

QString AppLog::install(const QString& folder, int keepFiles) {
    LogState& log = state();
    {
        const std::lock_guard lock(log.mutex);
        if (log.file) {
            return {};
        }
        if (!QDir().mkpath(folder)) {
            return QStringLiteral("Cannot create the log folder %1").arg(folder);
        }
        pruneOldFiles(folder, qMax(1, keepFiles - 1));
        const QString name = QStringLiteral("sillynotes-%1-%2.log")
                                 .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")))
                                 .arg(QCoreApplication::applicationPid());
        auto file = std::make_unique<QFile>(QDir(folder).filePath(name));
        if (!file->open(QIODevice::Append)) {
            return QStringLiteral("Cannot open the log %1: %2").arg(file->fileName(), file->errorString());
        }
        log.path = file->fileName();
        log.folder = folder;
        log.file = std::move(file);
    }
    log.previous = qInstallMessageHandler(handler);
    return {};
}

void AppLog::uninstall() {
    LogState& log = state();
    qInstallMessageHandler(log.previous);
    log.previous = nullptr;
    const std::lock_guard lock(log.mutex);
    log.file.reset();
}

QString AppLog::filePath() {
    const std::lock_guard lock(state().mutex);
    return state().path;
}

QString AppLog::folder() {
    const std::lock_guard lock(state().mutex);
    return state().folder;
}

void AppLog::write(QtMsgType type, const char* category, const QString& message) {
    appendLine(type, category, message);
}

QString AppLog::formatLine(QtMsgType type, const QDateTime& time, int threadNumber, const char* category,
                           const QString& message) {
    return QStringLiteral("%1 %2 [t%3] %4: %5")
        .arg(time.toString(Qt::ISODateWithMs))
        .arg(QLatin1Char(levelLetter(type)))
        .arg(threadNumber)
        .arg(QString::fromLatin1(category), message);
}

int AppLog::pruneOldFiles(const QString& folder, int keepFiles) {
    const QFileInfoList files = QDir(folder).entryInfoList({QString::fromLatin1(kFilePattern)}, QDir::Files,
                                                           QDir::Time); // newest first
    int removed = 0;
    for (qsizetype i = keepFiles; i < files.size(); ++i) {
        if (QFile::remove(files.at(i).absoluteFilePath())) {
            ++removed;
        }
    }
    return removed;
}
