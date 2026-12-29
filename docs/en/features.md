# Features

[English](../en/features.md) · [Português (Brasil)](../pt-BR/features.md) · [README](../../README.md)

Click to select a workspace; drag windows with the left button and workspaces with the right button. Escape closes the overview by default. When thumbnails extend beyond the screen, hold the pointer inside the panel at the left or right edge for 200 ms to reveal hidden workspaces. Move away to stop. `openOnDrag` opens the overview during native dragging. Commands below target the monitor under the cursor, or all monitors with `all`.

```lua
hl.plugin.overview.toggle()
hl.plugin.overview.open("all")
hl.plugin.overview.close("all")
```

```bash
hyprctl eval 'hl.plugin.overview.toggle("all")'
hyprctl -j hyprspace stats
```

## Edge scrolling

With `autoScroll` enabled, the strip moves only while there is hidden content in the chosen direction. Hover uses up to 24 logical pixels on each side. During a drag, the full `autoScrollEdgeSize` applies without an additional delay. Both zones are capped at half the monitor width.

With `autoScrollAcceleration` enabled, speed ranges from 20% to 100% of `autoScrollSpeed` depending on proximity to the edge. Without acceleration, speed is constant. Setting either width or speed to zero disables both behaviors.

## Horizon Studio

[Horizon Studio](studio.md) is an optional application to adjust appearance and behavior with a preview.
