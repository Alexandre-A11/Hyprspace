#pragma once

#include <hyprland/src/Compositor.hpp>
#include <cstdint>
#include <cstddef>

namespace Hyprspace::RedrawScheduler {
    void damage(PHLMONITOR monitor);
    void schedule(PHLMONITOR monitor);
    void request(PHLMONITOR monitor);

    struct ObservationStats {
        std::uint64_t candidates = 0;
        std::uint64_t queued = 0;
        std::uint64_t coalesced = 0;
        std::uint64_t consumed = 0;
        std::uint64_t discarded = 0;
        std::size_t pending = 0;
    };

    void observe(PHLMONITOR monitor);
    void consumeObserved(PHLMONITOR monitor);
    void discardObserved(PHLMONITOR monitor);
    void resetObservations();
    ObservationStats observationStats();
}
