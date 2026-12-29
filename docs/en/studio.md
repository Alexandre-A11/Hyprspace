# Horizon Studio

[English](../en/studio.md) · [Português (Brasil)](../pt-BR/studio.md) · [README](../../README.md)

<img src="../../assets/studio/overview-en.png" alt="Horizon Studio showing the simulated preview and the most used settings" width="100%">

An optional Qt 6 application that adjusts Hyprspace while you see a simulated preview. It is built separately and the plugin does not need it. [Build instructions](installation.md#horizon-studio).

## Changing settings

1. Change a value. It becomes a **draft** and nothing reaches Hyprland yet.
2. **Review** lists every change, before and after. Leave out what you do not want.
3. **Apply to this session** writes the values and reads them back. **Undo** returns to the originals.
4. **Save** keeps them after a restart. It needs the line below.

Search with Ctrl+K, in English or Portuguese. Everything works from the keyboard.

## Keeping changes after a restart

Studio never edits your configuration. Add this line at the end of `hyprland.lua`, after Hyprspace is configured, then reload Hyprland:

```lua
pcall(require, "horizon-studio")
```

Saved values live in their own file, `horizon-studio.lua`, and take priority over your configuration. In **Profiles & backups** you can remove one to hand control back to your configuration, or restore an earlier backup. [How saving works](../../settings/docs/V11.2B-persistence.md).

## Profiles

A profile keeps the active values of every editable setting under a name. Using one prepares a draft for review. Profiles can be exported and imported; a file with any problem is refused and changes nothing. [Profile details and file format](../../settings/docs/V11.4-profiles.md).

## Limits

- Studio edits 76 of the 106 options. Colors, text, layout reservations and options that need a reload are shown but read-only, so theme colors and Lua expressions are not replaced.
- The preview is simulated. It does not show blur, animations, dragging or color overlays.
- Session changes last until Hyprland reloads its configuration.
- Tested only on Hyprland 0.57.2 with the Lua configuration and Qt 6.12.1.
- Not tested with a screen reader. Dragging a slider with the preview visible used about twice the CPU of the same screen without it.
