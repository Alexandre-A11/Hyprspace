# Roadmap

[English](../en/roadmap.md) · [Português (Brasil)](../pt-BR/roadmap.md) · [README](../../README.md)

## Done in V11

| Stage | Result |
|---|---|
| Session editing | Draft, review, apply, undo and detection of outside changes |
| Saving | Separate file, exact backups, atomic writes and verified restoration |
| Interface | [Horizon Preferences](horizon-ux.md), simulated preview, search, keyboard, light and dark themes, two languages |
| Profiles | Versioned files, validated import, export and recovery |
| Window placement (V11.1) | New windows spread across workspaces, with a limit and rules per app |

## Next

| Area | Goal |
|---|---|
| Plugin stability | Repeatable checks for dragging, cancellation, workspace order, distant workspace IDs and several monitors |
| Plugin performance | Measure CPU, GPU, memory and frame intervals before optimizing. Require a reproducible gain without functional regression |
| Colors and themes | Edit colors without replacing dynamic theme expressions, such as those from Noctalia |
| Layout options | Edit reserved area and gaps safely |
| Shortcuts | Edit key bindings with conflict detection |
| Diagnostics | Optional monitoring, off by default, with measured overhead. Redraw counts are never presented as displayed frames |
| Accessibility | Validate with a real screen reader and reduce the cost of the preview while dragging |

There are no dates. Each item needs functional validation before release.
