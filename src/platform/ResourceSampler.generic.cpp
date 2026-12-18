// ResourceSampler for platforms without their own implementation yet (macOS: task_info / proc_pid_rusage is the
// planned one). Reports uptime only, so the overlay and the log still work.

#include "core/ResourceSampler.h"

#include <QElapsedTimer>

namespace {

class UptimeOnlySampler final : public ResourceSampler {
public:
    UptimeOnlySampler() { m_clock.start(); }

    ResourceSample sample() override {
        ResourceSample result;
        result.uptime = std::chrono::milliseconds(m_clock.elapsed());
        return result;
    }

private:
    QElapsedTimer m_clock;
};

} // namespace

std::unique_ptr<ResourceSampler> ResourceSampler::createForThisProcess() {
    return std::make_unique<UptimeOnlySampler>();
}
