<div align="center">

**English** · [Português (Brasil)](README.pt-BR.md)

<img src="assets/brand/banner-en.svg" alt="Hyprspace" width="100%">

[![License: GPL v2](https://img.shields.io/badge/license-GPL--2.0-blue)](LICENSE)

</div>

## About

An independent fork of [the original Hyprspace](https://github.com/KZDKM/Hyprspace), focused on dynamic workspace management inspired by Niri.

## Features

- Independent dynamic workspaces per monitor, with automatic compaction.
- Live window previews.
- Window dragging and workspace reordering and transfer across monitors.
- Customizable appearance, rounded corners and animations.
- Event-driven redraws.
- Optional [placement of new windows](docs/en/features.md#windows-in-their-own-workspace) across workspaces, with a limit and rules per app.
- Optional settings application with preview, saving and profiles.

## Compatibility and installation

Validated locally on Hyprland 0.57.2 only. Other versions and installation methods still require validation. Plugins must be built against headers compatible with the installed compositor version.

Manual compilation uses `make all` in the repository root, with Hyprland development dependencies installed. Do not load the library alongside another Hyprspace version. See the guides below.

## Horizon Studio

<img src="assets/studio/overview-en.png" alt="Horizon Studio settings window" width="100%">

An optional Qt 6 application in English and Brazilian Portuguese. It changes nothing until you apply, never edits your configuration and keeps backups of what it saves. [Studio guide](docs/en/studio.md).

## Credits and license

Based on Hyprspace by [KZDKM](https://github.com/KZDKM) and contributors. This fork contains independent modifications and is not an official upstream release. Distributed under the [original GPL-2.0 license](LICENSE).

## Documentation

[installation](docs/en/installation.md) · [studio](docs/en/studio.md) · [configuration](docs/en/configuration.md) · [features](docs/en/features.md) · [troubleshooting](docs/en/troubleshooting.md) · [changelog](docs/en/changelog.md) · [roadmap](docs/en/roadmap.md)
