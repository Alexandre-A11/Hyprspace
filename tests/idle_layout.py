"""Compare full-output PNG captures of a static fixture, without connecting to IPC."""

import argparse
from pathlib import Path

from PIL import Image, ImageChops


def compare(directory: Path, name: str) -> list[str]:
    def load(suffix):
        with Image.open(directory / f"{name}{suffix}.png") as source:
            return source.convert("RGB")

    before, idle, moved, undo, after = map(load, ("-base", "-idle", "", "-undo", "-after"))
    if any(im.size != before.size for im in (idle, moved, undo, after)):
        return ["output size changed"]

    errors = []
    if not ImageChops.difference(before, moved).getbbox():
        errors.append("no visible effect even after input")
    if ImageChops.difference(idle, moved).getbbox():
        errors.append("apply changed after input")
    if ImageChops.difference(before, undo).getbbox():
        errors.append("undo did not restore the original frame at rest")
    if ImageChops.difference(before, after).getbbox():
        errors.append("undo did not restore the original frame after input")
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("names", nargs="+", help="one or more capture prefixes")
    args = parser.parse_args()
    failed = 0
    for name in args.names:
        errors = compare(args.directory, name)
        if errors:
            failed += 1
            print(name, *errors, sep=" | ")
    print(f"{len(args.names)} cases, {failed} failed")
    return int(failed != 0)


if __name__ == "__main__":
    raise SystemExit(main())
