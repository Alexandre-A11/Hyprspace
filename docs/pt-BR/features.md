# Recursos

[English](../en/features.md) · [Português (Brasil)](../pt-BR/features.md) · [README](../../README.pt-BR.md)

Clique para selecionar uma área de trabalho; arraste janelas com o botão esquerdo e áreas de trabalho com o direito. Escape fecha o painel por padrão. A rolagem permite navegar pelo painel. `openOnDrag` abre o painel durante arraste nativo. Os comandos abaixo atuam no monitor sob o cursor, ou em todos com `all`.

```lua
hl.plugin.overview.toggle()
hl.plugin.overview.open("all")
hl.plugin.overview.close("all")
```

```bash
hyprctl dispatch overview:toggle all
hyprctl -j hyprspace stats
```
