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

## Windows in their own workspace

With `workspacePerWindow`, every new window opens in the next free workspace of the same monitor and the view follows it. If the current workspace is empty, the window stays there. `workspaceWindowLimit` lets each workspace take more windows before the next one is used. Rules per app make exceptions: an app can always open apart, always open where you are, or share a workspace with a group of apps, whatever its number. Everything is off until you set it. [Options and examples](configuration.md#windows-and-apps).

The limit counts windows, not apps, and leaves out dialogs. Apps that open apart, groups and fullscreen windows do not share their workspace with others because of it, and a group can grow past it.

These stay where Hyprland puts them:

- Dialogs and other windows that belong to an app.
- With the general option, small windows of fixed size. Give the app a rule to separate them.
- Windows with a workspace set by your own window rules, on a special workspace, pinned or opened as a tab of a window group.
- Windows already open. You can still move any window by hand.

A window that opens out of sight, or that asks not to be focused, is placed without changing what you see.

## Horizon Studio

[Horizon Studio](studio.md) is an optional application to adjust appearance and behavior with a preview.
