# Installation

[English](../en/installation.md) · [Português (Brasil)](../pt-BR/installation.md) · [README](../../README.md)

Validated on Hyprland 0.57.2 only. Use headers that match the running compositor and a C++23 compiler. Do not load two plugin versions.

## Plugin

```bash
pkg-config --cflags pixman-1 libdrm hyprland pangocairo libinput libudev wayland-server xkbcommon lua
make all
hyprctl plugin load "$PWD/Hyprspace.so"
hyprctl plugin list
```

Meson also builds the plugin, as `libHyprspace.so`. That library loaded and opened the overview in an isolated session. Hyprpm and Nix are not validated for this fork.

Back up your configuration before changing persistent loading. On failure, restore the previous library and restart the session.

## Horizon Studio

Optional. Needs CMake, a C++17 compiler and Qt 6.5 or newer with Qt Declarative and Qt SVG. Only Qt 6.12.1 was tested.

```bash
cmake -S settings -B settings-build -DCMAKE_BUILD_TYPE=Release -DHORIZON_BUILD_TESTS=OFF
cmake --build settings-build
./settings-build/hyprspace-settings
```

Without `-DHORIZON_BUILD_TESTS=OFF`, the build also needs Qt Test and Qt Quick Test, and `ctest --test-dir settings-build` runs the automated tests. They never contact your compositor.

Opening Studio only reads values. See the [Studio guide](studio.md).
