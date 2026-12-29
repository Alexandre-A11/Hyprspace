#include "Version.hpp"
#include "SurfaceTracker.hpp"
#include "RedrawScheduler.hpp"

#include <hyprland/src/protocols/core/Compositor.hpp>
#include <hyprland/src/helpers/signal/Signal.hpp>
#include <hyprland/src/debug/log/Logger.hpp>

#include <hyprland/src/output/Monitor.hpp>

#include <algorithm>
#include <iomanip>
#include <map>
#include <cstdint>
#include <memory>
#include <sstream>
#include <unordered_map>

namespace Hyprspace::SurfaceTracker {
    namespace {
        struct MonitorObservation {
            PHLMONITORREF monitor;
            std::uint64_t generation = 0;
        };

        struct MonitorState {
            PHLMONITORREF monitor;
            std::uint64_t generation = 0;
            std::uint64_t observations = 0;
            bool active = false;
        };

        std::map<MONITORID, MonitorState> monitors;

        struct SurfaceEntry {
            WP<CWLSurfaceResource> surface;

            CHyprSignalListener commit;
            CHyprSignalListener destroy;

            bool destroyed = false;
            bool everRendered = false;
            std::map<MONITORID, MonitorObservation>
                monitorObservations;
        };

        std::unordered_map<
            CWLSurfaceResource*,
            std::unique_ptr<SurfaceEntry>
        > surfaces;

        CHyprSignalListener newSurface;

        bool running = false;

        std::uint64_t registered = 0;
        std::uint64_t commits = 0;
        std::uint64_t acceptedCommits = 0;
        std::uint64_t ignoredCommits = 0;
        std::uint64_t sharedCommits = 0;
        std::uint64_t destroyed = 0;
        std::uint64_t renderGeneration = 0;
        std::uint64_t renderedSurfaces = 0;
        std::uint64_t renderObservations = 0;

        void observeCommit(const SurfaceEntry& entry) {
            std::size_t targets = 0;

            for (const auto& [id, observation] :
                 entry.monitorObservations) {

                const auto monitor = observation.monitor.lock();

                if (!monitor || !monitor->m_enabled ||
                    !monitor->m_output)
                    continue;

                const auto it = monitors.find(id);

                if (it == monitors.end())
                    continue;

                const auto& state = it->second;

                if (!state.active ||
                    state.monitor.lock() != monitor ||
                    state.generation != observation.generation)
                    continue;

                RedrawScheduler::observe(monitor);
                ++targets;
            }

            if (targets == 0) {
                ++ignoredCommits;
                return;
            }

            ++acceptedCommits;

            if (targets > 1)
                ++sharedCommits;
        }

        void prune() {
            std::erase_if(surfaces, [](const auto& item) {
                return item.second->destroyed ||
                       item.second->surface.expired();
            });
        }

        void track(SP<CWLSurfaceResource> surface) {
            if (!running || !surface)
                return;

            prune();

            auto* key = surface.get();

            if (surfaces.contains(key))
                return;

            auto entry = std::make_unique<SurfaceEntry>();

            entry->surface = surface;

            auto* state = entry.get();

            entry->commit =
                surface->m_events.commit.listen([state] {
                    if (!running || state->destroyed)
                        return;

                    ++commits;
                    observeCommit(*state);

                    if (commits == 1)
                        LOG(Log::INFO,
                            "[Hyprspace] SurfaceTracker: first commit received");
                });

            entry->destroy =
                surface->m_events.destroy.listen([state] {
                    if (state->destroyed)
                        return;

                    state->destroyed = true;
                    ++destroyed;
                });

            surfaces.emplace(key, std::move(entry));
            ++registered;
        }
    }

    void initialize() {
        if (running || !PROTO::compositor)
            return;

        registered = 0;
        commits = 0;
        acceptedCommits = 0;
        ignoredCommits = 0;
        sharedCommits = 0;
        RedrawScheduler::resetObservations();
        destroyed = 0;

        renderGeneration = 0;
        renderedSurfaces = 0;
        renderObservations = 0;

        monitors.clear();

        running = true;

        newSurface =
            PROTO::compositor->m_events.newSurface.listen(
                [](const auto& surface) {
                    track(surface);
                });

        PROTO::compositor->forEachSurface(
            [](SP<CWLSurfaceResource> surface) {
                track(surface);
            });

        LOG(Log::INFO,
            "[Hyprspace] SurfaceTracker initialized: {} surfaces",
            surfaces.size());
    }

    void beginRender(PHLMONITOR monitor) {
        if (!running || !monitor)
            return;

        RedrawScheduler::consumeObserved(monitor);

        auto& state = monitors[monitor->m_id];

        if (state.monitor.lock() != monitor)
            state = MonitorState{};

        state.monitor = monitor;
        state.active = true;

        ++state.generation;
        ++renderGeneration;
    }

    void clearMonitor(PHLMONITOR monitor) {
        if (!running || !monitor)
            return;

        auto it = monitors.find(monitor->m_id);

        if (it == monitors.end() ||
            it->second.monitor.lock() != monitor)
            return;

        it->second.active = false;
        RedrawScheduler::discardObserved(monitor);
    }

    void markRendered(
        SP<CWLSurfaceResource> surface,
        PHLMONITOR monitor
    ) {
        if (!running || !surface || !monitor)
            return;

        auto it = surfaces.find(surface.get());

        if (it == surfaces.end() || it->second->destroyed)
            return;

        auto& entry = *it->second;

        ++renderObservations;

        if (!entry.everRendered) {
            entry.everRendered = true;
            ++renderedSurfaces;
        }

        auto mit = monitors.find(monitor->m_id);

        if (mit == monitors.end() ||
            mit->second.monitor.lock() != monitor ||
            !mit->second.active)
            return;

        auto& state = mit->second;

        entry.monitorObservations[monitor->m_id] = {
            monitor,
            state.generation
        };

        ++state.observations;
    }

    std::string statistics(bool json) {
        std::size_t alive = 0;
        std::size_t stale = 0;
        std::size_t renderedAlive = 0;

        for (const auto& [key, entry] : surfaces) {
            if (entry->destroyed || entry->surface.expired()) {
                ++stale;
                continue;
            }

            ++alive;

            if (entry->everRendered)
                ++renderedAlive;
        }

        struct MonitorSummary {
            MONITORID id;
            std::string name;
            std::uint64_t generations;
            std::uint64_t observations;
            std::size_t associated;
            bool active;
        };

        std::vector<MonitorSummary> summaries;
        std::size_t associations = 0;
        std::size_t sharedSurfaces = 0;

        std::unordered_map<CWLSurfaceResource*, std::size_t>
            associationCounts;

        for (const auto& [id, state] : monitors) {
            const auto monitor = state.monitor.lock();

            if (!monitor || !monitor->m_enabled)
                continue;

            std::size_t associated = 0;

            if (state.active) {
                for (const auto& [key, entry] : surfaces) {
                    if (entry->destroyed ||
                        entry->surface.expired())
                        continue;

                    const auto it =
                        entry->monitorObservations.find(id);

                    if (it == entry->monitorObservations.end())
                        continue;

                    if (it->second.monitor.lock() != monitor ||
                        it->second.generation != state.generation)
                        continue;

                    ++associated;
                    ++associationCounts[key];
                }
            }

            associations += associated;

            summaries.push_back({
                id,
                monitor->m_name,
                state.generation,
                state.observations,
                associated,
                state.active
            });
        }

        for (const auto& [key, count] : associationCounts) {
            if (count > 1)
                ++sharedSurfaces;
        }

        const auto redraw =
            RedrawScheduler::observationStats();

        std::ostringstream out;

        if (json) {
            out << "{\n"
                << "  \"version\": \"" << Hyprspace::VERSION << "\",\n"
                << "  \"running\": "
                << (running ? "true" : "false") << ",\n"
                << "  \"registered\": " << registered << ",\n"
                << "  \"tracked\": " << surfaces.size() << ",\n"
                << "  \"alive\": " << alive << ",\n"
                << "  \"stale\": " << stale << ",\n"
                << "  \"destroyed\": " << destroyed << ",\n"
                << "  \"commits\": " << commits << ",\n"
                << "  \"accepted_commits\": "
                << acceptedCommits << ",\n"
                << "  \"ignored_commits\": "
                << ignoredCommits << ",\n"
                << "  \"shared_commits\": "
                << sharedCommits << ",\n"
                << "  \"redraw_candidates\": "
                << redraw.candidates << ",\n"
                << "  \"redraw_queued\": "
                << redraw.queued << ",\n"
                << "  \"redraw_coalesced\": "
                << redraw.coalesced << ",\n"
                << "  \"redraw_consumed\": "
                << redraw.consumed << ",\n"
                << "  \"redraw_discarded\": "
                << redraw.discarded << ",\n"
                << "  \"redraw_pending\": "
                << redraw.pending << ",\n"
                << "  \"render_generations\": "
                << renderGeneration << ",\n"
                << "  \"rendered_surfaces\": "
                << renderedSurfaces << ",\n"
                << "  \"rendered_alive\": "
                << renderedAlive << ",\n"
                << "  \"render_observations\": "
                << renderObservations << ",\n"
                << "  \"monitor_associations\": "
                << associations << ",\n"
                << "  \"shared_surfaces\": "
                << sharedSurfaces << ",\n"
                << "  \"monitors\": [";

            bool first = true;

            for (const auto& summary : summaries) {
                if (!first)
                    out << ",";

                first = false;

                out << "\n    {"
                    << "\"id\": " << summary.id
                    << ", \"name\": " << std::quoted(summary.name)
                    << ", \"active\": "
                    << (summary.active ? "true" : "false")
                    << ", \"generations\": "
                    << summary.generations
                    << ", \"observations\": "
                    << summary.observations
                    << ", \"associated_surfaces\": "
                    << summary.associated
                    << "}";
            }

            out << "\n  ]\n}\n";
        } else {
            out << "Hyprspace " << Hyprspace::VERSION << "\n"
                << "SurfaceTracker: "
                << (running ? "running" : "stopped") << "\n"
                << "Registered: " << registered << "\n"
                << "Tracked: " << surfaces.size() << "\n"
                << "Alive: " << alive << "\n"
                << "Stale: " << stale << "\n"
                << "Destroyed: " << destroyed << "\n"
                << "Commits: " << commits << "\n"
                << "Accepted commits: "
                << acceptedCommits << "\n"
                << "Ignored commits: "
                << ignoredCommits << "\n"
                << "Shared commits: "
                << sharedCommits << "\n"
                << "Redraw candidates: "
                << redraw.candidates << "\n"
                << "Redraw queued: "
                << redraw.queued << "\n"
                << "Redraw coalesced: "
                << redraw.coalesced << "\n"
                << "Redraw consumed: "
                << redraw.consumed << "\n"
                << "Redraw discarded: "
                << redraw.discarded << "\n"
                << "Redraw pending: "
                << redraw.pending << "\n"
                << "Render generations: "
                << renderGeneration << "\n"
                << "Rendered surfaces: "
                << renderedSurfaces << "\n"
                << "Rendered alive: "
                << renderedAlive << "\n"
                << "Render observations: "
                << renderObservations << "\n"
                << "Monitor associations: "
                << associations << "\n"
                << "Shared surfaces: "
                << sharedSurfaces << "\n";

            for (const auto& summary : summaries) {
                out << summary.name
                    << ": active=" << summary.active
                    << ", generations=" << summary.generations
                    << ", observations=" << summary.observations
                    << ", associated=" << summary.associated
                    << "\n";
            }
        }

        return out.str();
    }

    void shutdown() {
        if (!running)
            return;

        running = false;

        newSurface.reset();

        LOG(Log::INFO,
            "[Hyprspace] SurfaceTracker shutdown: "
            "registered={}, commits={}, destroyed={}",
            registered, commits, destroyed);

        LOG(Log::INFO,
            "[Hyprspace] SurfaceTracker rendering: "
            "generations={}, surfaces={}, observations={}",
            renderGeneration, renderedSurfaces,
            renderObservations);

        RedrawScheduler::resetObservations();
        surfaces.clear();
        monitors.clear();
    }
}
