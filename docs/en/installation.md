# Installation

[English](../en/installation.md) · [Português (Brasil)](../pt-BR/installation.md) · [README](../../README.md)

Locally validated on Hyprland 0.57.2. Use matching headers and a C++23 compiler. Do not load two plugin versions. Hyprpm, Meson and Nix are not validated for this fork.

```bash
pkg-config --cflags pixman-1 libdrm hyprland pangocairo libinput libudev wayland-server xkbcommon lua
make all
hyprctl plugin load "$PWD/Hyprspace.so"
hyprctl plugin list
```

Back up your configuration before changing persistent loading. On failure, restore the previous library and restart the session.
