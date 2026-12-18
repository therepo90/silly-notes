#pragma once

#include "core/ResourceSampler.h"

#include <memory>

// A sampler for tests: returns `next` (shared, so the test can change it after handing the sampler over) and counts
// the calls.
class FakeResourceSampler final : public ResourceSampler {
public:
    struct State {
        ResourceSample next;
        int calls = 0;
    };

    explicit FakeResourceSampler(std::shared_ptr<State> state) : m_state(std::move(state)) {}

    ResourceSample sample() override {
        ++m_state->calls;
        return m_state->next;
    }

private:
    std::shared_ptr<State> m_state;
};
