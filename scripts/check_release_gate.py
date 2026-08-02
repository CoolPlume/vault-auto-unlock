#!/usr/bin/env python3
"""Validate the release matrix and refuse Stable publication while blocked."""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import re
import subprocess
import sys
from datetime import date, datetime
from pathlib import Path, PurePosixPath
from zoneinfo import ZoneInfo


ROOT = Path(__file__).resolve().parents[1]
METADATA_MODULE = ROOT / "scripts" / "release_metadata.py"
MATRIX_PATH = ROOT / "release" / "VERIFICATION_MATRIX.json"
VALID_STATUSES = {"Pass", "Source", "Pending", "Fail", "Untested"}
REQUIRED_ARTIFACT_ROLES = {
    "windows-installer",
    "macos-dmg",
    "windows-sbom",
    "macos-sbom",
    "checksums",
}
REQUIRED_GATE_IDS = {
    "canonical-metadata",
    "clean-source-audit",
    "official-same-commit-build",
    "automated-contract-tests",
    "official-assets-checksum-sbom-provenance",
    "localization-and-update-seam",
    "macos-pre-15-unsupported-platform-gate",
    "windows-pre-19045-unsupported-platform-gate",
    "macos-tahoe-26-arm64-lifecycle",
    "windows-11-25h2-x64-lifecycle",
    "remote-repository-security-settings",
}
ADVISORY_GATE_IDS = {
    "macos-15-sequoia-advisory-range",
    "windows-19045-to-26199-advisory-range",
}
EXPECTED_GATE_IDS = REQUIRED_GATE_IDS | ADVISORY_GATE_IDS
MATRIX_RELEASE_KEYS = {
    "semanticVersion",
    "publishDate",
    "gitTag",
    "repository",
    "sourceCommit",
    "workflowRun",
    "timezone",
}
COMMIT_SHA_PATTERN = re.compile(r"[0-9a-f]{40}")
WORKFLOW_RUN_PATTERN = re.compile(
    r"https://github\.com/(?P<repository>[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+)/"
    r"actions/runs/(?P<run_id>[1-9][0-9]*)"
)
ATTESTATION_PATTERN = re.compile(
    r"https://github\.com/(?P<repository>[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+)/"
    r"attestations/(?P<attestation_id>[1-9][0-9]*)"
)
MACOS_26_VERSION_PATTERN = re.compile(r"26(?:\.[0-9]+){0,2}")
EVIDENCE_STATUS_PATTERN = re.compile(r"(?m)^Status:\s*(?P<status>.+?)\s*$")
EVIDENCE_FIELD_PATTERN = r"(?m)^{label}:\s*(?P<value>.*?)\s*$"
EVIDENCE_ARTIFACT_PATTERN = re.compile(
    r"(?m)^- (?P<name>[^:\r\n]+): (?P<sha256>[0-9a-f]{64})\s*$"
)


def load_metadata_module():
    spec = importlib.util.spec_from_file_location("release_metadata", METADATA_MODULE)
    if spec is None or spec.loader is None:
        raise ValueError("cannot load release metadata validator")
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


def load_metadata():
    module = load_metadata_module()
    return module.load_metadata(ROOT / "release" / "release.json")


def load_matrix() -> dict[str, object]:
    try:
        document = json.loads(MATRIX_PATH.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        raise ValueError(f"cannot read release verification matrix: {error}") from error
    if not isinstance(document, dict) or document.get("schemaVersion") != 2:
        raise ValueError("release verification matrix schemaVersion must be 2")
    return document


def validate_matrix(document: dict[str, object], metadata) -> list[str]:
    release = document.get("release")
    if not isinstance(release, dict):
        raise ValueError("matrix release section is missing")
    if set(release) != MATRIX_RELEASE_KEYS:
        raise ValueError("matrix release section has missing or unexpected fields")
    expected_release = {
        "semanticVersion": metadata.semantic_version,
        "publishDate": metadata.publish_date,
        "gitTag": metadata.git_tag,
        "timezone": "Asia/Shanghai",
    }
    for key, expected in expected_release.items():
        if release.get(key) != expected:
            raise ValueError(f"matrix release.{key} does not match release.json")
    repository = release.get("repository")
    if repository is not None and (
        not isinstance(repository, str)
        or re.fullmatch(
            rf"[A-Za-z0-9_.-]+/{re.escape(metadata.repository_name)}", repository
        ) is None
    ):
        raise ValueError("matrix release.repository must be owner/vault-auto-unlock")
    source_commit = release.get("sourceCommit")
    if source_commit is not None and (
        not isinstance(source_commit, str)
        or COMMIT_SHA_PATTERN.fullmatch(source_commit) is None
    ):
        raise ValueError("matrix release.sourceCommit must be a lowercase 40-character SHA")
    workflow_run = release.get("workflowRun")
    if workflow_run is not None and (
        not isinstance(workflow_run, str) or not workflow_run.strip()
    ):
        raise ValueError("matrix release.workflowRun must be a non-empty string")

    artifacts = document.get("artifacts")
    if not isinstance(artifacts, list):
        raise ValueError("matrix artifacts must be a list")
    roles: set[str] = set()
    for artifact in artifacts:
        if not isinstance(artifact, dict):
            raise ValueError("matrix artifact entry must be an object")
        role = artifact.get("role")
        name = artifact.get("name")
        if not isinstance(role, str) or role in roles:
            raise ValueError("matrix artifact roles must be unique strings")
        roles.add(role)
        if not isinstance(name, str) or not name or "/" in name or "\\" in name:
            raise ValueError(f"invalid matrix artifact name for {role}")
        digest = artifact.get("sha256")
        if digest is not None and (
            not isinstance(digest, str)
            or len(digest) != 64
            or any(char not in "0123456789abcdef" for char in digest)
        ):
            raise ValueError(f"invalid SHA-256 value for {role}")
        provenance = artifact.get("provenance")
        if provenance is not None and (
            not isinstance(provenance, str) or not provenance.strip()
        ):
            raise ValueError(f"invalid provenance value for {role}")
    if roles != REQUIRED_ARTIFACT_ROLES:
        raise ValueError("matrix artifact roles do not match the five official assets")

    expected_names = {
        "windows-installer": metadata.windows_asset_name,
        "macos-dmg": metadata.macos_asset_name,
        "windows-sbom": f"{metadata.executable_name}-Windows-x64-{metadata.asset_stem}.spdx.json",
        "macos-sbom": f"{metadata.executable_name}-macOS-arm64-{metadata.asset_stem}.spdx.json",
        "checksums": "SHA256SUMS.txt",
    }
    for artifact in artifacts:
        assert isinstance(artifact, dict)
        role = artifact["role"]
        if artifact["name"] != expected_names[role]:
            raise ValueError(f"matrix artifact name does not match metadata: {role}")

    gates = document.get("gates")
    if not isinstance(gates, list) or not gates:
        raise ValueError("matrix gates must be a non-empty list")
    blockers: list[str] = []
    ids: set[str] = set()
    gate_statuses: dict[str, str] = {}
    gates_by_id: dict[str, dict[str, object]] = {}
    for gate in gates:
        if not isinstance(gate, dict):
            raise ValueError("matrix gate entry must be an object")
        gate_id = gate.get("id")
        status = gate.get("status")
        if not isinstance(gate_id, str) or gate_id in ids:
            raise ValueError("matrix gate ids must be unique strings")
        ids.add(gate_id)
        if status not in VALID_STATUSES:
            raise ValueError(f"invalid status for matrix gate {gate_id}: {status}")
        expected_required = gate_id in REQUIRED_GATE_IDS
        if gate_id not in EXPECTED_GATE_IDS:
            raise ValueError(f"unexpected matrix gate id: {gate_id}")
        if gate.get("requiredForStable") is not expected_required:
            raise ValueError(
                f"matrix gate {gate_id} requiredForStable must be {expected_required}"
            )
        if gate_id in ADVISORY_GATE_IDS and status != "Untested":
            raise ValueError(f"advisory-range matrix gate {gate_id} must remain Untested")
        host = gate.get("host")
        if host is not None and not isinstance(host, (str, dict)):
            raise ValueError(f"invalid host for matrix gate {gate_id}")
        if isinstance(host, str) and not host.strip():
            raise ValueError(f"invalid host for matrix gate {gate_id}")
        if isinstance(host, dict) and not host:
            raise ValueError(f"invalid host for matrix gate {gate_id}")
        evidence = gate.get("evidence")
        if not isinstance(evidence, list) or any(
            not isinstance(path, str) or not path.strip() for path in evidence
        ):
            raise ValueError(f"invalid evidence list for matrix gate {gate_id}")
        gate_statuses[gate_id] = status
        gates_by_id[gate_id] = gate
        if expected_required and status != "Pass":
            blockers.append(f"{gate_id}={status}")
        elif expected_required:
            if host is None:
                blockers.append(f"{gate_id}.host=Pending")
            if not evidence:
                blockers.append(f"{gate_id}.evidence=Pending")

    if ids != EXPECTED_GATE_IDS:
        missing = ", ".join(sorted(EXPECTED_GATE_IDS - ids))
        raise ValueError(f"matrix gate ids do not match schema; missing: {missing}")

    if gate_statuses["canonical-metadata"] == "Pass":
        blockers.extend(metadata_projection_blockers(metadata))

    if gate_statuses["official-same-commit-build"] == "Pass":
        if repository is None:
            blockers.append("release.repository=Pending")
        if source_commit is None:
            blockers.append("release.sourceCommit=Pending")
        if workflow_run is None:
            blockers.append("release.workflowRun=Pending")
        elif repository is not None:
            workflow_match = WORKFLOW_RUN_PATTERN.fullmatch(workflow_run)
            if (
                workflow_match is None
                or workflow_match.group("repository") != repository
            ):
                blockers.append("release.workflowRun=Invalid")

    if gate_statuses["official-assets-checksum-sbom-provenance"] == "Pass":
        if repository is None:
            blockers.append("release.repository=Pending")
        for artifact in artifacts:
            assert isinstance(artifact, dict)
            role = artifact["role"]
            if artifact.get("sha256") is None:
                blockers.append(f"artifact.{role}.sha256=Pending")
            if artifact.get("provenance") is None:
                blockers.append(f"artifact.{role}.provenance=Pending")
            elif repository is not None:
                provenance_match = ATTESTATION_PATTERN.fullmatch(
                    artifact["provenance"]
                )
                if (
                    provenance_match is None
                    or provenance_match.group("repository") != repository
                ):
                    blockers.append(f"artifact.{role}.provenance=Invalid")

    for gate_id in (
        "macos-tahoe-26-arm64-lifecycle",
        "windows-11-25h2-x64-lifecycle",
    ):
        if gate_statuses[gate_id] == "Pass":
            host_blocker = lifecycle_host_blocker(gate_id, gates_by_id[gate_id]["host"])
            if host_blocker is not None:
                blockers.append(host_blocker)
    return blockers


def metadata_projection_blockers(metadata) -> list[str]:
    module = load_metadata_module()
    try:
        module.check_projection(
            ROOT / "release" / "ReleaseMetadata.xcconfig",
            module.render_xcconfig(metadata),
            "Xcode release metadata projection",
        )
        module.check_projection(
            ROOT / "release" / "ReleaseMetadata.props",
            module.render_msbuild_props(metadata),
            "MSBuild release metadata projection",
        )
    except (OSError, ValueError):
        return ["canonical-metadata.projections=Invalid"]
    return []


def lifecycle_host_blocker(gate_id: str, host: object) -> str | None:
    if not isinstance(host, dict):
        return f"{gate_id}.host=Invalid"
    if gate_id == "macos-tahoe-26-arm64-lifecycle":
        version = host.get("version")
        if (
            host.get("platform") != "macOS"
            or not isinstance(version, str)
            or MACOS_26_VERSION_PATTERN.fullmatch(version) is None
            or host.get("architecture") != "arm64"
        ):
            return f"{gate_id}.host=Invalid"
        return None
    if (
        host.get("platform") != "Windows"
        or host.get("release") != "11 25H2"
        or not isinstance(host.get("build"), int)
        or isinstance(host.get("build"), bool)
        or host["build"] < 26200
        or host.get("architecture") != "x64"
    ):
        return f"{gate_id}.host=Invalid"
    return None


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def verified_asset_paths(
    document: dict[str, object], asset_dir: Path | None
) -> tuple[list[str], dict[str, Path]]:
    if asset_dir is None:
        return ["official-assets-directory=Pending"], {}
    try:
        directory = asset_dir.resolve()
    except OSError:
        return ["official-assets-directory=Invalid"], {}
    if not directory.is_dir():
        return ["official-assets-directory=Missing"], {}

    artifacts = document["artifacts"]
    assert isinstance(artifacts, list)
    expected = {
        artifact["name"]: artifact
        for artifact in artifacts
        if isinstance(artifact, dict)
    }
    actual_paths = {path.name: path for path in directory.iterdir()}
    blockers: list[str] = []
    if set(actual_paths) != set(expected):
        blockers.append("official-assets-directory=UnexpectedContents")
        return blockers, {}

    paths: dict[str, Path] = {}
    for name, artifact in expected.items():
        path = actual_paths[name]
        role = artifact["role"]
        if path.is_symlink() or not path.is_file():
            blockers.append(f"artifact.{role}=InvalidFile")
            continue
        expected_digest = artifact.get("sha256")
        if not isinstance(expected_digest, str):
            blockers.append(f"artifact.{role}.sha256=Pending")
            continue
        if sha256(path) != expected_digest:
            blockers.append(f"artifact.{role}.sha256=Mismatch")
            continue
        paths[role] = path

    if blockers:
        return blockers, {}

    checksum_lines = []
    for name, artifact in sorted(expected.items()):
        if artifact["role"] == "checksums":
            continue
        checksum_lines.append(f"{artifact['sha256']}  {name}\n")
    try:
        checksum_text = paths["checksums"].read_text(encoding="utf-8")
    except OSError:
        return ["artifact.checksums=Unreadable"], {}
    if checksum_text != "".join(checksum_lines):
        return ["artifact.checksums=Mismatch"], {}
    return [], paths


def command_result(command: list[str]) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        command,
        cwd=ROOT,
        text=True,
        capture_output=True,
        check=False,
    )


def verify_git_release_commits(
    metadata, source_commit: str, run=command_result
) -> tuple[list[str], str | None]:
    try:
        head = run(["git", "rev-parse", "HEAD"])
        tag = run(["git", "rev-parse", f"{metadata.git_tag}^{{commit}}"])
    except OSError:
        return [
            "release.sourceCommit=Unverifiable",
            "verificationCommit=Unverifiable",
        ], None
    blockers: list[str] = []
    if tag.returncode != 0:
        blockers.append("release.sourceCommit=Unverifiable")
    elif tag.stdout.strip() != source_commit:
        blockers.append("release.sourceCommit=Mismatch")
    verification_commit = head.stdout.strip() if head.returncode == 0 else ""
    if COMMIT_SHA_PATTERN.fullmatch(verification_commit) is None:
        blockers.append("verificationCommit=Unverifiable")
        return blockers, None
    try:
        ancestry = run(
            ["git", "merge-base", "--is-ancestor", source_commit, verification_commit]
        )
    except OSError:
        blockers.append("verificationCommit=Unverifiable")
        return blockers, verification_commit
    if ancestry.returncode != 0:
        blockers.append("verificationCommit=NotDescendedFromSource")
    return blockers, verification_commit


def verify_github_workflow_run(
    repository: str, workflow_run: str, source_commit: str, run=command_result
) -> list[str]:
    match = WORKFLOW_RUN_PATTERN.fullmatch(workflow_run)
    if match is None or match.group("repository") != repository:
        return ["release.workflowRun=Invalid"]
    try:
        result = run(
            [
                "gh",
                "run",
                "view",
                match.group("run_id"),
                "--repo",
                repository,
                "--json",
                "headSha,status,conclusion,workflowName",
            ]
        )
    except OSError:
        return ["release.workflowRun=Unverifiable"]
    if result.returncode != 0:
        return ["release.workflowRun=Unverifiable"]
    try:
        details = json.loads(result.stdout)
    except json.JSONDecodeError:
        return ["release.workflowRun=Unverifiable"]
    if (
        details.get("headSha") != source_commit
        or details.get("status") != "completed"
        or details.get("conclusion") != "success"
        or details.get("workflowName") != "Build official Draft Release"
    ):
        return ["release.workflowRun=Mismatch"]
    return []


def verify_github_verification_commit(
    repository: str, verification_commit: str, run=command_result
) -> list[str]:
    try:
        result = run(
            [
                "gh",
                "api",
                f"repos/{repository}/commits/{verification_commit}",
                "--jq",
                ".sha",
            ]
        )
    except OSError:
        return ["verificationCommit=UnverifiableOnGitHub"]
    if result.returncode != 0 or result.stdout.strip() != verification_commit:
        return ["verificationCommit=UnverifiableOnGitHub"]
    return []


def verify_github_attestations(
    repository: str, artifact_paths: dict[str, Path], run=command_result
) -> list[str]:
    blockers: list[str] = []
    signer_workflow = f"{repository}/.github/workflows/release-draft.yml"
    for role, path in sorted(artifact_paths.items()):
        try:
            result = run(
                [
                    "gh",
                    "attestation",
                    "verify",
                    str(path),
                    "--repo",
                    repository,
                    "--signer-workflow",
                    signer_workflow,
                ]
            )
        except OSError:
            blockers.append(f"artifact.{role}.provenance=Unverifiable")
            continue
        if result.returncode != 0:
            blockers.append(f"artifact.{role}.provenance=Unverified")
    return blockers


def verify_github_draft_release(
    repository: str,
    tag: str,
    source_commit: str,
    artifact_paths: dict[str, Path],
    run=command_result,
) -> list[str]:
    try:
        result = run(
            [
                "gh",
                "release",
                "view",
                tag,
                "--repo",
                repository,
                "--json",
                "isDraft,isPrerelease,tagName,targetCommitish,assets",
            ]
        )
    except OSError:
        return ["release.draft=Unverifiable"]
    if result.returncode != 0:
        return ["release.draft=Unverifiable"]
    try:
        details = json.loads(result.stdout)
    except json.JSONDecodeError:
        return ["release.draft=Unverifiable"]

    if details.get("isDraft") is not True:
        return ["release.draft=NotDraft"]
    if details.get("isPrerelease") is not False:
        return ["release.draft=Prerelease"]
    if (
        details.get("tagName") != tag
        or details.get("targetCommitish") != source_commit
    ):
        return ["release.draft=Mismatch"]
    assets = details.get("assets")
    if not isinstance(assets, list):
        return ["release.draft=Unverifiable"]
    actual_names = {
        asset.get("name")
        for asset in assets
        if isinstance(asset, dict) and isinstance(asset.get("name"), str)
    }
    expected_names = {path.name for path in artifact_paths.values()}
    if len(actual_names) != len(assets) or actual_names != expected_names:
        return ["release.draft=UnexpectedAssets"]
    return []


def _evidence_field_values(text: str, label: str) -> list[str]:
    return [
        match.group("value")
        for match in re.finditer(EVIDENCE_FIELD_PATTERN.format(label=re.escape(label)), text)
    ]


def pass_evidence_blocker(
    gate_id: str,
    path: Path,
    release: dict[str, object],
    artifacts: list[object],
) -> str | None:
    try:
        text = path.read_text(encoding="utf-8")
    except OSError:
        return f"{gate_id}.evidence=Unverifiable"

    statuses = [match.group("status") for match in EVIDENCE_STATUS_PATTERN.finditer(text)]
    if statuses != ["Pass"]:
        return f"{gate_id}.evidence=InvalidStatus"

    repository = release.get("repository")
    source_commit = release.get("sourceCommit")
    workflow_run = release.get("workflowRun")
    git_tag = release.get("gitTag")
    if not all(
        isinstance(value, str)
        for value in (
            repository,
            source_commit,
            workflow_run,
            git_tag,
        )
    ):
        return f"{gate_id}.evidence=ReleaseIdentityPending"

    expected_fields = {
        "Gate ID": gate_id,
        "Official Draft": f"https://github.com/{repository}/releases/tag/{git_tag}",
        "Source Commit": source_commit,
        "Verification Commit": "derived from this committed record",
        "Workflow Run": workflow_run,
    }
    for label, expected in expected_fields.items():
        if _evidence_field_values(text, label) != [expected]:
            return f"{gate_id}.evidence=IdentityMismatch"

    if len(_evidence_field_values(text, "Artifact SHA-256")) != 1:
        return f"{gate_id}.evidence=MissingArtifactHashes"
    expected_hashes: dict[str, str] = {}
    for artifact in artifacts:
        if not isinstance(artifact, dict):
            return f"{gate_id}.evidence=ReleaseIdentityPending"
        name = artifact.get("name")
        digest = artifact.get("sha256")
        if not isinstance(name, str) or not isinstance(digest, str):
            return f"{gate_id}.evidence=ReleaseIdentityPending"
        expected_hashes[name] = digest
    artifact_matches = list(EVIDENCE_ARTIFACT_PATTERN.finditer(text))
    actual_hashes = {
        match.group("name"): match.group("sha256")
        for match in artifact_matches
    }
    if (
        len(artifact_matches) != len(expected_hashes)
        or actual_hashes != expected_hashes
    ):
        return f"{gate_id}.evidence=ArtifactHashesMismatch"
    return None


def evidence_file_blockers(document: dict[str, object]) -> list[str]:
    gates = document["gates"]
    release = document["release"]
    artifacts = document["artifacts"]
    assert isinstance(gates, list)
    assert isinstance(release, dict)
    assert isinstance(artifacts, list)
    blockers: list[str] = []
    for gate in gates:
        assert isinstance(gate, dict)
        if gate["requiredForStable"] is not True or gate["status"] != "Pass":
            continue
        gate_id = gate["id"]
        evidence = gate["evidence"]
        assert isinstance(evidence, list)
        for item in evidence:
            assert isinstance(item, str)
            relative = PurePosixPath(item)
            if (
                relative.is_absolute()
                or ".." in relative.parts
                or relative.parts[:2] != ("release", "evidence")
                or relative.suffix != ".md"
                or (ROOT / relative).is_symlink()
                or not (ROOT / relative).is_file()
            ):
                blockers.append(f"{gate_id}.evidence=Unverifiable")
                break
            evidence_blocker = pass_evidence_blocker(
                gate_id, ROOT / relative, release, artifacts
            )
            if evidence_blocker is not None:
                blockers.append(evidence_blocker)
                break
    return blockers


def verify_versioned_release_record(
    document: dict[str, object], verification_commit: str, run=command_result
) -> list[str]:
    gates = document["gates"]
    assert isinstance(gates, list)
    paths = [PurePosixPath("release/VERIFICATION_MATRIX.json")]
    for gate in gates:
        assert isinstance(gate, dict)
        if gate["requiredForStable"] is True and gate["status"] == "Pass":
            evidence = gate["evidence"]
            assert isinstance(evidence, list)
            paths.extend(PurePosixPath(item) for item in evidence)

    try:
        status = run(["git", "status", "--porcelain=v1", "--untracked-files=all"])
    except OSError:
        return ["verificationCommit=Unverifiable"]
    if status.returncode != 0:
        return ["verificationCommit=Unverifiable"]
    blockers: list[str] = []
    if status.stdout.strip():
        blockers.append("verificationCommit=DirtyWorktree")

    for relative in paths:
        try:
            local_contents = (ROOT / relative).read_text(encoding="utf-8")
            result = run(["git", "show", f"{verification_commit}:{relative.as_posix()}"])
        except OSError:
            blockers.append(f"{relative.as_posix()}=Unverifiable")
            continue
        if result.returncode != 0:
            blockers.append(f"{relative.as_posix()}=NotCommitted")
        elif result.stdout != local_contents:
            blockers.append(f"{relative.as_posix()}=Mismatch")
    return blockers


def final_release_blockers(
    document: dict[str, object], metadata, asset_dir: Path | None, run=command_result
) -> list[str]:
    release = document["release"]
    gates = document["gates"]
    assert isinstance(release, dict)
    assert isinstance(gates, list)
    statuses = {gate["id"]: gate["status"] for gate in gates if isinstance(gate, dict)}
    blockers = evidence_file_blockers(document)
    all_required_pass = all(
        status == "Pass"
        for gate_id, status in statuses.items()
        if gate_id in REQUIRED_GATE_IDS
    )

    if all_required_pass:
        repository = release["repository"]
        source_commit = release["sourceCommit"]
        workflow_run = release["workflowRun"]
        if (
            isinstance(repository, str)
            and isinstance(source_commit, str)
            and isinstance(workflow_run, str)
        ):
            commit_blockers, verification_commit = verify_git_release_commits(
                metadata, source_commit, run
            )
            blockers.extend(commit_blockers)
            blockers.extend(
                verify_github_workflow_run(repository, workflow_run, source_commit, run)
            )
            if verification_commit is not None:
                blockers.extend(
                    verify_versioned_release_record(document, verification_commit, run)
                )
                blockers.extend(
                    verify_github_verification_commit(
                        repository, verification_commit, run
                    )
                )

    if statuses["official-assets-checksum-sbom-provenance"] == "Pass":
        asset_blockers, paths = verified_asset_paths(document, asset_dir)
        blockers.extend(asset_blockers)
        repository = release["repository"]
        if not asset_blockers and isinstance(repository, str):
            blockers.extend(verify_github_attestations(repository, paths, run))
            source_commit = release["sourceCommit"]
            git_tag = release["gitTag"]
            if isinstance(source_commit, str) and isinstance(git_tag, str):
                blockers.extend(
                    verify_github_draft_release(
                        repository, git_tag, source_commit, paths, run
                    )
                )
    return blockers


def publish_date_blocker(metadata, today: date | None = None) -> str | None:
    shanghai_today = today or datetime.now(ZoneInfo("Asia/Shanghai")).date()
    actual = shanghai_today.strftime("%Y%m%d")
    if metadata.publish_date == actual:
        return None
    return (
        f"publish-date={metadata.publish_date} "
        f"(Asia/Shanghai today is {actual})"
    )


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--require-releasable", action="store_true")
    parser.add_argument(
        "--asset-dir",
        type=Path,
        help="directory containing exactly the five downloaded Draft assets",
    )
    args = parser.parse_args(argv)
    try:
        metadata = load_metadata()
        document = load_matrix()
        blockers = validate_matrix(document, metadata)
        if args.require_releasable:
            blockers.extend(final_release_blockers(document, metadata, args.asset_dir))
            date_blocker = publish_date_blocker(metadata)
            if date_blocker is not None:
                blockers.append(date_blocker)
    except (ValueError, OSError) as error:
        print(f"release gate error: {error}", file=sys.stderr)
        return 2
    if blockers:
        print(
            "Release is not releasable; blockers: "
            + ", ".join(dict.fromkeys(blockers))
        )
        return 1 if args.require_releasable else 0
    print("Release gate passed: all required evidence is verified.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
