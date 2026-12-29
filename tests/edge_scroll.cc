#include "EdgeScroll.hpp"
#include <cmath>
#include <cstdio>
#include <limits>

int main() {
    using Hyprspace::edgeScrollFactor;
    int failures = 0;
    const auto check = [&](bool ok, const char* name) {
        if (!ok) {
            std::fprintf(stderr, "FAIL %s\n", name);
            ++failures;
        }
    };
    for (double width : {1920.0, 1536.0, 1280.0}) {
        const auto at = [width](double x) { return edgeScrollFactor(x, width, 100, true); };
        check(at(0) == 1 && at(width) == -1, "full speed at outer edges");
        check(at(50) == 0.5 && at(width - 50) == -0.5, "linear midpoint");
        check(at(99) >= 0.2 && at(width - 99) <= -0.2, "minimum speed one pixel into the zone");
        check(at(99.99) >= 0.2 && at(width - 99.99) <= -0.2, "fractional pointer");
        check(at(100) == 0 && at(width - 100) == 0 && at(width / 2) == 0, "neutral interior");
        check(at(-1) == 0 && at(width + 1) == 0, "outside monitor");
        check(edgeScrollFactor(99, width, 100, false) == 1 &&
              edgeScrollFactor(width - 99, width, 100, false) == -1, "constant speed");
    }
    check(edgeScrollFactor(0, 1920, 0, true) == 0, "disabled edge");
    check(edgeScrollFactor(50, 100, 500, true) == 0, "no overlap on narrow output");
    check(edgeScrollFactor(std::numeric_limits<double>::quiet_NaN(), 1920, 100, true) == 0, "invalid pointer");
    using namespace std::chrono_literals;
    using Hyprspace::EdgeScroll;
    EdgeScroll scroll;
    const auto start = EdgeScroll::Clock::time_point{} + 1s;
    const auto step = [&](double x, auto elapsed, bool drag = false) {
        return scroll.advance(x, 1920, 100, true, drag, start + elapsed);
    };
    check(step(50, 0ms) == 0 && !scroll.active(), "hover stays in a narrow edge band");
    check(step(0, 10ms) == 0 && scroll.active(), "stationary hover schedules another frame");
    check(step(0, 209ms) == 0, "no accidental movement before dwell");
    check(step(0, 226ms) > 0, "reveal hidden first tile without dragging");
    check(step(1919, 240ms) == 0 && step(1919, 445ms) < 0, "opposite edge restarts dwell");
    check(step(900, 460ms) == 0 && !scroll.active(), "leave panel edge");
    check(step(0, 500ms) == 0 && step(0, 620ms) == 0, "no stale dwell");
    check(step(0, 630ms, true) == 0 && step(0, 640ms, true) > 0, "drag skips hover delay");
    check(step(0, 650ms) == 0, "drag release resets hover timer");
    scroll.reset();
    check(!scroll.active() && step(0, 1s) == 0, "monitor exit cancels dwell");
    check(step(0, 2s) <= 0.05, "bounded step after stall");
    check(scroll.advance(10, 1920, 8, true, false, start + 3s) == 0 && !scroll.active(), "smaller configured edge");
    return failures != 0;
}
