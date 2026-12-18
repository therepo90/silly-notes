#pragma once

#include "core/ResourceModels.h"

#include <memory>

// Reads this process's memory, CPU, threads and handles. The platform implementations live in src/platform
// (Windows: GetProcessMemoryInfo/GetProcessTimes); tests use FakeResourceSampler. Sampling must stay cheap: it runs
// on the UI thread every second while the overlay is shown.
class ResourceSampler {
public:
    virtual ~ResourceSampler() = default;
    [[nodiscard]] virtual ResourceSample sample() = 0;

    // The implementation for the platform this was built for.
    [[nodiscard]] static std::unique_ptr<ResourceSampler> createForThisProcess();

protected:
    ResourceSampler() = default;
    ResourceSampler(const ResourceSampler&) = default;
    ResourceSampler& operator=(const ResourceSampler&) = default;
    ResourceSampler(ResourceSampler&&) = default;
    ResourceSampler& operator=(ResourceSampler&&) = default;
};
