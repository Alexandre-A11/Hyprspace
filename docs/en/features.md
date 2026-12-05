# Features

[English](../en/features.md) · [Português (Brasil)](../pt-BR/features.md) · [README](../../README.md)

Click to select a workspace; drag windows with the left button and workspaces with the right button. Escape closes the overview by default. Scroll to navigate the panel. `openOnDrag` opens the overview during native dragging. Commands below target the monitor under the cursor, or all monitors with `all`.

```lua
hl.plugin.overview.toggle()
hl.plugin.overview.open("all")
hl.plugin.overview.close("all")
```

```bash
hyprctl dispatch overview:toggle all
hyprctl -j hyprspace stats
```
