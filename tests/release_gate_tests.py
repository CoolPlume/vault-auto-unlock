from __future__ import annotations

import copy
import hashlib
import importlib.util
import json
import subprocess
import sys
import tempfile
import unittest
from datetime import datetime, timedelta
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
MODULE_PATH = ROOT / "scripts" / "check_release_gate.py"
SPEC = importlib.util.spec_from_file_location("check_release_gate", MODULE_PATH)
assert SPEC is not None and SPEC.loader is not None
gate = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = gate
SPEC.loader.exec_module(gate)
VERIFICATION_COMMIT = "c" * 40


class ReleaseGateTests(unittest.TestCase):
    def releasable_document(self) -> dict[str, object]:
        document = copy.deepcopy(gate.load_matrix())
        release = document["release"]
        assert isinstance(release, dict)
        release["repository"] = "example/vault-auto-unlock"
        release["sourceCommit"] = "a" * 40
        release["workflowRun"] = "https://github.com/example/vault-auto-unlock/actions/runs/1"

        artifacts = document["artifacts"]
        assert isinstance(artifacts, list)
        for artifact in artifacts:
            assert isinstance(artifact, dict)
            artifact["sha256"] = "b" * 64
            artifact["provenance"] = "https://github.com/example/vault-auto-unlock/attestations/1"

        gates = document["gates"]
        assert isinstance(gates, list)
        for matrix_gate in gates:
            assert isinstance(matrix_gate, dict)
            if matrix_gate["requiredForStable"] is True:
                matrix_gate["status"] = "Pass"
                if matrix_gate["id"] == "macos-tahoe-26-arm64-lifecycle":
                    matrix_gate["host"] = {
                        "platform": "macOS",
                        "version": "26.5.2",
                        "architecture": "arm64",
                    }
                elif matrix_gate["id"] == "windows-11-25h2-x64-lifecycle":
                    matrix_gate["host"] = {
                        "platform": "Windows",
                        "release": "11 25H2",
                        "build": 26200,
                        "architecture": "x64",
                    }
                else:
                    matrix_gate["host"] = "acceptance-host"
                matrix_gate["evidence"] = [
                    "release/evidence/windows-resident-lifecycle-20260731.md"
                ]
        return document

    def write_verified_assets(self, document: dict[str, object], directory: Path) -> None:
        directory.mkdir(parents=True, exist_ok=True)
        artifacts = document["artifacts"]
        assert isinstance(artifacts, list)
        entries: list[tuple[str, dict[str, object]]] = []
        checksum_artifact: dict[str, object] | None = None
        for artifact in artifacts:
            assert isinstance(artifact, dict)
            if artifact["role"] == "checksums":
                checksum_artifact = artifact
                continue
            name = artifact["name"]
            assert isinstance(name, str)
            content = f"fixture-{artifact['role']}".encode("ascii")
            (directory / name).write_bytes(content)
            artifact["sha256"] = hashlib.sha256(content).hexdigest()
            entries.append((name, artifact))

        assert checksum_artifact is not None
        checksum_text = "".join(
            f"{artifact['sha256']}  {name}\n" for name, artifact in sorted(entries)
        )
        checksum_name = checksum_artifact["name"]
        assert isinstance(checksum_name, str)
        checksum_bytes = checksum_text.encode("utf-8")
        (directory / checksum_name).write_bytes(checksum_bytes)
        checksum_artifact["sha256"] = hashlib.sha256(checksum_bytes).hexdigest()

    def write_pass_evidence(self, document: dict[str, object], root: Path) -> None:
        release = document["release"]
        artifacts = document["artifacts"]
        gates = document["gates"]
        assert isinstance(release, dict)
        assert isinstance(artifacts, list)
        assert isinstance(gates, list)
        repository = release["repository"]
        source_commit = release["sourceCommit"]
        workflow_run = release["workflowRun"]
        git_tag = release["gitTag"]
        assert isinstance(repository, str)
        assert isinstance(source_commit, str)
        assert isinstance(workflow_run, str)
        assert isinstance(git_tag, str)
        artifact_lines = []
        for artifact in artifacts:
            assert isinstance(artifact, dict)
            name = artifact["name"]
            digest = artifact["sha256"]
            assert isinstance(name, str)
            assert isinstance(digest, str)
            artifact_lines.append(f"- {name}: {digest}")

        evidence_root = root / "release" / "evidence"
        evidence_root.mkdir(parents=True, exist_ok=True)
        for matrix_gate in gates:
            assert isinstance(matrix_gate, dict)
            if matrix_gate["requiredForStable"] is not True:
                continue
            gate_id = matrix_gate["id"]
            assert isinstance(gate_id, str)
            relative = f"release/evidence/{gate_id}.md"
            (root / relative).write_text(
                "\n".join(
                    [
                        f"# {gate_id}",
                        "",
                        f"Gate ID: {gate_id}",
                        "Status: Pass",
                        f"Official Draft: https://github.com/{repository}/releases/tag/{git_tag}",
                        f"Source Commit: {source_commit}",
                        "Verification Commit: derived from this committed record",
                        f"Workflow Run: {workflow_run}",
                        "Artifact SHA-256:",
                        *artifact_lines,
                        "",
                    ]
                ),
                encoding="utf-8",
            )
            matrix_gate["evidence"] = [relative]

    def write_matrix_record(self, document: dict[str, object], root: Path) -> None:
        matrix_path = root / "release" / "VERIFICATION_MATRIX.json"
        matrix_path.parent.mkdir(parents=True, exist_ok=True)
        matrix_path.write_text(
            json.dumps(document, ensure_ascii=False, indent=2) + "\n",
            encoding="utf-8",
        )

    def test_checked_in_candidate_is_valid_but_not_releasable(self) -> None:
        metadata = gate.load_metadata()
        document = gate.load_matrix()
        blockers = gate.validate_matrix(document, metadata)
        self.assertTrue(blockers)
        self.assertIn("windows-11-25h2-x64-lifecycle=Fail", blockers)

    def test_status_vocabulary_is_closed(self) -> None:
        self.assertEqual(
            gate.VALID_STATUSES,
            {"Pass", "Source", "Pending", "Fail", "Untested"},
        )

    def test_pass_rows_cannot_hide_missing_official_release_evidence(self) -> None:
        document = self.releasable_document()
        release = document["release"]
        assert isinstance(release, dict)
        release["sourceCommit"] = None
        release["workflowRun"] = None
        artifacts = document["artifacts"]
        assert isinstance(artifacts, list)
        for artifact in artifacts:
            assert isinstance(artifact, dict)
            artifact["sha256"] = None
            artifact["provenance"] = None

        blockers = gate.validate_matrix(document, gate.load_metadata())

        self.assertIn("release.sourceCommit=Pending", blockers)
        self.assertIn("release.workflowRun=Pending", blockers)
        self.assertIn("artifact.windows-installer.sha256=Pending", blockers)
        self.assertIn("artifact.macos-dmg.provenance=Pending", blockers)

    def test_provenance_reference_must_be_a_repository_attestation_url(self) -> None:
        document = self.releasable_document()
        artifacts = document["artifacts"]
        assert isinstance(artifacts, list)
        first_artifact = artifacts[0]
        assert isinstance(first_artifact, dict)
        first_artifact["provenance"] = (
            "https://github.com/example/vault-auto-unlock/releases/tag/v1.0.0"
        )

        blockers = gate.validate_matrix(document, gate.load_metadata())

        self.assertIn("artifact.windows-installer.provenance=Invalid", blockers)

    def test_verification_commit_is_derived_instead_of_self_referential(self) -> None:
        document = gate.load_matrix()
        release = document["release"]
        assert isinstance(release, dict)

        self.assertNotIn("verificationCommit", release)
        self.assertEqual(document["schemaVersion"], 2)

    def test_complete_matrix_is_structurally_ready_for_final_checks(self) -> None:
        blockers = gate.validate_matrix(self.releasable_document(), gate.load_metadata())
        self.assertEqual(blockers, [])

    def test_lifecycle_pass_requires_the_confirmed_platform_hosts(self) -> None:
        document = self.releasable_document()
        gates = document["gates"]
        assert isinstance(gates, list)
        macos_gate = next(
            matrix_gate
            for matrix_gate in gates
            if matrix_gate["id"] == "macos-tahoe-26-arm64-lifecycle"
        )
        macos_gate["host"] = {
            "platform": "macOS",
            "version": "15.7",
            "architecture": "arm64",
        }
        windows_gate = next(
            matrix_gate
            for matrix_gate in gates
            if matrix_gate["id"] == "windows-11-25h2-x64-lifecycle"
        )
        windows_gate["host"] = {
            "platform": "Windows",
            "release": "11 25H2",
            "build": 26199,
            "architecture": "x64",
        }

        blockers = gate.validate_matrix(document, gate.load_metadata())

        self.assertIn("macos-tahoe-26-arm64-lifecycle.host=Invalid", blockers)
        self.assertIn("windows-11-25h2-x64-lifecycle.host=Invalid", blockers)

    def test_exact_downloaded_assets_must_match_matrix_hashes_and_checksums(self) -> None:
        document = self.releasable_document()
        with tempfile.TemporaryDirectory() as directory:
            asset_dir = Path(directory)
            self.write_verified_assets(document, asset_dir)

            blockers, paths = gate.verified_asset_paths(document, asset_dir)

            self.assertEqual(blockers, [])
            self.assertEqual(set(paths), gate.REQUIRED_ARTIFACT_ROLES)

    def test_exact_downloaded_assets_reject_tampering(self) -> None:
        document = self.releasable_document()
        with tempfile.TemporaryDirectory() as directory:
            asset_dir = Path(directory)
            self.write_verified_assets(document, asset_dir)
            artifacts = document["artifacts"]
            assert isinstance(artifacts, list)
            installer = next(
                artifact
                for artifact in artifacts
                if artifact["role"] == "windows-installer"
            )
            installer_name = installer["name"]
            assert isinstance(installer_name, str)
            (asset_dir / installer_name).write_bytes(b"tampered")

            blockers, _ = gate.verified_asset_paths(document, asset_dir)

            self.assertIn("artifact.windows-installer.sha256=Mismatch", blockers)

    def test_official_release_must_still_be_an_exact_draft(self) -> None:
        document = self.releasable_document()
        release = document["release"]
        artifacts = document["artifacts"]
        assert isinstance(release, dict)
        assert isinstance(artifacts, list)
        repository = release["repository"]
        tag = release["gitTag"]
        source_commit = release["sourceCommit"]
        assert isinstance(repository, str)
        assert isinstance(tag, str)
        assert isinstance(source_commit, str)
        artifact_paths = {
            artifact["role"]: Path(str(artifact["name"]))
            for artifact in artifacts
            if isinstance(artifact, dict)
        }

        def published_run(command: list[str]) -> subprocess.CompletedProcess[str]:
            return subprocess.CompletedProcess(
                command,
                0,
                json.dumps(
                    {
                        "isDraft": False,
                        "isPrerelease": False,
                        "tagName": tag,
                        "targetCommitish": source_commit,
                        "assets": [
                            {"name": path.name} for path in artifact_paths.values()
                        ],
                    }
                ),
                "",
            )

        blockers = gate.verify_github_draft_release(
            repository,
            tag,
            source_commit,
            artifact_paths,
            published_run,
        )

        self.assertEqual(blockers, ["release.draft=NotDraft"])

    def test_final_checks_require_real_assets_git_and_github_evidence(self) -> None:
        document = self.releasable_document()
        metadata = gate.load_metadata()
        release = document["release"]
        assert isinstance(release, dict)
        source_commit = release["sourceCommit"]
        assert isinstance(source_commit, str)

        with tempfile.TemporaryDirectory() as directory, tempfile.TemporaryDirectory() as root_directory:
            asset_dir = Path(directory)
            evidence_root = Path(root_directory)
            self.write_verified_assets(document, asset_dir)
            self.write_pass_evidence(document, evidence_root)
            self.write_matrix_record(document, evidence_root)
            original_root = gate.ROOT
            gate.ROOT = evidence_root
            try:
                def fake_run(command: list[str]) -> subprocess.CompletedProcess[str]:
                    if command == ["git", "rev-parse", "HEAD"]:
                        return subprocess.CompletedProcess(
                            command, 0, VERIFICATION_COMMIT + "\n", ""
                        )
                    if command[:2] == ["git", "rev-parse"]:
                        return subprocess.CompletedProcess(command, 0, source_commit + "\n", "")
                    if command[:2] == ["git", "merge-base"]:
                        return subprocess.CompletedProcess(command, 0, "", "")
                    if command == ["git", "status", "--porcelain=v1", "--untracked-files=all"]:
                        return subprocess.CompletedProcess(command, 0, "", "")
                    if command[:2] == ["git", "show"]:
                        _, _, revision_path = command
                        _, relative = revision_path.split(":", 1)
                        return subprocess.CompletedProcess(
                            command,
                            0,
                            (evidence_root / relative).read_text(encoding="utf-8"),
                            "",
                        )
                    if command[:3] == ["gh", "run", "view"]:
                        return subprocess.CompletedProcess(
                            command,
                            0,
                            json.dumps(
                                {
                                    "headSha": source_commit,
                                    "status": "completed",
                                    "conclusion": "success",
                                    "workflowName": "Build official Draft Release",
                                }
                            ),
                            "",
                        )
                    if command[:2] == ["gh", "api"]:
                        return subprocess.CompletedProcess(
                            command, 0, VERIFICATION_COMMIT + "\n", ""
                        )
                    if command[:3] == ["gh", "attestation", "verify"]:
                        return subprocess.CompletedProcess(command, 0, "", "")
                    if command[:3] == ["gh", "release", "view"]:
                        return subprocess.CompletedProcess(
                            command,
                            0,
                            json.dumps(
                                {
                                    "isDraft": True,
                                    "isPrerelease": False,
                                    "tagName": release["gitTag"],
                                    "targetCommitish": source_commit,
                                    "assets": [
                                        {"name": path.name}
                                        for path in asset_dir.iterdir()
                                    ],
                                }
                            ),
                            "",
                        )
                    self.fail(f"unexpected command: {command}")

                blockers = gate.final_release_blockers(
                    document, metadata, asset_dir, fake_run
                )
            finally:
                gate.ROOT = original_root

        self.assertEqual(blockers, [])

    def test_final_checks_reject_missing_downloaded_assets(self) -> None:
        document = self.releasable_document()
        metadata = gate.load_metadata()
        release = document["release"]
        assert isinstance(release, dict)
        source_commit = release["sourceCommit"]
        assert isinstance(source_commit, str)

        with tempfile.TemporaryDirectory() as root_directory:
            evidence_root = Path(root_directory)
            self.write_verified_assets(document, evidence_root / "assets")
            self.write_pass_evidence(document, evidence_root)
            self.write_matrix_record(document, evidence_root)
            original_root = gate.ROOT
            gate.ROOT = evidence_root
            try:
                def fake_run(command: list[str]) -> subprocess.CompletedProcess[str]:
                    if command == ["git", "rev-parse", "HEAD"]:
                        return subprocess.CompletedProcess(
                            command, 0, VERIFICATION_COMMIT + "\n", ""
                        )
                    if command[:2] == ["git", "rev-parse"]:
                        return subprocess.CompletedProcess(command, 0, source_commit + "\n", "")
                    if command[:2] == ["git", "merge-base"]:
                        return subprocess.CompletedProcess(command, 0, "", "")
                    if command == ["git", "status", "--porcelain=v1", "--untracked-files=all"]:
                        return subprocess.CompletedProcess(command, 0, "", "")
                    if command[:2] == ["git", "show"]:
                        _, _, revision_path = command
                        _, relative = revision_path.split(":", 1)
                        return subprocess.CompletedProcess(
                            command,
                            0,
                            (evidence_root / relative).read_text(encoding="utf-8"),
                            "",
                        )
                    if command[:3] == ["gh", "run", "view"]:
                        return subprocess.CompletedProcess(
                            command,
                            0,
                            json.dumps(
                                {
                                    "headSha": source_commit,
                                    "status": "completed",
                                    "conclusion": "success",
                                    "workflowName": "Build official Draft Release",
                                }
                            ),
                            "",
                        )
                    if command[:2] == ["gh", "api"]:
                        return subprocess.CompletedProcess(
                            command, 0, VERIFICATION_COMMIT + "\n", ""
                        )
                    self.fail(f"unexpected command: {command}")

                blockers = gate.final_release_blockers(
                    document,
                    metadata,
                    None,
                    fake_run,
                )
            finally:
                gate.ROOT = original_root
        self.assertIn("official-assets-directory=Pending", blockers)

    def test_pass_evidence_rejects_a_historical_failure_record(self) -> None:
        document = self.releasable_document()
        blockers = gate.evidence_file_blockers(document)

        self.assertIn(
            "canonical-metadata.evidence=InvalidStatus",
            blockers,
        )

    def test_pass_evidence_requires_the_exact_draft_identity_and_artifact_hashes(self) -> None:
        document = self.releasable_document()
        with tempfile.TemporaryDirectory() as root_directory:
            evidence_root = Path(root_directory)
            self.write_verified_assets(document, evidence_root / "assets")
            self.write_pass_evidence(document, evidence_root)
            gates = document["gates"]
            assert isinstance(gates, list)
            first_required = next(
                matrix_gate
                for matrix_gate in gates
                if matrix_gate["requiredForStable"] is True
            )
            evidence = first_required["evidence"]
            assert isinstance(evidence, list)
            evidence_path = evidence_root / evidence[0]
            evidence_path.write_text(
                evidence_path.read_text(encoding="utf-8").replace(
                    "Official Draft: https://github.com/example/vault-auto-unlock/releases/tag/v1.0.0",
                    "Official Draft: https://github.com/example/vault-auto-unlock/releases/tag/v0.0.0",
                ),
                encoding="utf-8",
            )
            original_root = gate.ROOT
            gate.ROOT = evidence_root
            try:
                blockers = gate.evidence_file_blockers(document)
            finally:
                gate.ROOT = original_root

        self.assertIn("canonical-metadata.evidence=IdentityMismatch", blockers)

    def test_pass_evidence_rejects_a_non_markdown_path(self) -> None:
        document = self.releasable_document()
        gates = document["gates"]
        assert isinstance(gates, list)
        first_required = next(
            matrix_gate
            for matrix_gate in gates
            if matrix_gate["requiredForStable"] is True
        )
        first_required["evidence"] = ["release/evidence/linked.txt"]

        blockers = gate.evidence_file_blockers(document)

        self.assertIn("canonical-metadata.evidence=Unverifiable", blockers)

    def test_versioned_release_record_rejects_dirty_or_uncommitted_evidence(self) -> None:
        document = self.releasable_document()
        with tempfile.TemporaryDirectory() as root_directory:
            evidence_root = Path(root_directory)
            self.write_verified_assets(document, evidence_root / "assets")
            self.write_pass_evidence(document, evidence_root)
            self.write_matrix_record(document, evidence_root)
            original_root = gate.ROOT
            gate.ROOT = evidence_root
            try:
                def dirty_run(command: list[str]) -> subprocess.CompletedProcess[str]:
                    if command == ["git", "status", "--porcelain=v1", "--untracked-files=all"]:
                        return subprocess.CompletedProcess(command, 0, " M release/evidence/example.md\n", "")
                    if command[:2] == ["git", "show"]:
                        _, _, revision_path = command
                        _, relative = revision_path.split(":", 1)
                        return subprocess.CompletedProcess(
                            command,
                            0,
                            (evidence_root / relative).read_text(encoding="utf-8"),
                            "",
                        )
                    self.fail(f"unexpected command: {command}")

                dirty_blockers = gate.verify_versioned_release_record(
                    document, VERIFICATION_COMMIT, dirty_run
                )

                def missing_run(command: list[str]) -> subprocess.CompletedProcess[str]:
                    if command == ["git", "status", "--porcelain=v1", "--untracked-files=all"]:
                        return subprocess.CompletedProcess(command, 0, "", "")
                    if command[:2] == ["git", "show"]:
                        return subprocess.CompletedProcess(command, 128, "", "missing")
                    self.fail(f"unexpected command: {command}")

                missing_blockers = gate.verify_versioned_release_record(
                    document, VERIFICATION_COMMIT, missing_run
                )
            finally:
                gate.ROOT = original_root

        self.assertIn("verificationCommit=DirtyWorktree", dirty_blockers)
        self.assertIn(
            "release/VERIFICATION_MATRIX.json=NotCommitted",
            missing_blockers,
        )

    def test_required_gate_cannot_be_demoted(self) -> None:
        document = copy.deepcopy(gate.load_matrix())
        gates = document["gates"]
        assert isinstance(gates, list)
        required_gate = next(
            matrix_gate
            for matrix_gate in gates
            if matrix_gate["id"] == "official-assets-checksum-sbom-provenance"
        )
        required_gate["requiredForStable"] = False

        with self.assertRaisesRegex(ValueError, "requiredForStable must be True"):
            gate.validate_matrix(document, gate.load_metadata())

    def test_advisory_range_must_remain_untested(self) -> None:
        document = copy.deepcopy(gate.load_matrix())
        gates = document["gates"]
        assert isinstance(gates, list)
        advisory_gate = next(
            matrix_gate
            for matrix_gate in gates
            if matrix_gate["id"] == "macos-15-sequoia-advisory-range"
        )
        advisory_gate["status"] = "Pass"

        with self.assertRaisesRegex(ValueError, "must remain Untested"):
            gate.validate_matrix(document, gate.load_metadata())

    def test_publish_date_is_compared_with_shanghai_calendar_date(self) -> None:
        metadata = gate.load_metadata()
        publish_date = datetime.strptime(metadata.publish_date, "%Y%m%d").date()
        next_date = publish_date + timedelta(days=1)
        self.assertIsNone(gate.publish_date_blocker(metadata, publish_date))
        self.assertEqual(
            gate.publish_date_blocker(metadata, next_date),
            f"publish-date={metadata.publish_date} "
            f"(Asia/Shanghai today is {next_date:%Y%m%d})",
        )


if __name__ == "__main__":
    unittest.main()
