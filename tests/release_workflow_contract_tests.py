from __future__ import annotations

import importlib.util
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path, PurePosixPath


ROOT = Path(__file__).resolve().parents[1]
WORKFLOW = ROOT / ".github" / "workflows" / "release-draft.yml"
METADATA_MODULE = ROOT / "scripts" / "release_metadata.py"


def load_source_audit():
    path = ROOT / "scripts" / "audit_source_tree.py"
    spec = importlib.util.spec_from_file_location("audit_source_tree", path)
    assert spec is not None and spec.loader is not None
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def load_release_metadata():
    spec = importlib.util.spec_from_file_location("release_metadata", METADATA_MODULE)
    assert spec is not None and spec.loader is not None
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module.load_metadata(ROOT / "release" / "release.json")


class ReleaseWorkflowContractTests(unittest.TestCase):
    def test_actions_are_full_sha_pinned_and_release_stays_draft(self) -> None:
        text = WORKFLOW.read_text(encoding="utf-8")
        uses = re.findall(r"(?m)^\s*uses:\s*([^\s#]+)", text)
        self.assertGreaterEqual(len(uses), 8)
        for value in uses:
            self.assertRegex(value, r"^[^@\s]+@[0-9a-f]{40}$")
        self.assertIn(
            "actions/attest@"
            "508db95dd578ae2727ebd6217d5ba78e4fbda05d",
            text,
        )
        self.assertIn("Create or update Draft Release only", text)
        self.assertNotIn("gh release publish", text)
        self.assertNotIn("--draft=false", text)
        self.assertNotRegex(text, r"(?m)^\s*(?:pull_request|push):")

    def test_draft_creation_requires_an_existing_canonical_tag(self) -> None:
        validator = ROOT / "scripts" / "github" / "validate_release_request.py"
        upsert = ROOT / "scripts" / "github" / "upsert_draft_release.sh"
        validator_text = validator.read_text(encoding="utf-8")
        upsert_text = upsert.read_text(encoding="utf-8")
        metadata = load_release_metadata()

        self.assertIn("must run from the canonical tag", validator_text)
        self.assertIn("--verify-tag", upsert_text)
        self.assertNotRegex(upsert_text, r"(?m)^\s*git\s+(?:push|tag)\b")

        accepted = subprocess.run(
            [
                sys.executable,
                str(validator),
                "--expected-publish-date",
                metadata.publish_date,
                "--github-ref-type",
                "tag",
                "--github-ref-name",
                metadata.git_tag,
                "--github-repository",
                f"owner/{metadata.repository_name}",
                "--default-branch",
                "main",
            ],
            cwd=ROOT,
            text=True,
            capture_output=True,
        )
        self.assertEqual(accepted.returncode, 0, accepted.stderr)

        rejected = subprocess.run(
            [
                sys.executable,
                str(validator),
                "--expected-publish-date",
                metadata.publish_date,
                "--github-ref-type",
                "branch",
                "--github-ref-name",
                "main",
            ],
            cwd=ROOT,
            text=True,
            capture_output=True,
        )
        self.assertEqual(rejected.returncode, 2)
        self.assertIn("canonical tag", rejected.stderr)

    def test_workflow_has_read_only_default_and_exact_asset_assembly(self) -> None:
        text = WORKFLOW.read_text(encoding="utf-8")
        self.assertRegex(text, r"permissions:\n\s+contents: read")
        self.assertIn("contents: write", text)
        self.assertIn("id-token: write", text)
        self.assertIn("attestations: write", text)
        self.assertIn("artifact-metadata: write", text)
        self.assertIn("scripts/github/assemble_release.py", text)
        self.assertIn("SHA256SUMS.txt", text)
        self.assertIn("--platform Windows-x64", text)
        self.assertIn("--platform macOS-arm64", text)
        self.assertIn("git rev-parse HEAD", text)
        self.assertIn("needs.metadata.outputs.source_commit", text)


class SourceAuditContractTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.audit = load_source_audit()

    def test_runtime_state_is_rejected_by_path_without_opening_it(self) -> None:
        self.assertEqual(
            self.audit.path_problem(PurePosixPath("settings.ini")),
            "runtime data",
        )
        self.assertEqual(
            self.audit.path_problem(
                PurePosixPath(".scratch/example/evidence/private.txt")
            ),
            "personal scratch evidence",
        )

    def test_secret_and_personal_path_content_is_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "fixture.md"
            synthetic_token = "github_" + "pat_" + "abcdefghijklmnopqrstuvwxyz123456"
            synthetic_path = "/" + "Users/" + "private-user/project"
            path.write_text(
                f"{synthetic_token}\n{synthetic_path}\n",
                encoding="utf-8",
            )
            self.assertEqual(
                sorted(self.audit.content_problems(path)),
                ["personal absolute path", "secret-like material"],
            )


if __name__ == "__main__":
    unittest.main()
