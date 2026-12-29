# Instalação

[English](../en/installation.md) · [Português (Brasil)](../pt-BR/installation.md) · [README](../../README.pt-BR.md)

Validado somente no Hyprland 0.57.2. Use headers iguais aos do compositor em execução e um compilador C++23. Não carregue duas versões do plugin.

## Plugin

```bash
pkg-config --cflags pixman-1 libdrm hyprland pangocairo libinput libudev wayland-server xkbcommon lua
make all
hyprctl plugin load "$PWD/Hyprspace.so"
hyprctl plugin list
```

O Meson também compila o plugin, como `libHyprspace.so`. Essa biblioteca carregou e abriu a visão geral em uma sessão isolada. Hyprpm e Nix ainda não foram validados neste fork.

Faça backup da configuração antes de alterar o carregamento persistente. Em caso de falha, restaure a biblioteca anterior e reinicie a sessão.

## Horizon Studio

Opcional. Requer CMake, um compilador C++17 e Qt 6.5 ou mais novo com Qt Declarative e Qt SVG. Somente o Qt 6.12.1 foi testado.

```bash
cmake -S settings -B settings-build -DCMAKE_BUILD_TYPE=Release -DHORIZON_BUILD_TESTS=OFF
cmake --build settings-build
./settings-build/hyprspace-settings
```

Sem `-DHORIZON_BUILD_TESTS=OFF`, a compilação também exige Qt Test e Qt Quick Test, e `ctest --test-dir settings-build` executa os testes automatizados. Eles nunca acessam o seu compositor.

Abrir o Studio apenas lê os valores. Consulte o [guia do Studio](studio.md).
