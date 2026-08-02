# Stable release readiness

This file records epistemic status; it is not a substitute for evidence. A
stable Release must not be published unless every required row is `Pass` and
the required release identity and exact-artifact evidence are complete.

The public repository owner is still a required human decision. Before any
Draft exists, `owner/vault-auto-unlock` must be recorded in the release
identity and matrix; `repository: null` means no official Draft or releasable
gate may be treated as complete.

Release preparation has two separate human approvals: one for repository
initialization, canonical tag push, and Draft creation; a second, independent
approval for irreversible Stable Publish after every required gate is `Pass`.

`release/VERIFICATION_MATRIX.json` is the machine-readable gate record. Run
`python3 scripts/check_release_gate.py` for its current summary and
`python3 scripts/check_release_gate.py --require-releasable --asset-dir PATH`
immediately before any publication action, where `PATH` contains exactly the
five downloaded Draft assets.

| Gate | Status | Current evidence or required action |
| --- | --- | --- |
| Canonical metadata | Source | `release/release.json` and its checked-in Xcode/MSBuild projections agree on the intentionally stale candidate `20260801 (1.0.0)`. Do not advance it before Draft-preparation authorization. After authorization, select the actual Asia/Shanghai Publish Date, regenerate projections, rebuild both platforms from one commit, and rerun all gates. |
| Clean tracked-source audit | Pending | This workspace is not a Git worktree. A full-tree audit correctly rejects the user-owned root `settings.ini`, `last-status.txt`, old executable/object outputs, and a personal evidence path; do not read or delete them. Run `scripts/audit_source_tree.py --tracked` only against the proposed public Git tree. |
| Automated source and contract checks | Source | Local Python contract tests, the 180-key macOS localization catalog contract, macOS release-trust fixture checks, and 11 macOS CMake Release/CTest checks pass. Windows PowerShell/MSVC/Inno checks and an official same-commit run have not executed here; local/static results are not runtime `Pass`. |
| Localization and disabled update seam | Source | macOS String Catalog coverage, Windows `.resw`/`x:Uid`, Win32 pre-XAML/resident/version-warning resources, and the Inno zh-Hans resource are statically audited. The disabled update provider has no I/O. Exact-artifact UI/runtime checks remain pending. |
| macOS pre-15 Unsupported Platform Gate | Source | Deterministic source tests cover rejection before product operations. This may become `Pass` only after the exact official source commit records the platform-gate test result; it is not pre-15 compatibility acceptance. |
| Windows pre-19045 Unsupported Platform Gate | Source | Deterministic source tests cover rejection before product operations. This may become `Pass` only after the exact official source commit records the platform-gate test result; it is not pre-19045 compatibility acceptance. |
| GitHub canonical same-commit build | Pending | No GitHub Actions run or exact Draft artifacts exist. The checked-in workflow is source evidence only. The selected owner is required before the canonical tag can be pushed or a Draft created. |
| Exact assets, checksums, SBOMs, and provenance | Pending | The five official asset roles are declared, but their Draft hashes, SPDX outputs, attestations, artifact source commit, derived GitHub verification commit, repository, and workflow run are not available. `SHA256SUMS.txt` must list the four non-manifest files; its own digest and provenance are external. |
| macOS Tahoe 26 arm64 acceptance | Pending | Must validate the exact downloaded Draft DMG, install/upgrade, Gatekeeper, TCC, real lock/unlock, startup/resident behavior, and both uninstall data choices. Record the exact observed stable 1Password version/build as an acceptance sample only, not a compatibility guarantee. |
| Windows 11 25H2 x64 acceptance | Fail | Existing Resident Lifecycle smoke did not finish second-instance redirection; a local source fix now follows the Windows App SDK capture-before-registration pattern, but exact Draft Setup acceptance and replacement host evidence have not run. A later exact-Draft `Pass` must link the historical `Fail`, never delete or relabel it. Record the exact observed stable 1Password version/build as an acceptance sample only. |
| macOS 15 Sequoia | Untested | Warning behavior is required; runtime compatibility testing is intentionally not required. |
| Windows build 19045-26199 | Untested | Warning behavior is required; runtime compatibility testing is intentionally not required. |
| Remote repository security settings | Pending | Enable Private Vulnerability Reporting, secret scanning/push protection, and immutable releases in GitHub before Publish. |
| Stable Publish | Blocked | The gate checker currently reports required `Source`, `Pending`, and `Fail` rows. Keep any generated Release as Draft until every required gate is `Pass`, the exact-asset evidence is complete, Release Metadata matches the actual Asia/Shanghai Publish Date, and the second human authorization is recorded. |

Known Windows failure evidence:
`release/evidence/windows-resident-lifecycle-20260731.md`.

The current `20260801` Publish Date is intentionally stale until authorized
Draft preparation. Once that authorization exists, update `release/release.json`
to the actual Publish Date, rebuild both platforms from one commit, regenerate
checksums/SBOMs/attestations, and repeat every required acceptance gate.
Published immutable assets are never replaced; a fix uses a new semantic
version.

Each required gate names an Evidence Target: `tag/CI`, `exact Draft artifact`,
or `real host`. Local/static evidence remains `Source` until the named target
is directly observed. A current candidate `Pass` updates the active row but
must retain links to any historical `Fail`; above-baseline systems receive a
non-blocking advisory and remain `Untested` by policy.

When a required row actually passes, record it with
`release/templates/pass-gate-evidence.md`. The strict checker derives the
verification commit from the clean committed checkout and requires that commit
on GitHub; do not attempt to write a commit's own SHA into its contents.
