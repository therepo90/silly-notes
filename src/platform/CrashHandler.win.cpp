// Windows CrashHandler: the only file with the minidump Win32 calls.

#include "platform/CrashHandler.h"

#include "core/AppLog.h"

#include <QDateTime>
#include <QDir>

#include <csignal>
#include <cstdlib>
#include <exception>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
// After windows.h:
#include <dbghelp.h>

namespace {

constexpr auto kCategory = "sillynotes.crash";

QString& dumpFolder() {
    static QString folder;
    return folder;
}

QString writeDumpFile(const QString& kind, EXCEPTION_POINTERS* exception) {
    if (dumpFolder().isEmpty() || !QDir().mkpath(dumpFolder())) {
        return {};
    }
    const QString path = QDir(dumpFolder()).filePath(
        QStringLiteral("%1-%2-%3.dmp")
            .arg(kind, QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")))
            .arg(GetCurrentProcessId()));
    const HANDLE file = CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                    FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return {};
    }
    MINIDUMP_EXCEPTION_INFORMATION info{};
    info.ThreadId = GetCurrentThreadId();
    info.ExceptionPointers = exception;
    info.ClientPointers = FALSE;
    const BOOL written = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file,
                                           static_cast<MINIDUMP_TYPE>(MiniDumpWithThreadInfo | MiniDumpWithIndirectlyReferencedMemory),
                                           exception != nullptr ? &info : nullptr, nullptr, nullptr);
    CloseHandle(file);
    return written ? path : QString();
}

LONG WINAPI onUnhandledException(EXCEPTION_POINTERS* exception) {
    const QString dump = writeDumpFile(QStringLiteral("crash"), exception);
    AppLog::write(QtCriticalMsg, kCategory,
                  QStringLiteral("CRASH: exception 0x%1, dump %2")
                      .arg(exception != nullptr ? exception->ExceptionRecord->ExceptionCode : 0, 8, 16, QLatin1Char('0'))
                      .arg(dump.isEmpty() ? QStringLiteral("not written") : dump));
    return EXCEPTION_EXECUTE_HANDLER;
}

void onTerminate() {
    const QString dump = writeDumpFile(QStringLiteral("terminate"), nullptr);
    AppLog::write(QtCriticalMsg, kCategory,
                  QStringLiteral("CRASH: std::terminate, dump %1").arg(dump.isEmpty() ? QStringLiteral("not written") : dump));
    std::abort();
}

void onAbort(int) {
    const QString dump = writeDumpFile(QStringLiteral("abort"), nullptr);
    AppLog::write(QtCriticalMsg, kCategory,
                  QStringLiteral("CRASH: abort, dump %1").arg(dump.isEmpty() ? QStringLiteral("not written") : dump));
}

} // namespace

void CrashHandler::install(const QString& folder) {
    dumpFolder() = folder;
    SetUnhandledExceptionFilter(onUnhandledException);
    std::set_terminate(onTerminate);
    std::signal(SIGABRT, onAbort);
}

QString CrashHandler::writeDump(const QString& kind) {
    return writeDumpFile(kind, nullptr);
}
