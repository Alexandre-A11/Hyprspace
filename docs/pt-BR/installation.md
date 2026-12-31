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
cmake -S settings -B settings-build -DCMAKE_BUILD_TYPE=Release -DHORIZON_BUILD_TESTS=OFF -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build settings-build
cmake --install settings-build
```

Isso adiciona o **Horizon Studio** ao menu de aplicativos, somente para o seu usuário. Para experimentar sem instalar, pule o último comando e execute `./settings-build/hyprspace-settings`. Para remover, apague os arquivos listados em `settings-build/install_manifest.txt`.

Para abrir o Studio com uma tecla, acrescente isto à sua configuração. Se ele já estiver aberto, a tecla leva você até ele:

```lua
hl.bind("SUPER + SHIFT + TAB", function()
	local studio = hl.get_window("class:^(hyprspace-settings)$")
	if studio then
		hl.dispatch(hl.dsp.focus({ window = studio }))
	else
		hl.dispatch(hl.dsp.exec_cmd("$HOME/.local/bin/hyprspace-settings"))
	end
end)
```

Sem `-DHORIZON_BUILD_TESTS=OFF`, a compilação também exige Qt Test e Qt Quick Test, e `ctest --test-dir settings-build` executa os testes automatizados. Eles nunca acessam o seu compositor.

Abrir o Studio apenas lê os valores. Consulte o [guia do Studio](studio.md).
