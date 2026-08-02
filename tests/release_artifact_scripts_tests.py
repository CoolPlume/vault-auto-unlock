#!/usr/bin/env python3

from __future__ import annotations

import hashlib
import importlib.util
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
METADATA_MODULE = ROOT / "scripts" / "release_metadata.py"
METADATA_SPEC = importlib.util.spec_from_file_location(
    "release_metadata", METADATA_MODULE
)
assert METADATA_SPEC is not None and METADATA_SPEC.loader is not None
release_metadata = importlib.util.module_from_spec(METADATA_SPEC)
sys.modules[METADATA_SPEC.name] = release_metadata
METADATA_SPEC.loader.exec_module(release_metadata)


class ReleaseArtifactScriptTests(unittest.TestCase):
    def test_release_assembly_accepts_only_four_inputs_and_writes_five_assets(self) -> None:
        metadata = release_metadata.load_metadata(ROOT / "release" / "release.json")
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            inputs = root / "official-release"
            inputs.mkdir()
            windows_setup = metadata.windows_asset_name
            macos_dmg = metadata.macos_asset_name
            windows_sbom = (
                f"{metadata.executable_name}-Windows-x64-"
                f"{metadata.asset_stem}.spdx.json"
            )
            macos_sbom = (
                f"{metadata.executable_name}-macOS-arm64-"
                f"{metadata.asset_stem}.spdx.json"
            )
            (inputs / windows_setup).write_bytes(b"windows setup fixture")
            (inputs / macos_dmg).write_bytes(b"macos dmg fixture")

            for platform, name in (
                ("Windows-x64", windows_sbom),
                ("macOS-arm64", macos_sbom),
            ):
                (inputs / name).write_text(
                    json.dumps(
                        {
                            "spdxVersion": "SPDX-2.3",
                            "name": (
                                f"{metadata.executable_name}-{platform}-"
                                f"{metadata.asset_stem}"
                            ),
                            "packages": [
                                {
                                    "name": metadata.product_name,
                                    "versionInfo": metadata.semantic_version,
                                }
                            ],
                        }
                    ),
                    encoding="utf-8",
                )

            subprocess.run(
                [
                    sys.executable,
                    str(ROOT / "scripts" / "github" / "assemble_release.py"),
                    "--input-dir",
                    str(inputs),
                ],
                check=True,
            )

            self.assertEqual(
                sorted(path.name for path in inputs.iterdir()),
                sorted(
                    [
                        windows_setup,
                        macos_dmg,
                        windows_sbom,
                        macos_sbom,
                        "SHA256SUMS.txt",
                    ]
                ),
            )
            checksum_names = [
                line.split("  ", 1)[1]
                for line in (inputs / "SHA256SUMS.txt").read_text().splitlines()
            ]
            self.assertEqual(
                checksum_names,
                sorted([windows_setup, macos_dmg, windows_sbom, macos_sbom]),
            )

    def test_release_assembly_rejects_an_unlisted_asset(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            inputs = Path(directory) / "official-release"
            inputs.mkdir()
            (inputs / "unexpected.zip").write_bytes(b"not an official asset")
            result = subprocess.run(
                [
                    sys.executable,
                    str(ROOT / "scripts" / "github" / "assemble_release.py"),
                    "--input-dir",
                    str(inputs),
                ],
                text=True,
                capture_output=True,
            )
            self.assertEqual(result.returncode, 2)
            self.assertIn("exact four official assets", result.stderr)

    def test_checksum_output_is_sorted_and_exact(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            first = root / "b.bin"
            second = root / "a.bin"
            first.write_bytes(b"b")
            second.write_bytes(b"a")
            output = root / "SHA256SUMS.txt"
            subprocess.run(
                [
                    sys.executable,
                    str(ROOT / "scripts" / "generate_checksums.py"),
                    "--output",
                    str(output),
                    str(first),
                    str(second),
                ],
                check=True,
            )
            expected = (
                f"{hashlib.sha256(b'a').hexdigest()}  a.bin\n"
                f"{hashlib.sha256(b'b').hexdigest()}  b.bin\n"
            )
            self.assertEqual(output.read_text(), expected)

    def test_sbom_rejects_settings_file(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            artifact = root / "artifact"
            artifact.mkdir()
            (artifact / "settings.ini").write_text("Password=secret")
            result = subprocess.run(
                [
                    sys.executable,
                    str(ROOT / "scripts" / "generate_sbom.py"),
                    "--artifact-root",
                    str(artifact),
                    "--platform",
                    "macOS-arm64",
                    "--metadata",
                    str(ROOT / "release" / "release.json"),
                    "--output",
                    str(root / "sbom.json"),
                ],
                text=True,
                capture_output=True,
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("credential-bearing runtime data", result.stderr)

    def test_sbom_contains_files_and_locked_nuget_dependencies(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            artifact = root / "artifact"
            artifact.mkdir()
            (artifact / "VaultAutoUnlock.exe").write_bytes(b"fixture")
            output = root / "sbom.json"
            subprocess.run(
                [
                    sys.executable,
                    str(ROOT / "scripts" / "generate_sbom.py"),
                    "--artifact-root",
                    str(artifact),
                    "--platform",
                    "Windows-x64",
                    "--metadata",
                    str(ROOT / "release" / "release.json"),
                    "--nuget-lock",
                    str(ROOT / "windows" / "packages.lock.json"),
                    "--output",
                    str(output),
                ],
                check=True,
            )
            document = json.loads(output.read_text())
            self.assertEqual(document["spdxVersion"], "SPDX-2.3")
            self.assertEqual(document["files"][0]["fileName"], "./VaultAutoUnlock.exe")
            package_names = {package["name"] for package in document["packages"]}
            self.assertIn("Vault Auto Unlock", package_names)
            self.assertIn("Microsoft.WindowsAppSDK", package_names)


if __name__ == "__main__":
    unittest.main()
