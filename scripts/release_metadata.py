#!/usr/bin/env python3
"""Validate and render the canonical Vault Auto Unlock release metadata."""

from __future__ import annotations

import argparse
import datetime as dt
import json
import re
import sys
from dataclasses import dataclass
from pathlib import Path
from xml.sax.saxutils import escape as xml_escape


SEMVER_PATTERN = re.compile(r"^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)$")
DATE_PATTERN = re.compile(r"^[0-9]{8}$")
IDENTIFIER_PATTERN = re.compile(r"^[A-Za-z][A-Za-z0-9]*$")
BUNDLE_ID_PATTERN = re.compile(r"^[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)+$")


class MetadataError(ValueError):
    pass


@dataclass(frozen=True)
class ReleaseMetadata:
    product_name: str
    executable_name: str
    bundle_identifier: str
    repository_name: str
    semantic_version: str
    publish_date: str
    build_sequence: int

    @property
    def semver_parts(self) -> tuple[int, int, int]:
        match = SEMVER_PATTERN.fullmatch(self.semantic_version)
        if match is None:
            raise MetadataError("semanticVersion must be an x.y.z semantic version")
        return tuple(int(value) for value in match.groups())  # type: ignore[return-value]

    @property
    def display_version(self) -> str:
        return f"{self.publish_date} ({self.semantic_version})"

    @property
    def git_tag(self) -> str:
        return f"v{self.semantic_version}"

    @property
    def mac_build_version(self) -> str:
        if self.build_sequence == 0:
            return self.publish_date
        return f"{self.publish_date}.{self.build_sequence}"

    @property
    def windows_file_version(self) -> str:
        major, minor, patch = self.semver_parts
        return f"{major}.{minor}.{patch}.{self.build_sequence}"

    @property
    def asset_stem(self) -> str:
        return f"{self.publish_date}-v{self.semantic_version}"

    @property
    def windows_asset_name(self) -> str:
        return f"{self.executable_name}-Windows-x64-{self.asset_stem}-Setup.exe"

    @property
    def macos_asset_name(self) -> str:
        return f"{self.executable_name}-macOS-arm64-{self.asset_stem}.dmg"

    def rendered(self) -> dict[str, object]:
        return {
            "productName": self.product_name,
            "executableName": self.executable_name,
            "bundleIdentifier": self.bundle_identifier,
            "repositoryName": self.repository_name,
            "semanticVersion": self.semantic_version,
            "publishDate": self.publish_date,
            "buildSequence": self.build_sequence,
            "displayVersion": self.display_version,
            "gitTag": self.git_tag,
            "macBuildVersion": self.mac_build_version,
            "windowsFileVersion": self.windows_file_version,
            "windowsAssetName": self.windows_asset_name,
            "macosAssetName": self.macos_asset_name,
        }


def load_metadata(path: Path) -> ReleaseMetadata:
    try:
        raw = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        raise MetadataError(f"cannot read release metadata: {error}") from error

    expected_keys = {
        "schemaVersion",
        "productName",
        "executableName",
        "bundleIdentifier",
        "repositoryName",
        "semanticVersion",
        "publishDate",
        "buildSequence",
    }
    if not isinstance(raw, dict) or set(raw) != expected_keys:
        raise MetadataError("release metadata has missing or unexpected fields")
    if raw["schemaVersion"] != 1:
        raise MetadataError("unsupported release metadata schemaVersion")

    string_fields = (
        "productName",
        "executableName",
        "bundleIdentifier",
        "repositoryName",
        "semanticVersion",
        "publishDate",
    )
    for field in string_fields:
        if not isinstance(raw[field], str) or not raw[field]:
            raise MetadataError(f"{field} must be a non-empty string")
    if not isinstance(raw["buildSequence"], int) or isinstance(raw["buildSequence"], bool):
        raise MetadataError("buildSequence must be an integer")

    metadata = ReleaseMetadata(
        product_name=raw["productName"],
        executable_name=raw["executableName"],
        bundle_identifier=raw["bundleIdentifier"],
        repository_name=raw["repositoryName"],
        semantic_version=raw["semanticVersion"],
        publish_date=raw["publishDate"],
        build_sequence=raw["buildSequence"],
    )
    validate_metadata(metadata)
    return metadata


def validate_metadata(metadata: ReleaseMetadata) -> None:
    if metadata.product_name != "Vault Auto Unlock":
        raise MetadataError("productName must be Vault Auto Unlock")
    if metadata.executable_name != "VaultAutoUnlock":
        raise MetadataError("executableName must be VaultAutoUnlock")
    if IDENTIFIER_PATTERN.fullmatch(metadata.executable_name) is None:
        raise MetadataError("executableName must be a portable identifier")
    if metadata.bundle_identifier != "com.ziruo.vaultautounlock":
        raise MetadataError(
            "bundleIdentifier must be com.ziruo.vaultautounlock"
        )
    if BUNDLE_ID_PATTERN.fullmatch(metadata.bundle_identifier) is None:
        raise MetadataError("bundleIdentifier is invalid")
    if metadata.repository_name != "vault-auto-unlock":
        raise MetadataError("repositoryName must be vault-auto-unlock")
    metadata.semver_parts
    if DATE_PATTERN.fullmatch(metadata.publish_date) is None:
        raise MetadataError("publishDate must use YYYYMMDD")
    try:
        dt.datetime.strptime(metadata.publish_date, "%Y%m%d")
    except ValueError as error:
        raise MetadataError("publishDate is not a real calendar date") from error
    if not 0 <= metadata.build_sequence <= 65535:
        raise MetadataError("buildSequence must be between 0 and 65535")


def render_xcconfig(metadata: ReleaseMetadata) -> str:
    return (
        "// Generated from release/release.json. Do not edit.\n"
        f"OPA_PRODUCT_NAME = {metadata.product_name}\n"
        f"OPA_EXECUTABLE_NAME = {metadata.executable_name}\n"
        f"OPA_BUNDLE_IDENTIFIER = {metadata.bundle_identifier}\n"
        f"MARKETING_VERSION = {metadata.semantic_version}\n"
        f"CURRENT_PROJECT_VERSION = {metadata.mac_build_version}\n"
        f"OPA_DISPLAY_VERSION = {metadata.display_version}\n"
    )


def write_xcconfig(metadata: ReleaseMetadata, path: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(render_xcconfig(metadata), encoding="utf-8")


def render_msbuild_props(metadata: ReleaseMetadata) -> str:
    major, minor, patch = metadata.semver_parts
    values = {
        "VaultProductName": metadata.product_name,
        "VaultExecutableName": metadata.executable_name,
        "VaultSemanticVersion": metadata.semantic_version,
        "VaultDisplayVersion": metadata.display_version,
        "VaultVersionMajor": str(major),
        "VaultVersionMinor": str(minor),
        "VaultVersionPatch": str(patch),
        "VaultBuildSequence": str(metadata.build_sequence),
        "VaultWindowsFileVersion": metadata.windows_file_version,
        "VaultPublishDate": metadata.publish_date,
    }
    properties = "".join(
        f"    <{name}>{xml_escape(value)}</{name}>\n"
        for name, value in values.items()
    )
    return (
        '<?xml version="1.0" encoding="utf-8"?>\n'
        '<!-- Generated from release/release.json. Do not edit. -->\n'
        '<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">\n'
        "  <PropertyGroup>\n"
        f"{properties}"
        "  </PropertyGroup>\n"
        "</Project>\n"
    )


def write_msbuild_props(metadata: ReleaseMetadata, path: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(render_msbuild_props(metadata), encoding="utf-8")


def check_projection(path: Path, expected: str, description: str) -> None:
    try:
        actual = path.read_text(encoding="utf-8")
    except OSError as error:
        raise MetadataError(f"cannot read {description}: {error}") from error
    if actual != expected:
        raise MetadataError(
            f"{description} is stale; regenerate it from release/release.json"
        )


def write_inno_include(metadata: ReleaseMetadata, path: Path) -> None:
    content = (
        "; Generated from release/release.json. Do not edit.\n"
        f'#define OpaProductName "{metadata.product_name}"\n'
        f'#define OpaExecutableName "{metadata.executable_name}"\n'
        f'#define OpaSemanticVersion "{metadata.semantic_version}"\n'
        f'#define OpaDisplayVersion "{metadata.display_version}"\n'
        f'#define OpaPublishDate "{metadata.publish_date}"\n'
        f'#define OpaWindowsFileVersion "{metadata.windows_file_version}"\n'
        f'#define OpaWindowsAssetName "{metadata.windows_asset_name}"\n'
    )
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")


def parse_args(argv: list[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--metadata",
        type=Path,
        default=Path(__file__).resolve().parents[1] / "release" / "release.json",
    )
    parser.add_argument("--expected-publish-date")
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--write-xcconfig", type=Path)
    parser.add_argument("--write-msbuild-props", type=Path)
    parser.add_argument("--write-inno-include", type=Path)
    parser.add_argument("--check-xcconfig", type=Path)
    parser.add_argument("--check-msbuild-props", type=Path)
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(sys.argv[1:] if argv is None else argv)
    try:
        metadata = load_metadata(args.metadata)
        if (
            args.expected_publish_date is not None
            and metadata.publish_date != args.expected_publish_date
        ):
            raise MetadataError(
                "publishDate does not match the intended GitHub Publish date: "
                f"{metadata.publish_date} != {args.expected_publish_date}"
            )
        if args.write_xcconfig is not None:
            write_xcconfig(metadata, args.write_xcconfig)
        if args.write_msbuild_props is not None:
            write_msbuild_props(metadata, args.write_msbuild_props)
        if args.write_inno_include is not None:
            write_inno_include(metadata, args.write_inno_include)
        if args.check_xcconfig is not None:
            check_projection(
                args.check_xcconfig,
                render_xcconfig(metadata),
                "Xcode release metadata projection",
            )
        if args.check_msbuild_props is not None:
            check_projection(
                args.check_msbuild_props,
                render_msbuild_props(metadata),
                "MSBuild release metadata projection",
            )
    except MetadataError as error:
        print(f"release metadata error: {error}", file=sys.stderr)
        return 2

    rendered = metadata.rendered()
    if args.json:
        print(json.dumps(rendered, ensure_ascii=False, indent=2, sort_keys=True))
    else:
        for key, value in rendered.items():
            print(f"{key}={value}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
