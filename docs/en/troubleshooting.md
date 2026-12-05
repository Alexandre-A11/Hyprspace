# Troubleshooting

[English](../en/troubleshooting.md) · [Português (Brasil)](../pt-BR/troubleshooting.md) · [README](../../README.md)

Check compositor version and loaded plugins. ABI errors require rebuilding against matching headers. If Lua options become unknown after swapping libraries, restore the previous configuration and restart the session. Remove personal data before sharing logs. Render statistics are not FPS.

```bash
hyprctl version
hyprctl plugin list
hyprctl configerrors
hyprctl -j hyprspace stats
```
