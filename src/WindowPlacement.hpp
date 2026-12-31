#pragma once

// Sends newly opened windows to their own workspace or to the one of their app group.
namespace Hyprspace::WindowPlacement {
    void initialize();
    void shutdown();
}
