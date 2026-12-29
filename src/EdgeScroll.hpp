#pragma once

#include <algorithm>
#include <chrono>

namespace Hyprspace {
    // Signed fraction of the configured speed in monitor-local logical coordinates.
    constexpr double edgeScrollFactor(double x, double width, double edge, bool accelerate) {
        if (!(width > 0 && edge > 0 && x >= 0 && x <= width))
            return 0.0;

        edge = std::min(edge, width / 2.0);
        const double distance = std::min(x, width - x);
        if (distance >= edge)
            return 0.0;

        // Avoid subpixel stalls just inside the activation zone.
        const double intensity = accelerate ? std::max(0.2, 1.0 - distance / edge) : 1.0;
        return x < width / 2.0 ? intensity : -intensity;
    }

    class EdgeScroll {
      public:
        using Clock = std::chrono::steady_clock;

        bool active() const { return side != 0; }
        void reset() { side = 0; }

        // Returns signed seconds at full speed. While waiting, active() keeps
        // the next frame scheduled even if the pointer no longer moves.
        double advance(double x, double width, double edge, bool accelerate, bool drag, Clock::time_point now) {
            const double factor = edgeScrollFactor(x, width, drag ? edge : std::min(edge, 24.0), accelerate);
            if (factor == 0) {
                reset();
                return 0;
            }

            const int direction = factor > 0 ? 1 : -1;
            if (side != direction || dragging != drag) {
                side = direction;
                dragging = drag;
                last = now + (drag ? std::chrono::milliseconds{0} : std::chrono::milliseconds{200});
            }
            if (now <= last)
                return 0;

            const auto elapsed = std::chrono::duration<double>(now - last).count();
            last = now;
            return factor * std::min(elapsed, 0.05);
        }

        int direction() const { return side; }

      private:
        Clock::time_point last{};
        int side = 0;
        bool dragging = false;
    };
}
