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
CODEQL_WORKFLOW = ROOT / ".github" / "workflows" / "codeql.yml"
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
        self.assertIn("refusing to overwrite existing Draft assets", upsert_text)
        self.assertNotIn("--clobber", upsert_text)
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

    def test_dispatch_and_build_values_cross_shell_through_environment(self) -> None:
        text = WORKFLOW.read_text(encoding="utf-8")
        self.assertIn(
            "RELEASE_REQUEST_PUBLISH_DATE: ${{ inputs.publish_date }}", text
        )
        self.assertIn(
            '--expected-publish-date "$RELEASE_REQUEST_PUBLISH_DATE"', text
        )
        self.assertNotIn("--expected-publish-date '${{ inputs.publish_date }}'", text)
        self.assertIn(
            "EXPECTED_PUBLISH_DATE: ${{ needs.metadata.outputs.publish_date }}", text
        )
        self.assertIn("-ExpectedPublishDate $env:EXPECTED_PUBLISH_DATE", text)
        self.assertIn(
            '--expected-publish-date "$EXPECTED_PUBLISH_DATE"', text
        )
        self.assertNotIn(
            "-ExpectedPublishDate '${{ needs.metadata.outputs.publish_date }}'", text
        )


class CodeQLWorkflowContractTests(unittest.TestCase):
    def test_macos_manual_build_uses_single_language_matrix(self) -> None:
        text = CODEQL_WORKFLOW.read_text(encoding="utf-8")
        macos_job = re.search(
            r"(?ms)^  macos-language:\n(?P<body>.*?)(?=^  [\w-]+:\n|\Z)",
            text,
        )
        self.assertIsNotNone(macos_job)
        assert macos_job is not None
        body = macos_job.group("body")

        self.assertNotRegex(
            text,
            r"(?m)^\s*languages:\s*['\"]?"
            r"(?:cpp\s*,\s*swift|swift\s*,\s*cpp)['\"]?\s*(?:#.*)?$",
        )
        self.assertEqual(
            re.findall(r"(?m)^\s+- language:\s*(cpp|swift)\s*$", body),
            ["cpp", "swift"],
        )
        self.assertIn("languages: ${{ matrix.language }}", body)
        self.assertIn("build-mode: manual", body)
        self.assertIn("runs-on: ${{ matrix.runner }}", body)
        self.assertIn("runner: macos-26", body)
        self.assertIn("runner: macos-15", body)
        self.assertIn("Xcode 26.6", body)
        self.assertIn('if [[ "${{ matrix.language }}" == "swift" ]]; then', body)
        self.assertIn("swift build", body)
        self.assertIn("--package-path \"$swift_package\"", body)
        self.assertIn("--arch arm64", body)
        self.assertIn("Package.swift", body)
        self.assertIn('platforms: [.macOS("15.0")]', body)
        self.assertNotIn("platforms: [.macOS(.v14)]", body)
        self.assertIn("ln -s", body)
        self.assertNotIn("cp app/macos/SwiftUI/OnePasswordAutoUnlockApp.swift", body)
        self.assertIn("\n          EOF\n", body)
        self.assertIn(
            "app/macos/SwiftUI/OnePasswordAutoUnlockApp.swift",
            body,
        )
        self.assertIn("OPAFrontendBridge-Bridging-Header.h", body)

    def test_macos_matrix_has_unique_categories_and_specific_text(self) -> None:
        text = CODEQL_WORKFLOW.read_text(encoding="utf-8")
        categories = re.findall(
            r"(?m)^\s+category:\s*(/language:(?:cpp|swift)/platform:macos-arm64)\s*$",
            text,
        )

        self.assertCountEqual(
            categories,
            [
                "/language:cpp/platform:macos-arm64",
                "/language:swift/platform:macos-arm64",
            ],
        )
        self.assertEqual(len(categories), len(set(categories)))
        self.assertIn("name: macOS arm64 ${{ matrix.display_name }}", text)
        self.assertIn("name: Analyze macOS ${{ matrix.display_name }}", text)
        self.assertIn("category: ${{ matrix.category }}", text)
        self.assertIn(
            "production macOS arm64 ${{ matrix.display_name }}",
            text,
        )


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
