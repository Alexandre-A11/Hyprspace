# Configuração

[English](../en/configuration.md) · [Português (Brasil)](../pt-BR/configuration.md) · [README](../../README.pt-BR.md)

Opções registradas em `plugin.overview`. Valores padrão extraídos de `src/Globals.hpp`; não são um perfil recomendado. Cores abaixo usam componentes RGBA normalizados do código. Inteiros podem representar flags. A semântica completa de alguns modos ainda requer revisão.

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

| Opção | Tipo | Padrão |
|---|---|---|
| `panelColor` | Color | `CHyprColor(0, 0, 0, 0).getAsHex()` |
| `panelBorderColor` | Color | `CHyprColor(0, 0, 0, 0).getAsHex()` |
| `workspaceActiveBackground` | Color | `CHyprColor(0, 0, 0, 0.25).getAsHex()` |
| `workspaceInactiveBackground` | Color | `CHyprColor(0, 0, 0, 0.5).getAsHex()` |
| `workspaceActiveBorder` | Color | `CHyprColor(1, 1, 1, 0.25).getAsHex()` |
| `workspaceInactiveBorder` | Color | `CHyprColor(1, 1, 1, 0).getAsHex()` |
| `panelHeight` | Int | `250` |
| `panelBorderWidth` | Int | `2` |
| `workspaceMargin` | Int | `12` |
| `panelPaddingX` | Int | `-1` |
| `panelPaddingY` | Int | `-1` |
| `workspaceGap` | Int | `-1` |
| `workspaceHeight` | Int | `-1` |
| `workspaceBorderSize` | Int | `1` |
| `workspaceRounding` | Int | `12` |
| `windowRounding` | Int | `6` |
| `panelRounding` | Int | `0` |
| `workspaceActiveBorderSize` | Int | `-1` |
| `workspaceInactiveBorderSize` | Int | `-1` |
| `workspaceDragEnabled` | Int | `1` |
| `workspaceDragThreshold` | Float | `6.0` |
| `workspaceDragIndicator` | Int | `1` |
| `workspaceDragIndicatorWidth` | Float | `4.0` |
| `workspaceDragScale` | Float | `1.0` |
| `workspaceDragOpacity` | Float | `0.95` |
| `workspaceDragSourceOpacity` | Float | `0.25` |
| `workspaceExitAnimation` | Int | `1` |
| `workspaceExitDuration` | Float | `200.0` |
| `workspaceEnterAnimation` | Int | `1` |
| `workspaceEnterDuration` | Float | `200.0` |
| `workspaceLayoutAnimation` | Int | `1` |
| `workspaceLayoutDuration` | Float | `200.0` |
| `workspaceHoverAnimation` | Int | `1` |
| `workspaceHoverDuration` | Float | `150.0` |
| `workspaceHoverBorderSize` | Int | `3` |
| `workspaceHoverBorder` | Color | `CHyprColor(1, 1, 1, 1).getAsHex()` |
| `workspaceHoverBackground` | Color | `CHyprColor(0, 0, 0, 0).getAsHex()` |
| `panelOpacity` | Float | `1.0` |
| `workspaceWallpaperOpacity` | Float | `1.0` |
| `workspaceWindowOpacity` | Float | `1.0` |
| `workspaceActiveOverlay` | Color | `CHyprColor(0, 0, 0, 0).getAsHex()` |
| `workspaceInactiveOverlay` | Color | `CHyprColor(0, 0, 0, 0).getAsHex()` |
| `workspaceHoverOverlay` | Color | `CHyprColor(0, 0, 0, 0).getAsHex()` |
| `workspaceLabelMode` | Int | `0` |
| `workspaceLabelPosition` | Int | `2` |
| `workspaceLabelFontSize` | Int | `14` |
| `workspaceLabelFontFamily` | String | `""` |
| `workspaceLabelColor` | Color | `CHyprColor(1, 1, 1, 1).getAsHex()` |
| `workspaceLabelActiveColor` | Color | `CHyprColor(1, 1, 1, 1).getAsHex()` |
| `workspaceLabelHoverColor` | Color | `CHyprColor(1, 1, 1, 1).getAsHex()` |
| `workspaceLabelBackground` | Color | `CHyprColor(0, 0, 0, 0).getAsHex()` |
| `workspaceLabelPadding` | Int | `4` |
| `workspaceLabelRounding` | Int | `6` |
| `reservedArea` | Int | `0` |
| `adaptiveHeight` | Int | `0` |
| `centerAligned` | Int | `1` |
| `onBottom` | Int | `0` |
| `hideBackgroundLayers` | Int | `0` |
| `hideTopLayers` | Int | `0` |
| `hideOverlayLayers` | Int | `0` |
| `drawActiveWorkspace` | Int | `1` |
| `hideRealLayers` | Int | `1` |
| `affectStrut` | Int | `1` |
| `scaleDesktop` | Int | `0` |
| `overrideGaps` | Int | `1` |
| `gapsIn` | Int | `20` |
| `gapsOut` | Int | `60` |
| `autoDrag` | Int | `1` |
| `openOnDrag` | Int | `0` |
| `autoScroll` | Int | `1` |
| `autoScrollSpeed` | Float | `600.0` |
| `autoScrollEdgeSize` | Int | `100` |
| `autoScrollAcceleration` | Int | `1` |
| `scrollSensitivity` | Float | `2.0` |
| `swipeSensitivity` | Float | `2.0` |
| `scrollReverse` | Int | `0` |
| `exitOnClick` | Int | `1` |
| `switchOnDrop` | Int | `0` |
| `exitOnSwitch` | Int | `0` |
| `showNewWorkspace` | Int | `1` |
| `showEmptyWorkspace` | Int | `1` |
| `showSpecialWorkspace` | Int | `0` |
| `disableGestures` | Int | `1` |
| `reverseSwipe` | Int | `0` |
| `disableBlur` | Int | `0` |
| `overrideAnimSpeed` | Float | `0.0` |
| `animationFade` | Int | `1` |
| `animationFadeOpen` | Int | `1` |
| `animationFadeClose` | Int | `1` |
| `animationOpenSpeed` | Float | `0.0` |
| `animationCloseSpeed` | Float | `0.0` |
| `animationScrollSpeed` | Float | `0.0` |
| `animationDragSpeed` | Float | `0.0` |
| `animationBezier` | String | `""` |
| `animationOpenBezier` | String | `""` |
| `animationCloseBezier` | String | `""` |
| `animationScrollBezier` | String | `""` |
| `animationDragBezier` | String | `""` |
| `dragAlpha` | Float | `0.2` |
| `dragPreviewScale` | Float | `1.0` |
| `dragPreviewOpacity` | Float | `0.95` |
| `dragDestinationOpacity` | Float | `0.50` |
| `dragGhostOpacity` | Float | `0.50` |
| `dragScaleAnimation` | Int | `1` |
| `dragOpacityAnimation` | Int | `1` |
| `exitKey` | String | `"Escape"` |

`adaptiveHeight`: não implementada. `onBottom`: há usos no código, mas também TODO; não homologada separadamente. `scaleDesktop` depende de `affectStrut` desativado. `overrideGaps` depende de `affectStrut`. Os raios são limitados a 0–128; tamanho da fonte a 8–48. Durações de entrada, saída, layout e hover são em milissegundos.
