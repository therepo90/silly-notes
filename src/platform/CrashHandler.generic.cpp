// CrashHandler for platforms without minidumps (macOS for now): a signal handler that writes the log line.

#include "platform/CrashHandler.h"

#include "core/AppLog.h"

#include <csignal>
#include <exception>

namespace {

constexpr auto kCategory = "sillynotes.crash";

void onSignal(int signal) {
    AppLog::write(QtCriticalMsg, kCategory, QStringLiteral("CRASH: signal %1").arg(signal));
    std::signal(signal, SIG_DFL);
    std::raise(signal);
}

} // namespace

void CrashHandler::install(const QString&) {
    for (const int signal : {SIGSEGV, SIGABRT, SIGFPE, SIGILL}) {
        std::signal(signal, onSignal);
    }
    std::set_terminate([] {
        AppLog::write(QtCriticalMsg, kCategory, QStringLiteral("CRASH: std::terminate"));
        std::abort();
    });
}

QString CrashHandler::writeDump(const QString&) {
    return {};
}
