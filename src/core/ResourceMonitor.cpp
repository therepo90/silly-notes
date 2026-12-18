#include "core/ResourceMonitor.h"

#include "core/LogCategories.h"
#include "core/ResourceSampler.h"

#include <QLocale>

namespace {

QString megabytes(qint64 bytes) {
    return QString::number(static_cast<double>(bytes) / (1024.0 * 1024.0), 'f', 1) + QStringLiteral(" MB");
}

} // namespace

ResourceMonitor::ResourceMonitor(std::unique_ptr<ResourceSampler> sampler, Intervals intervals, QObject* parent)
    : QObject(parent), m_sampler(std::move(sampler)), m_intervals(intervals) {
    connect(&m_timer, &QTimer::timeout, this, &ResourceMonitor::tick);
}

ResourceMonitor::~ResourceMonitor() = default;

void ResourceMonitor::start() {
    m_lastLog = std::chrono::steady_clock::now();
    applyInterval();
    tick();
}

void ResourceMonitor::setLive(bool live) {
    m_liveViewers = qMax(0, m_liveViewers + (live ? 1 : -1));
    applyInterval();
    if (live) {
        tick(); // the overlay shows numbers at once, not after the first interval
    }
}

void ResourceMonitor::applyInterval() {
    m_timer.start(isLive() ? m_intervals.live : m_intervals.log);
}

void ResourceMonitor::tick() {
    m_last = m_sampler->sample();
    emit sampled(m_last);
    const auto now = std::chrono::steady_clock::now();
    if (now - m_lastLog >= m_intervals.log) {
        m_lastLog = now;
        qCInfo(lcResources).noquote() << describe(m_last);
    }
}

void ResourceMonitor::logFinal() {
    m_last = m_sampler->sample();
    qCInfo(lcResources).noquote() << "at exit:" << describe(m_last);
}

QString ResourceMonitor::describe(const ResourceSample& sample) {
    return QStringLiteral("working set %1, private %2, peak %3, CPU %4%, threads %5, handles %6, uptime %7 s")
        .arg(megabytes(sample.workingSetBytes), megabytes(sample.privateBytes), megabytes(sample.peakBytes))
        .arg(sample.cpuPercent, 0, 'f', 1)
        .arg(sample.threads)
        .arg(sample.handles)
        .arg(std::chrono::duration_cast<std::chrono::seconds>(sample.uptime).count());
}
