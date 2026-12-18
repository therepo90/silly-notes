#pragma once

#include <QString>

// What a crash leaves behind (global rules, "Logging"): a critical log line, flushed, and on Windows a minidump in
// <dumpFolder>/crash-<time>-<pid>.dmp whose path the log line names. Covers unhandled exceptions, std::terminate and
// abort. Elsewhere only the log line is written (a signal handler).
class CrashHandler final {
public:
    static void install(const QString& dumpFolder);
    // Writes a minidump of this process now (Windows); returns its path, empty when none could be written.
    static QString writeDump(const QString& kind);
};
