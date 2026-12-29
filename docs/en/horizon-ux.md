# Horizon Studio · V11.3 visual decision

[Português (Brasil)](../pt-BR/horizon-ux.md) · [Roadmap](roadmap.md)

**Official direction approved on 2026-12-13 · A — Horizon Preferences.** Approval covers identity, structure and navigation. The implementation was approved on 2026-12-28, with the limits listed in the [Studio guide](studio.md#limits). Significant changes require justification and renewed visual review.

## Implementation reference

[Preferences.qml](../../prototypes/studio/Preferences.qml) at `62d0009` is the reference. Run `qml6 prototypes/studio/Preferences.qml` from the root with Qt Quick Controls. Select EN, use Ctrl+K for “transparência” or “opacity”, Escape to leave and Advanced → Keys for technical details. Choose **Try an example**, review, simulate and undo.

Keep category navigation on the left, global search at the top, a compact interactive strip above settings, rows with descriptions and aligned controls, a fixed action footer and full-width review. Support light and dark themes and optional Noctalia colors. Avoid repeated cards and reveal advanced details on demand. Proposal B stays archived in `Workspace.qml` without further development, alternate mode or hybrid navigation.

In V11.3 C, QML pages handle composition and navigation. Reusable components receive values and emit intents. The model exposes the catalog and states from the backend, which owns validation, drafts, IPC and recovery. Keep mock lists and rules out of production. In V11.3 D the preview stays in A’s integrated strip.

Eight local examples demonstrate controls and drafts. Ranges, simplified label mode, margin, dimensions, colors and windows are illustrative. No desktop reads, IPC, file writes, external theme or real recovery. Undo returns to the start of the simulation. Examples are independent of live acceptance batches.

## References and decisions

| Source | Decision and rationale |
|---|---|
| Refero · [Linear](https://refero.design/pages/068eb844-e9aa-4d77-8caa-fd08bec6d252) and [Missive](https://refero.design/pages/b68eb3ef-8d35-4403-b6cc-aea2f84f1e0d) | A groups rows with inline help and global search so people can find options without knowing their section. |
| Refero · [Rise](https://refero.design/pages/23dad935-e5a0-4b4f-8da6-02f9f3894327) | Highlight the active category and align each control with its help text to support scanning without cards. |
| Refero · [Raycast](https://refero.design/pages/16615fbc-f618-472a-a517-0453cf9c449a) | Place shortcuts beside actions to teach keyboard use in context. |
| Refero · [Vimeo](https://refero.design/pages/ea70ca5b-e8a8-4167-b812-15ec0a3bc824) and [Linktree](https://refero.design/flows/12397) | In the archived study, B keeps results beside controls to compare changes without switching screens. |
| Refero · [Linear](https://refero.design/flows/6689), [Typeform](https://refero.design/flows/5588) and [Zendesk](https://refero.design/pages/a2a05629-e777-408f-a92f-37c11b3b7f34) | Immediate preview, explicit review and confirmation before losing work on exit. Exit confirmation remains a production requirement. |
| Linear, Raycast and Notion styles on Refero | Use lightness for dark surface hierarchy, compact actions and a neutral light background. Keep Horizon branding and reserve emphasis for selection, focus and the main action. |
| Additional documentation from [Apple](https://support.apple.com/guide/imac/system-settings-apda966cb8af/2025/mac/26), [GNOME](https://help.gnome.org/gnome-help/look-background.html.pt) and [KDE](https://docs.kde.org/trunk_kf6/en/systemsettings/systemsettings/modules.html) | Global search, theme choice and distinct default, discard and apply actions reduce scope errors. |

## Implementation contract

- Use the typed schema as the single source. Provide name, description, dependencies, units, special values, default, current and draft for each key in both languages. Reveal keys in Advanced. Match synonyms and ignore accents. Use selectors for enums, switches for booleans, exact fields with sliders for ranges and swatches for colors. Preserve Lua expressions.
- Study HorizonTheme.qml, StudioConcept.qml controls and HorizonPreview.qml for reuse. Reference font Noto Sans, validate Inter with fallback. Heading 24, body 14, help 13, caption 12 logical pixels. Base unit 4, gaps 8/12/16, radius 8. Neutral base and panel, thin separators, lavender on dark and violet on light. Simple icons with accessible names. Differentiate selection, hover, press, focus and disabled states. Optionally accept Noctalia semantic roles, check contrast and fall back to the local palette when needed.
- Derive the preview strip only from draft and known geometry. Compute scale and bounds per monitor. Render on demand, suspend when hidden and use synthetic windows. Keyboard and pointer selection open the same control. Compare height, margin, position and opacity against the plugin on two monitors. Document differences and label unsupported effects. Navigation must never trigger IPC.
- Individual and global defaults create reviewable drafts. Discard returns to current values. Show before and after, destination and count. Require separate actions for applying to a session and saving to a file. Block duplicates while pending. On conflict or uncertain reads, identify keys, stop writing and reread before offering recovery. Show errors with text and icons. Verify undo against the original baseline and protect pending operations on close.

## Permanent acceptance criteria

1. A person unfamiliar with Lua can find opacity by category and synonym, edit, review, discard, reset and undo without help. Record errors and hesitation. Require completion of every task and correct identification of the destination before confirmation.
2. Check four screens in both languages and themes at 850×600, 944×1034, 1280×720 and 1920×1080 at 100%, 125% and 150%. Zero clipping, overlap or inaccessible controls. Ordered Tab and Shift+Tab, visible focus, Enter/Space, Escape, Ctrl+K and screen reader. Minimum contrast 4.5 to 1 for ordinary text and 3 to 1 for essential elements.
3. Run `qmltestrunner -input prototypes/studio/tests` with QT_QPA_PLATFORM=offscreen and each QT_SCALE_FACTOR. The test covers each proposal's initial theme, text bounds, search and local state. Visual inspection, switched themes, full keyboard and Wayland remain mandatory.
4. Compare with the same build without preview in three 60 s runs. Require zero preview IPC writes, zero periodic idle repaints, no sustained memory growth and no CPU or p95 frame time regression beyond baseline variation. Repeat backend tests, verify reversal and hashes and obtain separate visual and functional acceptance.
