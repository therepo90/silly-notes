#pragma once

#include <QDateTime>
#include <QString>
#include <QtGlobal>

// The log files (global rules, "Logging"): every Qt message goes, one UTF-8 line each, to
// <folder>/sillynotes-<start time>-<pid>.log – one file per run, so several SillyNotes processes never share a file.
// Only the newest `keepFiles` files are kept. Lines are flushed at once, so a crash loses nothing. Thread-safe.
class AppLog final {
public:
    static constexpr int kDefaultKeepFiles = 20;

    // Creates the file and installs the message handler. Returns an error text, empty on success.
    [[nodiscard]] static QString install(const QString& folder, int keepFiles = kDefaultKeepFiles);
    // Restores the previous handler and closes the file (tests).
    static void uninstall();
    static QString filePath();
    static QString folder();
    // Appends one line without going through Qt (safe in a crash handler).
    static void write(QtMsgType type, const char* category, const QString& message);
    // "2026-12-18T10:15:02.123 W [t3] sillynotes.store: message".
    static QString formatLine(QtMsgType type, const QDateTime& time, int threadNumber, const char* category,
                              const QString& message);
    // Deletes the oldest "sillynotes-*.log" files in folder beyond keepFiles; returns how many went.
    static int pruneOldFiles(const QString& folder, int keepFiles);
};
