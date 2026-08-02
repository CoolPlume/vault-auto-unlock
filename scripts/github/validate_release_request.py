#!/usr/bin/env python3
"""Validate the metadata invariants for an official GitHub Draft Release."""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path


SCRIPT_DIRECTORY = Path(__file__).resolve().parents[1]
if str(SCRIPT_DIRECTORY) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIRECTORY))

from release_metadata import MetadataError, ReleaseMetadata, load_metadata  # noqa: E402


PUBLISH_DATE_PATTERN = re.compile(r"^[0-9]{8}$")


def github_outputs(metadata: ReleaseMetadata) -> dict[str, str]:
    # Keep this list explicit: these are the only names a release workflow may use.
    return {
        "product_name": metadata.product_name,
        "semantic_version": metadata.semantic_version,
        "publish_date": metadata.publish_date,
        "tag": metadata.git_tag,
        "title": metadata.display_version,
        "windows_asset_name": metadata.windows_asset_name,
        "macos_asset_name": metadata.macos_asset_name,
        "windows_sbom_name": (
            f"{metadata.executable_name}-Windows-x64-"
            f"{metadata.asset_stem}.spdx.json"
        ),
        "macos_sbom_name": (
            f"{metadata.executable_name}-macOS-arm64-"
            f"{metadata.asset_stem}.spdx.json"
        ),
    }


def validate_release_notes(path: Path, expected_heading: str) -> None:
    try:
        first_line = path.read_text(encoding="utf-8").splitlines()[0]
    except (OSError, IndexError) as error:
        raise MetadataError(f"cannot read release notes heading: {error}") from error
    if first_line != expected_heading:
        raise MetadataError(
            "release notes heading does not match release metadata: "
            f"{first_line!r} != {expected_heading!r}"
        )


def write_github_output(path: Path, values: dict[str, str]) -> None:
    with path.open("a", encoding="utf-8", newline="\n") as stream:
        for name, value in values.items():
            if "\n" in value or "\r" in value:
                raise MetadataError(f"GitHub output {name} must be one line")
            stream.write(f"{name}={value}\n")


def parse_args() -> argparse.Namespace:
    repository_root = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--metadata",
        type=Path,
        default=repository_root / "release" / "release.json",
    )
    parser.add_argument(
        "--release-notes",
        type=Path,
        default=repository_root / "release" / "RELEASE_NOTES.md",
    )
    parser.add_argument("--expected-publish-date", required=True)
    parser.add_argument("--github-ref-type", choices=("branch", "tag"))
    parser.add_argument("--github-ref-name")
    parser.add_argument("--github-repository")
    parser.add_argument("--default-branch")
    parser.add_argument("--github-output", type=Path)
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    try:
        metadata = load_metadata(args.metadata)
        if PUBLISH_DATE_PATTERN.fullmatch(args.expected_publish_date) is None:
            raise MetadataError("expected Publish Date must use YYYYMMDD")
        if metadata.publish_date != args.expected_publish_date:
            raise MetadataError(
                "release Publish Date does not match the intended Asia/Shanghai "
                f"Publish date: {metadata.publish_date} != "
                f"{args.expected_publish_date}"
            )
        if bool(args.github_ref_type) != bool(args.github_ref_name):
            raise MetadataError(
                "github-ref-type and github-ref-name must be supplied together"
            )
        if args.github_ref_type is not None:
            # Draft creation must never create the release tag as a side effect.
            # A human creates the canonical tag before dispatching this workflow;
            # the Draft then proves which immutable source it was built from.
            if args.github_ref_type != "tag":
                raise MetadataError(
                    "official release workflow must run from the canonical tag, "
                    f"not {args.github_ref_type}: {args.github_ref_name}"
                )
            if args.github_ref_name != metadata.git_tag:
                raise MetadataError(
                    "workflow tag does not match release metadata: "
                    f"{args.github_ref_name} != {metadata.git_tag}"
                )
        if args.github_repository is not None:
            repository_parts = args.github_repository.split("/")
            if (
                len(repository_parts) != 2
                or repository_parts[1] != metadata.repository_name
            ):
                raise MetadataError(
                    "GitHub repository does not match release metadata: "
                    f"{args.github_repository}"
                )

        values = github_outputs(metadata)
        validate_release_notes(
            args.release_notes,
            f"# {metadata.product_name} {metadata.display_version}",
        )
        if args.github_output is not None:
            write_github_output(args.github_output, values)
    except MetadataError as error:
        print(f"release request error: {error}", file=sys.stderr)
        return 2

    print(json.dumps(values, ensure_ascii=False, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
