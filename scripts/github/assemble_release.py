#!/usr/bin/env python3
"""Validate the exact official asset set and create its SHA-256 manifest."""

from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path


SCRIPT_DIRECTORY = Path(__file__).resolve().parents[1]
if str(SCRIPT_DIRECTORY) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIRECTORY))

from release_metadata import MetadataError, ReleaseMetadata, load_metadata  # noqa: E402


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def expected_names(metadata: ReleaseMetadata) -> set[str]:
    stem = metadata.asset_stem
    return {
        metadata.windows_asset_name,
        metadata.macos_asset_name,
        f"{metadata.executable_name}-Windows-x64-{stem}.spdx.json",
        f"{metadata.executable_name}-macOS-arm64-{stem}.spdx.json",
    }


def validate_sbom(
    path: Path, metadata: ReleaseMetadata, platform: str
) -> None:
    try:
        document = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        raise MetadataError(f"cannot read {platform} SPDX SBOM: {error}") from error
    expected_name = (
        f"{metadata.executable_name}-{platform}-{metadata.asset_stem}.spdx.json"
    )
    if document.get("spdxVersion") != "SPDX-2.3":
        raise MetadataError(f"{path.name} is not SPDX-2.3")
    if document.get("name") != expected_name.removesuffix(".spdx.json"):
        raise MetadataError(f"{path.name} has an unexpected SPDX document name")
    packages = document.get("packages")
    if not isinstance(packages, list) or not packages:
        raise MetadataError(f"{path.name} has no SPDX package")
    application = packages[0]
    if (
        application.get("name") != metadata.product_name
        or application.get("versionInfo") != metadata.semantic_version
    ):
        raise MetadataError(f"{path.name} does not match release metadata")


def write_checksums(directory: Path, names: set[str]) -> Path:
    checksum_path = directory / "SHA256SUMS.txt"
    with checksum_path.open("w", encoding="utf-8", newline="\n") as stream:
        for name in sorted(names):
            stream.write(f"{sha256(directory / name)}  {name}\n")
    return checksum_path


def parse_args() -> argparse.Namespace:
    repository_root = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser()
    parser.add_argument("--input-dir", type=Path, required=True)
    parser.add_argument(
        "--metadata",
        type=Path,
        default=repository_root / "release" / "release.json",
    )
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    try:
        metadata = load_metadata(args.metadata)
        directory = args.input_dir.resolve()
        if not directory.is_dir():
            raise MetadataError(f"release input directory is missing: {directory}")
        names = expected_names(metadata)
        actual = {path.name for path in directory.iterdir() if path.is_file()}
        if actual != names:
            missing = sorted(names - actual)
            unexpected = sorted(actual - names)
            raise MetadataError(
                "release input directory does not contain the exact four official "
                f"assets (missing={missing}, unexpected={unexpected})"
            )
        for name in names:
            if not (directory / name).is_file():
                raise MetadataError(f"release asset is not a regular file: {name}")

        validate_sbom(
            directory
            / (
                f"{metadata.executable_name}-Windows-x64-"
                f"{metadata.asset_stem}.spdx.json"
            ),
            metadata,
            "Windows-x64",
        )
        validate_sbom(
            directory
            / (
                f"{metadata.executable_name}-macOS-arm64-"
                f"{metadata.asset_stem}.spdx.json"
            ),
            metadata,
            "macOS-arm64",
        )
        checksum_path = write_checksums(directory, names)
    except (MetadataError, OSError) as error:
        print(f"release bundle error: {error}", file=sys.stderr)
        return 2

    print(checksum_path)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
