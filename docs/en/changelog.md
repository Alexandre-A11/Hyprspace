# Changelog

[English](../en/changelog.md) · [Português (Brasil)](../pt-BR/changelog.md) · [README](../../README.md)

## V11.1

- New option to spread windows across workspaces, one per workspace or up to a limit you choose, and rules per app: apart, where you are, or together with a group of apps. Off by default. [How it works](features.md#windows-in-their-own-workspace).
- Horizon Studio has a page for them, choosing among the apps open now.
- Horizon Studio can be [installed](installation.md#horizon-studio) with a menu entry and icon, and opened with a key.
- 109 options described, 79 editable in Studio.

## V11

Adds [Horizon Studio](studio.md), an optional settings application in English and Brazilian Portuguese:

- 106 options described, 76 editable, with search and a simulated preview.
- Draft, review, apply to the session, undo and save, checking every value after writing.
- Saved settings in a separate file, with backups. Your configuration is never edited.
- Named profiles with validated import and export.

The plugin includes the V10.4 changes below. Configuration options are documented one by one, and the documented command line for the overview was corrected.

## V10.4.1

Live changes to thumbnail spacing, size, alignment, labels and workspace visibility now request a layout refresh. With a static desktop, applying and undoing these changes can finish the transition without moving the pointer. Hyprland recalculates layouts on all outputs when these settings change.

## V10.4

- Hovering near the left or right edge of the strip reveals clipped thumbnails, without a drag.
- The plugin can be unloaded cleanly and reports its version.
- Meson builds only the plugin sources.

## V10

Event-driven redraw, surface tracking and bounded rounded-corner cache. Local functional validation; dynamic performance gains inconclusive.

## V9

Visual customization, animations, live previews, workspace reordering and transfer.
