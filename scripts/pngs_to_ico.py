#!/usr/bin/env python3
"""Pack PNG representations into a Windows ICO without image dependencies."""

import argparse
import struct
from pathlib import Path


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("pngs", nargs="+", type=Path)
    args = parser.parse_args()

    images = []
    for png in args.pngs:
        size = int(png.stem.rsplit("-", 1)[-1])
        images.append((size, png.read_bytes()))

    header_size = 6 + 16 * len(images)
    offset = header_size
    directory = []
    payload = []
    for size, data in images:
        dimension = 0 if size >= 256 else size
        directory.append(
            struct.pack(
                "<BBBBHHII",
                dimension,
                dimension,
                0,
                0,
                1,
                32,
                len(data),
                offset,
            )
        )
        payload.append(data)
        offset += len(data)

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_bytes(
        struct.pack("<HHH", 0, 1, len(images))
        + b"".join(directory)
        + b"".join(payload)
    )


if __name__ == "__main__":
    main()
