#!/usr/bin/env python3
"""Generate a minimal deterministic SPDX 2.3 JSON SBOM for a release tree."""

from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import json
import os
import re
import uuid
from pathlib import Path
from typing import Any


FORBIDDEN_RUNTIME_NAMES = {
    "settings.ini",
    "last-status.txt",
    "accessibility-authorization-history",
    "password.txt",
    "credential.dpapi",
}


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def spdx_id(prefix: str, value: str) -> str:
    normalized = re.sub(r"[^A-Za-z0-9.-]+", "-", value).strip("-.")
    return f"SPDXRef-{prefix}-{normalized or 'item'}"


def creation_time() -> str:
    epoch = os.environ.get("SOURCE_DATE_EPOCH")
    if epoch is not None:
        value = dt.datetime.fromtimestamp(int(epoch), tz=dt.timezone.utc)
    else:
        value = dt.datetime.now(tz=dt.timezone.utc)
    return value.replace(microsecond=0).isoformat().replace("+00:00", "Z")


def load_nuget_packages(path: Path | None) -> list[dict[str, str]]:
    if path is None:
        return []
    raw = json.loads(path.read_text(encoding="utf-8-sig"))
    dependencies = raw.get("dependencies", {})
    packages: dict[str, str] = {}
    for framework in dependencies.values():
        if not isinstance(framework, dict):
            continue
        for name, details in framework.items():
            if not isinstance(details, dict):
                continue
            version = details.get("resolved") or details.get("requested")
            if isinstance(version, str):
                packages[name] = version.strip("[]() ")
    return [{"name": name, "version": packages[name]} for name in sorted(packages)]


def build_sbom(
    artifact_root: Path,
    platform: str,
    metadata_path: Path,
    nuget_lock: Path | None,
) -> dict[str, Any]:
    metadata = json.loads(metadata_path.read_text(encoding="utf-8"))
    files = sorted(path for path in artifact_root.rglob("*") if path.is_file())
    forbidden = [path for path in files if path.name.lower() in FORBIDDEN_RUNTIME_NAMES]
    if forbidden:
        names = ", ".join(str(path.relative_to(artifact_root)) for path in forbidden)
        raise ValueError(f"credential-bearing runtime data found in artifact: {names}")

    version = metadata["semanticVersion"]
    publish_date = metadata["publishDate"]
    document_seed = "\n".join(
        [platform, version, publish_date]
        + [f"{path.relative_to(artifact_root).as_posix()}:{sha256(path)}" for path in files]
    )
    document_uuid = uuid.uuid5(uuid.NAMESPACE_URL, document_seed)
    namespace = f"urn:uuid:{document_uuid}"
    app_id = "SPDXRef-Package-VaultAutoUnlock"

    spdx_files: list[dict[str, Any]] = []
    relationships: list[dict[str, str]] = []
    for path in files:
        relative = path.relative_to(artifact_root).as_posix()
        file_id = spdx_id("File", relative)
        spdx_files.append(
            {
                "SPDXID": file_id,
                "fileName": f"./{relative}",
                "checksums": [{"algorithm": "SHA256", "checksumValue": sha256(path)}],
                "licenseConcluded": "NOASSERTION",
                "copyrightText": "NOASSERTION",
            }
        )
        relationships.append(
            {
                "spdxElementId": app_id,
                "relationshipType": "CONTAINS",
                "relatedSpdxElement": file_id,
            }
        )

    packages: list[dict[str, Any]] = [
        {
            "SPDXID": app_id,
            "name": metadata["productName"],
            "versionInfo": version,
            "downloadLocation": "NOASSERTION",
            "filesAnalyzed": True,
            "licenseConcluded": "MIT",
            "licenseDeclared": "MIT",
            "copyrightText": "Copyright (c) 2026 Vault Auto Unlock contributors",
            "primaryPackagePurpose": "APPLICATION",
        }
    ]
    for dependency in load_nuget_packages(nuget_lock):
        package_id = spdx_id("Package-NuGet", dependency["name"])
        packages.append(
            {
                "SPDXID": package_id,
                "name": dependency["name"],
                "versionInfo": dependency["version"],
                "downloadLocation": "NOASSERTION",
                "filesAnalyzed": False,
                "licenseConcluded": "NOASSERTION",
                "licenseDeclared": "NOASSERTION",
                "copyrightText": "NOASSERTION",
                "externalRefs": [
                    {
                        "referenceCategory": "PACKAGE-MANAGER",
                        "referenceType": "purl",
                        "referenceLocator": (
                            "pkg:nuget/"
                            f"{dependency['name']}@{dependency['version']}"
                        ),
                    }
                ],
            }
        )
        relationships.append(
            {
                "spdxElementId": app_id,
                "relationshipType": "DEPENDS_ON",
                "relatedSpdxElement": package_id,
            }
        )

    return {
        "spdxVersion": "SPDX-2.3",
        "dataLicense": "CC0-1.0",
        "SPDXID": "SPDXRef-DOCUMENT",
        "name": f"VaultAutoUnlock-{platform}-{publish_date}-v{version}",
        "documentNamespace": namespace,
        "creationInfo": {
            "created": creation_time(),
            "creators": ["Tool: Vault Auto Unlock scripts/generate_sbom.py"],
            "licenseListVersion": "3.26",
        },
        "documentDescribes": [app_id],
        "packages": packages,
        "files": spdx_files,
        "relationships": relationships,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--artifact-root", type=Path, required=True)
    parser.add_argument("--platform", choices=("macOS-arm64", "Windows-x64"), required=True)
    parser.add_argument("--metadata", type=Path, required=True)
    parser.add_argument("--nuget-lock", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    root = args.artifact_root.resolve()
    output = args.output.resolve()
    if not root.is_dir():
        parser.error(f"artifact root is not a directory: {root}")
    try:
        output.relative_to(root)
    except ValueError:
        pass
    else:
        parser.error("SBOM output must remain outside the artifact root")

    try:
        document = build_sbom(root, args.platform, args.metadata, args.nuget_lock)
    except (OSError, ValueError, json.JSONDecodeError) as error:
        parser.error(str(error))
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("w", encoding="utf-8", newline="\n") as stream:
        stream.write(
            json.dumps(document, ensure_ascii=False, indent=2, sort_keys=True)
            + "\n"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
