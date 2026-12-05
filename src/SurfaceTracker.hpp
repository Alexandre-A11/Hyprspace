#pragma once

#include <string>

#include <hyprland/src/protocols/core/Compositor.hpp>

namespace Hyprspace::SurfaceTracker {
    void initialize();
    void shutdown();

    std::string statistics(bool json);

    void beginRender(PHLMONITOR monitor);
    void clearMonitor(PHLMONITOR monitor);
    void markRendered(
        SP<CWLSurfaceResource> surface,
        PHLMONITOR monitor
    );
}
