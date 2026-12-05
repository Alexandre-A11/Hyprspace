#include "RedrawScheduler.hpp"

#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/output/Monitor.hpp>
#include <map>

namespace Hyprspace::RedrawScheduler {
    namespace {
        std::map<MONITORID, PHLMONITORREF> pending;
        ObservationStats counters;

        void prunePending() {
            for (auto it = pending.begin(); it != pending.end();) {
                const auto monitor = it->second.lock();

                if (!monitor || !monitor->m_enabled ||
                    !monitor->m_output) {
                    ++counters.discarded;
                    it = pending.erase(it);
                } else {
                    ++it;
                }
            }
        }
    }

    // Queue one redraw request per monitor until consumed.
    void observe(PHLMONITOR monitor) {
        if (!monitor || !monitor->m_enabled ||
            !monitor->m_output)
            return;

        prunePending();
        ++counters.candidates;

        auto it = pending.find(monitor->m_id);

        if (it != pending.end()) {
            if (it->second.lock() == monitor) {
                ++counters.coalesced;
                return;
            }

            ++counters.discarded;
            pending.erase(it);
        }

        pending.emplace(monitor->m_id, monitor);
        ++counters.queued;

        request(monitor);
    }

    void consumeObserved(PHLMONITOR monitor) {
        if (!monitor)
            return;

        prunePending();

        auto it = pending.find(monitor->m_id);

        if (it == pending.end())
            return;

        if (it->second.lock() == monitor)
            ++counters.consumed;
        else
            ++counters.discarded;

        pending.erase(it);
    }

    void discardObserved(PHLMONITOR monitor) {
        if (!monitor)
            return;

        auto it = pending.find(monitor->m_id);

        if (it == pending.end())
            return;

        if (it->second.lock() != monitor)
            return;

        ++counters.discarded;
        pending.erase(it);
    }

    void resetObservations() {
        pending.clear();
        counters = ObservationStats{};
    }

    ObservationStats observationStats() {
        auto result = counters;
        result.pending = pending.size();
        return result;
    }

    void damage(PHLMONITOR monitor) {
        g_pHyprRenderer->damageMonitor(monitor);
    }

    void schedule(PHLMONITOR monitor) {
        monitor->scheduleFrame();
    }

    void request(PHLMONITOR monitor) {
        damage(monitor);
        schedule(monitor);
    }
}
