#!/usr/bin/env python3

from __future__ import annotations

import importlib.util
import json
import sys
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
MODULE_PATH = ROOT / "scripts" / "release_metadata.py"
SPEC = importlib.util.spec_from_file_location("release_metadata", MODULE_PATH)
assert SPEC is not None and SPEC.loader is not None
release_metadata = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = release_metadata
SPEC.loader.exec_module(release_metadata)


class ReleaseMetadataTests(unittest.TestCase):
    def test_repository_metadata_renders_all_platform_versions(self) -> None:
        metadata = release_metadata.load_metadata(ROOT / "release" / "release.json")
        raw = json.loads((ROOT / "release" / "release.json").read_text())
        semantic_version = raw["semanticVersion"]
        publish_date = raw["publishDate"]
        build_sequence = raw["buildSequence"]

        self.assertEqual(metadata.semantic_version, semantic_version)
        self.assertEqual(metadata.publish_date, publish_date)
        self.assertEqual(
            metadata.display_version,
            f"{publish_date} ({semantic_version})",
        )
        self.assertEqual(metadata.git_tag, f"v{semantic_version}")
        self.assertEqual(
            metadata.mac_build_version,
            publish_date
            if build_sequence == 0
            else f"{publish_date}.{build_sequence}",
        )
        self.assertEqual(
            metadata.windows_file_version,
            f"{semantic_version}.{build_sequence}",
        )
        self.assertEqual(
            metadata.windows_asset_name,
            f"{metadata.executable_name}-Windows-x64-{publish_date}"
            f"-v{semantic_version}-Setup.exe",
        )
        self.assertEqual(
            metadata.macos_asset_name,
            f"{metadata.executable_name}-macOS-arm64-{publish_date}"
            f"-v{semantic_version}.dmg",
        )

    def test_same_day_rebuild_has_platform_build_sequence(self) -> None:
        metadata = release_metadata.ReleaseMetadata(
            product_name="Vault Auto Unlock",
            executable_name="VaultAutoUnlock",
            bundle_identifier="com.ziruo.vaultautounlock",
            repository_name="vault-auto-unlock",
            semantic_version="1.2.5",
            publish_date="20300102",
            build_sequence=2,
        )
        release_metadata.validate_metadata(metadata)
        self.assertEqual(metadata.mac_build_version, "20300102.2")
        self.assertEqual(metadata.windows_file_version, "1.2.5.2")

    def test_rejects_invalid_date_and_unknown_fields(self) -> None:
        raw = json.loads((ROOT / "release" / "release.json").read_text())
        raw["publishDate"] = "20260231"
        raw["unexpected"] = True
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "release.json"
            path.write_text(json.dumps(raw), encoding="utf-8")
            with self.assertRaises(release_metadata.MetadataError):
                release_metadata.load_metadata(path)

    def test_rejects_public_identity_drift(self) -> None:
        raw = json.loads((ROOT / "release" / "release.json").read_text())
        raw["bundleIdentifier"] = "com.example.changed"
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "release.json"
            path.write_text(json.dumps(raw), encoding="utf-8")
            with self.assertRaisesRegex(
                release_metadata.MetadataError,
                "com.ziruo.vaultautounlock",
            ):
                release_metadata.load_metadata(path)

    def test_checked_in_platform_projections_match_metadata(self) -> None:
        metadata = release_metadata.load_metadata(ROOT / "release" / "release.json")
        release_metadata.check_projection(
            ROOT / "release" / "ReleaseMetadata.xcconfig",
            release_metadata.render_xcconfig(metadata),
            "Xcode release metadata projection",
        )
        release_metadata.check_projection(
            ROOT / "release" / "ReleaseMetadata.props",
            release_metadata.render_msbuild_props(metadata),
            "MSBuild release metadata projection",
        )

    def test_projection_check_rejects_stale_content(self) -> None:
        metadata = release_metadata.load_metadata(ROOT / "release" / "release.json")
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "ReleaseMetadata.xcconfig"
            path.write_text("MARKETING_VERSION = 9.9.9\n", encoding="utf-8")
            with self.assertRaisesRegex(
                release_metadata.MetadataError,
                "stale",
            ):
                release_metadata.check_projection(
                    path,
                    release_metadata.render_xcconfig(metadata),
                    "Xcode release metadata projection",
                )


if __name__ == "__main__":
    unittest.main()
