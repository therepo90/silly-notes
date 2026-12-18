// Windows implementation of ResourceSampler: the only file with Win32 calls for resource numbers.

#include "core/ResourceSampler.h"

#include <QElapsedTimer>

#include <algorithm>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
// After windows.h:
#include <psapi.h>
#include <tlhelp32.h>

namespace {

qint64 fileTimeTo100ns(const FILETIME& time) {
    ULARGE_INTEGER value{};
    value.LowPart = time.dwLowDateTime;
    value.HighPart = time.dwHighDateTime;
    return static_cast<qint64>(value.QuadPart);
}

// Thread count of this process. A Toolhelp snapshot of threads is the documented way; it costs well under a
// millisecond for a desktop's few thousand threads, fine once a second.
int threadCount(DWORD processId) {
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return 0;
    }
    int count = 0;
    THREADENTRY32 entry{};
    entry.dwSize = sizeof(entry);
    for (BOOL more = Thread32First(snapshot, &entry); more; more = Thread32Next(snapshot, &entry)) {
        if (entry.th32OwnerProcessID == processId) {
            ++count;
        }
    }
    CloseHandle(snapshot);
    return count;
}

class WindowsResourceSampler final : public ResourceSampler {
public:
    WindowsResourceSampler() { m_clock.start(); }

    ResourceSample sample() override {
        ResourceSample result;
        const HANDLE process = GetCurrentProcess();
        PROCESS_MEMORY_COUNTERS_EX memory{};
        memory.cb = sizeof(memory);
        if (GetProcessMemoryInfo(process, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory))) {
            result.workingSetBytes = static_cast<qint64>(memory.WorkingSetSize);
            result.privateBytes = static_cast<qint64>(memory.PrivateUsage);
            result.peakBytes = static_cast<qint64>(memory.PeakWorkingSetSize);
        }
        DWORD handles = 0;
        if (GetProcessHandleCount(process, &handles)) {
            result.handles = static_cast<int>(handles);
        }
        result.threads = threadCount(GetCurrentProcessId());

        FILETIME created{};
        FILETIME exited{};
        FILETIME kernel{};
        FILETIME user{};
        if (GetProcessTimes(process, &created, &exited, &kernel, &user)) {
            const qint64 cpu = fileTimeTo100ns(kernel) + fileTimeTo100ns(user);
            const qint64 wallNs = m_clock.nsecsElapsed();
            if (m_lastWallNs > 0 && wallNs > m_lastWallNs) {
                const double cpuNs = static_cast<double>(cpu - m_lastCpu) * 100.0;
                const double cores = static_cast<double>(std::max<DWORD>(1, logicalCores()));
                result.cpuPercent = 100.0 * cpuNs / static_cast<double>(wallNs - m_lastWallNs) / cores;
            }
            m_lastCpu = cpu;
            m_lastWallNs = wallNs;
            FILETIME now{};
            GetSystemTimeAsFileTime(&now);
            result.uptime = std::chrono::milliseconds((fileTimeTo100ns(now) - fileTimeTo100ns(created)) / 10000);
        }
        return result;
    }

private:
    static DWORD logicalCores() {
        SYSTEM_INFO info{};
        GetSystemInfo(&info);
        return info.dwNumberOfProcessors;
    }

    QElapsedTimer m_clock;
    qint64 m_lastCpu = 0;
    qint64 m_lastWallNs = 0;
};

} // namespace

std::unique_ptr<ResourceSampler> ResourceSampler::createForThisProcess() {
    return std::make_unique<WindowsResourceSampler>();
}
