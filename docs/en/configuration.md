# Configuration

[English](../en/configuration.md) · [Português (Brasil)](../pt-BR/configuration.md) · [README](../../README.md)

Options belong to `plugin.overview`. Every option can be set in the Hyprland Lua configuration. [Horizon Studio](studio.md) edits 79 of them with a preview.

```lua
hl.config({plugin = {overview = {
    panelHeight = 280,
    workspaceRounding = 12,
    openOnDrag = true,
    disableBlur = true,
}}})
hl.bind("SUPER + TAB", function()
    hl.plugin.overview.toggle("all")
end)
```

## Reading the tables

- Defaults come from the plugin source and are not a recommended profile.
- **Range** is what Studio accepts. The plugin may accept more.
- `Bool` options are stored as `0` or `1`.
- Colors use `#RRGGBBAA`, with alpha last, as the Lua configuration expects.
- Opacities and scales go from `0` to `1` in the file. Studio shows them as percentages.
- Animation speeds in tenths of a second follow Hyprland. Studio shows them in milliseconds.

### Appearance

| Option | Type | Default | Range | Description |
|---|---|---|---|---|
| `panelColor` | Color | `#00000000` |  | **Panel color.** Background of the strip. |
| `panelBorderColor` | Color | `#00000000` |  | **Panel border color.** Line between the strip and the desktop. |
| `panelBorderWidth` | Int | `2` | 0 to 1000 | **Panel border.** Thickness of the line between the strip and the desktop. Pixels. |
| `panelRounding` | Int | `0` | 0 to 128 | **Panel corners.** Rounds the corners of the strip. Pixels. |
| `panelOpacity` | Float | `1.0` | 0 to 1 | **Panel opacity.** Lower values let the desktop show through the strip. |
| `workspaceActiveBackground` | Color | `#0000003f` |  | **Active workspace background.** Shown behind the windows of the current workspace. |
| `workspaceInactiveBackground` | Color | `#0000007f` |  | **Other workspaces background.** Shown behind the windows of the other workspaces. |
| `workspaceRounding` | Int | `12` | 0 to 128 | **Workspace corners.** Rounds the corners of the thumbnails. Pixels. |
| `windowRounding` | Int | `6` | 0 to 128 | **Window corners.** Rounds the windows inside the thumbnails. Pixels. |
| `workspaceHoverBackground` | Color | `#00000000` |  | **Hover background.** Shown behind the windows of the workspace under the pointer. |
| `workspaceWallpaperOpacity` | Float | `1.0` | 0 to 1 | **Wallpaper opacity.** Opacity of the wallpaper inside the thumbnails. |
| `workspaceWindowOpacity` | Float | `1.0` | 0 to 1 | **Window opacity.** Lets the wallpaper show through the windows in the thumbnails. |
| `workspaceActiveOverlay` | Color | `#00000000` |  | **Active workspace tint.** Color drawn over the current workspace. |
| `workspaceInactiveOverlay` | Color | `#00000000` |  | **Other workspaces tint.** Color drawn over the other workspaces. |
| `workspaceHoverOverlay` | Color | `#00000000` |  | **Hover tint.** Color drawn over the workspace under the pointer. |
| `workspaceActiveBorder` | Color | `#ffffff3f` |  | **Active border color.** Outline of the current workspace. |
| `workspaceInactiveBorder` | Color | `#ffffff00` |  | **Other borders color.** Outline of the other workspaces. |
| `workspaceBorderSize` | Int | `1` | 0 to 1000 | **General border.** Used by the active and other borders left on automatic. Pixels. |
| `workspaceActiveBorderSize` | Int | `-1` | -1 to 1000 | **Active border.** Thickness around the current workspace. Pixels. `-1`: automatic. |
| `workspaceInactiveBorderSize` | Int | `-1` | -1 to 1000 | **Other borders.** Thickness around the other workspaces. Pixels. `-1`: automatic. |
| `workspaceHoverBorderSize` | Int | `3` | 0 to 64 | **Hover border.** Thickness around the workspace under the pointer. Pixels. |
| `workspaceHoverBorder` | Color | `#ffffffff` |  | **Hover border color.** Outline of the workspace under the pointer. |
| `workspaceLabelMode` | Int | `0` | 0 to 3 | **Label.** What identifies each workspace. `0` Hidden, `1` Number, `2` Name, `3` Number and name. |
| `workspaceLabelPosition` | Int | `2` | 0 to 2 | **Label position.** Where the label appears. `0` Above, `1` Inside, `2` Below. |
| `workspaceLabelFontSize` | Int | `14` | 8 to 48 | **Label size.** Size of the label text. Pixels. |
| `workspaceLabelFontFamily` | String | `""` |  | **Label font.** Font family. Empty uses the default font. |
| `workspaceLabelColor` | Color | `#ffffffff` |  | **Label color.** Text color for the other workspaces. |
| `workspaceLabelActiveColor` | Color | `#ffffffff` |  | **Active label color.** Text color for the current workspace. |
| `workspaceLabelHoverColor` | Color | `#ffffffff` |  | **Hover label color.** Text color for the workspace under the pointer. |
| `workspaceLabelBackground` | Color | `#00000000` |  | **Label background.** Color behind the label text. |
| `workspaceLabelPadding` | Int | `4` | 0 to 24 | **Label padding.** Space between the text and the edge of its background. Pixels. |
| `workspaceLabelRounding` | Int | `6` | 0 to 128 | **Label corners.** Rounds the label background. Pixels. |

### Layout

| Option | Type | Default | Range | Description |
|---|---|---|---|---|
| `panelHeight` | Int | `250` | 1 to 10000 | **Panel height.** Size of the workspace strip. Thumbnails grow with it. Pixels. |
| `workspaceHeight` | Int | `-1` | -1 to 10000 | **Thumbnail height.** Automatic fills the panel. A larger value is limited to the space available. Pixels. `-1`: automatic. |
| `adaptiveHeight` | Bool | `0` | 0 / 1 | **Adaptive height.** Planned: adjust the panel height by itself. Registered but not implemented. |
| `centerAligned` | Bool | `1` | 0 / 1 | **Center the thumbnails.** When off, they start on the left. |
| `onBottom` | Bool | `0` | 0 / 1 | **Panel at the bottom.** Shows the strip at the bottom of the screen. |
| `workspaceMargin` | Int | `12` | 0 to 1000 | **General margin.** Used by every spacing left on automatic. Pixels. |
| `panelPaddingX` | Int | `-1` | -1 to 1000 | **Side margin.** Space at the left and right ends of the strip. Pixels. `-1`: same as margin. |
| `panelPaddingY` | Int | `-1` | -1 to 1000 | **Vertical margin.** Space above and below the thumbnails. Pixels. `-1`: same as margin. |
| `workspaceGap` | Int | `-1` | -1 to 1000 | **Space between workspaces.** Distance between neighboring thumbnails. Pixels. `-1`: same as margin. |
| `overrideGaps` | Bool | `1` | 0 / 1 | **Different gaps while open.** Uses the two values below while the overview is open. Read-only in Studio. |
| `gapsIn` | Int | `20` | 0 to 1000 | **Gap between windows.** While the overview is open. Pixels. Read-only in Studio. |
| `gapsOut` | Int | `60` | 0 to 1000 | **Gap to the screen edges.** While the overview is open. Pixels. Read-only in Studio. |

### Workspaces

| Option | Type | Default | Range | Description |
|---|---|---|---|---|
| `showNewWorkspace` | Bool | `1` | 0 / 1 | **Add a free workspace.** Adds an empty workspace at the end, besides those Hyprland already keeps. If you already see a free one, leave this off. |
| `showEmptyWorkspace` | Bool | `1` | 0 / 1 | **Show empty workspaces.** Fills the gaps in the numbering with empty workspaces. |
| `showSpecialWorkspace` | Bool | `0` | 0 / 1 | **Show the special workspace.** Includes Hyprland's special workspace. |

### Windows and apps

| Option | Type | Default | Range | Description |
|---|---|---|---|---|
| `workspacePerWindow` | Bool | `0` | 0 / 1 | **Spread windows across workspaces.** New windows go to the next workspace of the same monitor with room. Dialogs stay with their app. |
| `workspaceWindowLimit` | Int | `1` | 1 to 100 | **Windows per workspace.** How many windows a workspace takes before the next one is used. Works with the option above on. |
| `workspaceAppRules` | String | `""` | Rules | **Rules per app.** Choose where each app opens. Rules apply even when windows are not spread. |

```lua
hl.config({ plugin = { overview = {
	workspacePerWindow = 1,
	workspaceWindowLimit = 2,
	workspaceAppRules = "org.gnome.Calculator=here;discord=group:Chat;Spotify=group:Chat",
} } })
```

Rules are separated by `;`. Each one is a window class, `=` and one of:

- `own`: each window opens in a free workspace.
- `here`: opens in the workspace you are in, without being separated.
- `group:Name`: opens in the workspace where an app of that group already is, on any monitor. The first one opens in a free workspace.

`hyprctl clients` shows the class of each open window; upper and lower case are the same. Write `;`, `=` and `%` inside a name as `%3B`, `%3D` and `%25`. A rule that is not understood is ignored. [What these options leave alone](features.md#windows-in-their-own-workspace).

### Animations

| Option | Type | Default | Range | Description |
|---|---|---|---|---|
| `overrideAnimSpeed` | Float | `0.0` | 0 to 100 | **General duration.** Used by opening and closing left on automatic. Automatic follows Hyprland. Tenths of a second. `0`: automatic. |
| `animationFade` | Bool | `1` | 0 / 1 | **Fade.** Allows the panel to fade while opening and closing. |
| `animationFadeOpen` | Bool | `1` | 0 / 1 | **Fade when opening.** Needs "Fade" on. |
| `animationFadeClose` | Bool | `1` | 0 / 1 | **Fade when closing.** Needs "Fade" on. |
| `animationOpenSpeed` | Float | `0.0` | 0 to 100 | **Opening duration.** Automatic uses the general duration. Tenths of a second. `0`: automatic. |
| `animationCloseSpeed` | Float | `0.0` | 0 to 100 | **Closing duration.** Automatic uses the general duration. Tenths of a second. `0`: automatic. |
| `animationScrollSpeed` | Float | `0.0` | 0 to 100 | **Scrolling duration.** Automatic uses the general duration. Tenths of a second. `0`: automatic. Applied only on configuration reload. |
| `workspaceExitAnimation` | Bool | `1` | 0 / 1 | **Fade out removed workspaces.** A workspace that disappears fades out. |
| `workspaceExitDuration` | Float | `200.0` | 0 to 2000 | **Removal duration.** Time a removed workspace takes to fade out. Milliseconds. |
| `workspaceEnterAnimation` | Bool | `1` | 0 / 1 | **Fade in new workspaces.** A new workspace fades in. |
| `workspaceEnterDuration` | Float | `200.0` | 0 to 2000 | **Appearance duration.** Time a new workspace takes to fade in. Milliseconds. |
| `workspaceLayoutAnimation` | Bool | `1` | 0 / 1 | **Animate rearranging.** Thumbnails slide to their new positions. |
| `workspaceLayoutDuration` | Float | `200.0` | 0 to 2000 | **Rearranging duration.** Time thumbnails take to reach their new positions. Milliseconds. |
| `workspaceHoverAnimation` | Bool | `1` | 0 / 1 | **Animate hover.** The highlight under the pointer changes gradually. |
| `workspaceHoverDuration` | Float | `150.0` | 0 to 2000 | **Hover duration.** Time the highlight takes to change. Milliseconds. |
| `animationDragSpeed` | Float | `0.0` | 0 to 100 | **Drag duration.** Time of the effects while dragging a window. Automatic follows Hyprland. Tenths of a second. `0`: automatic. Applied only on configuration reload. |
| `dragScaleAnimation` | Bool | `1` | 0 / 1 | **Animate drag size.** A dragged window shrinks gradually over the thumbnails. |
| `dragOpacityAnimation` | Bool | `1` | 0 / 1 | **Animate drag opacity.** The dragged copy fades gradually. |
| `animationBezier` | String | `""` |  | **General curve.** Name of a Hyprland curve. Empty follows Hyprland. |
| `animationOpenBezier` | String | `""` |  | **Opening curve.** Empty uses the general curve. |
| `animationCloseBezier` | String | `""` |  | **Closing curve.** Empty uses the general curve. |
| `animationScrollBezier` | String | `""` |  | **Scrolling curve.** Empty uses the general curve. Applied only on configuration reload. |
| `animationDragBezier` | String | `""` |  | **Drag curve.** Empty follows Hyprland. Applied only on configuration reload. |

### Interactions

| Option | Type | Default | Range | Description |
|---|---|---|---|---|
| `exitOnClick` | Bool | `1` | 0 / 1 | **Close by clicking outside.** A click outside the thumbnails closes the overview. |
| `exitOnSwitch` | Bool | `0` | 0 / 1 | **Close after switching.** Choosing a workspace closes the overview. |
| `exitKey` | String | `"Escape"` |  | **Closing key.** Key that closes the overview. Empty turns it off. |
| `autoDrag` | Bool | `1` | 0 / 1 | **Drag windows from thumbnails.** Press a window in a thumbnail to move it to another workspace. |
| `openOnDrag` | Bool | `0` | 0 / 1 | **Open when dragging a window.** The overview appears as soon as you start moving a window. |
| `switchOnDrop` | Bool | `0` | 0 / 1 | **Follow the dropped window.** Switches to the workspace that received the window. |
| `dragAlpha` | Float | `0.2` | 0 to 1 | **Real window opacity.** Opacity of the full-size window while you drag it over the overview. |
| `dragPreviewScale` | Float | `1.0` | 0.25 to 2 | **Dragged window size.** Size of the copy that follows the pointer. |
| `dragPreviewOpacity` | Float | `0.95` | 0 to 1 | **Dragged window opacity.** Opacity of the copy that follows the pointer. |
| `dragDestinationOpacity` | Float | `0.5` | 0 to 1 | **Destination preview opacity.** Shows how the window will fit in the target workspace. |
| `dragGhostOpacity` | Float | `0.5` | 0 to 1 | **Simple preview opacity.** Used when the exact position cannot be predicted. |
| `workspaceDragEnabled` | Bool | `1` | 0 / 1 | **Reorder workspaces.** Drag a whole workspace to another position or monitor. |
| `workspaceDragThreshold` | Float | `6.0` | 1 to 64 | **Distance to start dragging.** How far the pointer moves before a click becomes a drag. Pixels. |
| `workspaceDragIndicator` | Bool | `1` | 0 / 1 | **Drop position line.** Shows where the workspace will land. |
| `workspaceDragIndicatorWidth` | Float | `4.0` | 1 to 32 | **Drop line width.** Thickness of the drop position line. Pixels. |
| `workspaceDragScale` | Float | `1.0` | 0.25 to 2 | **Dragged workspace size.** Size of the copy that follows the pointer. |
| `workspaceDragOpacity` | Float | `0.95` | 0 to 1 | **Dragged workspace opacity.** Opacity of the copy that follows the pointer. |
| `workspaceDragSourceOpacity` | Float | `0.25` | 0 to 1 | **Origin opacity.** Opacity of the workspace left in place while you drag it. |
| `autoScroll` | Bool | `1` | 0 / 1 | **Scroll at the edges.** The strip moves when the pointer rests near an end. |
| `autoScrollSpeed` | Float | `600.0` | 0 to 4000 | **Edge scroll speed.** Top speed of the strip. |
| `autoScrollEdgeSize` | Int | `100` | 0 to 10000 | **Edge zone.** Width of the area that scrolls during a drag. Hovering uses at most 24 px. Pixels. |
| `autoScrollAcceleration` | Bool | `1` | 0 / 1 | **Gradual acceleration.** Scrolls faster the closer the pointer is to the end. |
| `scrollSensitivity` | Float | `2.0` | 0 to 20 | **Wheel sensitivity.** How far the strip moves with each wheel step. |
| `scrollReverse` | Bool | `0` | 0 / 1 | **Reverse scrolling.** Swaps the direction of the horizontal scrolling. |
| `swipeSensitivity` | Float | `2.0` | 0 to 20 | **Swipe sensitivity.** How far the strip moves with a horizontal swipe. |
| `disableGestures` | Bool | `1` | 0 / 1 | **Turn off gestures.** Ignores touchpad gestures. |
| `reverseSwipe` | Bool | `0` | 0 / 1 | **Reverse the opening gesture.** Swaps the direction that opens the overview. |

### Monitors

| Option | Type | Default | Range | Description |
|---|---|---|---|---|
| `reservedArea` | Int | `0` | 0 to 1000 | **Edge offset.** Extra space between the screen edge and the thumbnails. Pixels. Read-only in Studio. |
| `drawActiveWorkspace` | Bool | `1` | 0 / 1 | **Show the current workspace.** When off, the place of the current workspace stays empty. |
| `affectStrut` | Bool | `1` | 0 / 1 | **Make room for the panel.** Windows shrink so the strip does not cover them. Read-only in Studio. |
| `scaleDesktop` | Bool | `0` | 0 / 1 | **Scale down the desktop.** Shrinks the whole desktop. Only works with "Make room for the panel" off. |
| `hideBackgroundLayers` | Bool | `0` | 0 / 1 | **Hide the wallpaper.** Thumbnails show only the windows, without the wallpaper. |
| `hideTopLayers` | Bool | `0` | 0 / 1 | **Hide bars.** Leaves panels and bars out of the thumbnails. |
| `hideOverlayLayers` | Bool | `0` | 0 / 1 | **Hide notifications and overlays.** Leaves items that float above everything out of the thumbnails. |
| `hideRealLayers` | Bool | `1` | 0 / 1 | **Hide bars while open.** Bars and notifications leave the screen while the overview is open. |

### Performance

| Option | Type | Default | Range | Description |
|---|---|---|---|---|
| `disableBlur` | Bool | `0` | 0 / 1 | **Turn off blur.** Lighter on the graphics card. |

## Dependencies

- `scaleDesktop` requires `affectStrut` disabled.
- `overrideGaps` requires `affectStrut`.
