# Instalação

[English](../en/installation.md) · [Português (Brasil)](../pt-BR/installation.md) · [README](../../README.pt-BR.md)

Validado localmente no Hyprland 0.57.2. Use headers da mesma versão e compilador C++23. Não carregue duas versões do plugin. Hyprpm, Meson e Nix ainda não foram homologados neste fork.

```bash
pkg-config --cflags pixman-1 libdrm hyprland pangocairo libinput libudev wayland-server xkbcommon lua
make all
hyprctl plugin load "$PWD/Hyprspace.so"
hyprctl plugin list
```

Faça backup da configuração antes de alterar o carregamento persistente. Em caso de falha, restaure a biblioteca anterior e reinicie a sessão.
