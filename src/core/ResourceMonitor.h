#pragma once

#include "core/ResourceModels.h"

#include <QObject>
#include <QTimer>

#include <chrono>
#include <memory>

class ResourceSampler;

// One per process: samples the process every `liveInterval` while some window shows the overlay (`setLive(true)`),
// and every `logInterval` otherwise; writes the numbers to the log every `logInterval` and on `logFinal()`, so memory
// growth can be read from the log after the fact.
class ResourceMonitor final : public QObject {
    Q_OBJECT

public:
    struct Intervals {
        std::chrono::milliseconds live{1000};
        std::chrono::milliseconds log{60000};
    };

    explicit ResourceMonitor(std::unique_ptr<ResourceSampler> sampler, Intervals intervals = {},
                             QObject* parent = nullptr);
    ~ResourceMonitor() override;

    ResourceMonitor(const ResourceMonitor&) = delete;
    ResourceMonitor& operator=(const ResourceMonitor&) = delete;
    ResourceMonitor(ResourceMonitor&&) = delete;
    ResourceMonitor& operator=(ResourceMonitor&&) = delete;

    void start();
    // Counts the overlays showing; sampling is fast while at least one does.
    void setLive(bool live);
    [[nodiscard]] bool isLive() const { return m_liveViewers > 0; }
    [[nodiscard]] const ResourceSample& last() const { return m_last; }
    void logFinal();

    static QString describe(const ResourceSample& sample);

signals:
    void sampled(const ResourceSample& sample);

private:
    void tick();
    void applyInterval();

    std::unique_ptr<ResourceSampler> m_sampler;
    Intervals m_intervals;
    QTimer m_timer;
    std::chrono::steady_clock::time_point m_lastLog{};
    ResourceSample m_last;
    int m_liveViewers = 0;
};
