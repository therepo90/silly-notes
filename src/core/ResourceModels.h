#pragma once

#include <QtGlobal>

#include <chrono>

// One reading of this process's resources (global rules, "Resource monitor overlay").
struct ResourceSample {
    qint64 workingSetBytes = 0; // Windows working set / macOS resident size
    qint64 privateBytes = 0;    // Windows private bytes / macOS physical footprint
    qint64 peakBytes = 0;       // peak working set
    double cpuPercent = 0.0;    // of one machine, since the previous sample
    int threads = 0;
    int handles = 0;            // Windows handles / open file descriptors
    std::chrono::milliseconds uptime{0};
};
