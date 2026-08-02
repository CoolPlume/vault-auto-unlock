#!/usr/bin/env python3
"""Generate a deterministic SHA256SUMS file for named release assets."""

from __future__ import annotations

import argparse
import hashlib
from pathlib import Path


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("assets", nargs="+", type=Path)
    args = parser.parse_args()

    output = args.output.resolve()
    assets = sorted((asset.resolve() for asset in args.assets), key=lambda p: p.name)
    if len({asset.name for asset in assets}) != len(assets):
        parser.error("asset basenames must be unique")
    if output in assets:
        parser.error("output must not also be an input asset")
    for asset in assets:
        if not asset.is_file():
            parser.error(f"asset is not a regular file: {asset}")

    content = "".join(f"{sha256(asset)}  {asset.name}\n" for asset in assets)
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("w", encoding="utf-8", newline="\n") as stream:
        stream.write(content)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
