# Troubleshooting

[English](../en/troubleshooting.md) · [Português (Brasil)](../pt-BR/troubleshooting.md) · [README](../../README.md)

## Plugin

Check compositor version and loaded plugins. ABI errors require rebuilding against matching headers. If Lua options become unknown after swapping libraries, restore the previous configuration and restart the session. Remove personal data before sharing logs. Render statistics are not FPS.

```bash
hyprctl version
hyprctl plugin list
hyprctl configerrors
hyprctl -j hyprspace stats
```

`hyprctl dispatch overview:toggle` fails with the Lua configuration. Use `hyprctl eval 'hl.plugin.overview.toggle("all")'`.

## Horizon Studio

| What you see | What to do |
|---|---|
| Values are not read | Check that the plugin is loaded in the session where Studio runs. |
| **Save** is not offered | Add the loading line described in the [Studio guide](studio.md#keeping-changes-after-a-restart), reload Hyprland and refresh Studio. |
| Saved, but a different value is active | Another file sets the same option later. Load the Studio file last. |
| The Studio file was edited by hand | Studio does not overwrite it. Restore a backup in **Profiles & backups**. |
| Something looks wrong after applying | Choose **Undo**, or reload Hyprland to discard session changes. |
