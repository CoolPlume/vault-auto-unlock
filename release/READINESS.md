# Stable release readiness

This file records epistemic status; it is not a substitute for evidence. A
stable Release must not be published unless every required row is `Pass` and
the required release identity and exact-artifact evidence are complete.

The public repository owner is recorded as `CoolPlume/vault-auto-unlock`. The
official `v1.0.0` Draft exists and remains unpublished; its exact source,
workflow, five assets, SBOMs, checksums, and attestation reference are now
recorded in the matrix.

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
| Canonical metadata | Source | `release/release.json` and its checked-in Xcode/MSBuild projections agree on the authorized candidate `20260803 (1.0.0)`. The official tag build, exact assets, and all candidate-dependent gates must use this identity. |
| Clean tracked-source audit | Pass | The official metadata job ran `scripts/audit_source_tree.py --tracked` against the canonical tag in a clean GitHub Actions checkout. The synchronized workspace is not a substitute for that evidence. |
| Automated source and contract checks | Source | Local Python contract tests, the 180-key macOS localization catalog contract, macOS release-trust fixture checks, and 11 macOS CMake Release/CTest checks pass. Windows PowerShell/MSVC/Inno checks and an official same-commit run have not executed here; local/static results are not runtime `Pass`. |
| Localization and disabled update seam | Source | macOS String Catalog coverage, Windows `.resw`/`x:Uid`, Win32 pre-XAML/resident/version-warning resources, and the Inno zh-Hans resource are statically audited. The disabled update provider has no I/O. Exact-artifact UI/runtime checks remain pending. |
| macOS pre-15 Unsupported Platform Gate | Source | Deterministic source tests cover rejection before product operations. This may become `Pass` only after the exact official source commit records the platform-gate test result; it is not pre-15 compatibility acceptance. |
| Windows pre-19045 Unsupported Platform Gate | Source | Deterministic source tests cover rejection before product operations. This may become `Pass` only after the exact official source commit records the platform-gate test result; it is not pre-19045 compatibility acceptance. |
| GitHub canonical same-commit build | Pass | Run `30800172331` built both platform assets and the two SPDX SBOMs from `v1.0.0` at source commit `01a391097a204742df25f50282c552c7371c97e4`; see `release/evidence/official-same-commit-build-20260803.md`. |
| Exact assets, checksums, SBOMs, and provenance | Pass | The exact five Draft assets match their recorded SHA-256 values and `SHA256SUMS.txt`; both SPDX documents and the common GitHub attestation reference are recorded in `release/evidence/official-assets-checksum-sbom-provenance-20260803.md`. |
| macOS Tahoe 26 arm64 acceptance | Pending | Must validate the exact downloaded Draft DMG, install/upgrade, Gatekeeper, TCC, real lock/unlock, startup/resident behavior, and both uninstall data choices. Record the exact observed stable 1Password version/build as an acceptance sample only, not a compatibility guarantee. |
| Windows 11 25H2 x64 acceptance | Fail | Existing Resident Lifecycle smoke did not finish second-instance redirection; a local source fix now follows the Windows App SDK capture-before-registration pattern, but exact Draft Setup acceptance and replacement host evidence have not run. A later exact-Draft `Pass` must link the historical `Fail`, never delete or relabel it. Record the exact observed stable 1Password version/build as an acceptance sample only. |
| macOS 15 Sequoia | Untested | Warning behavior is required; runtime compatibility testing is intentionally not required. |
| Windows build 19045-26199 | Untested | Warning behavior is required; runtime compatibility testing is intentionally not required. |
| Remote repository security settings | Pending | Read-only audit confirms Private Vulnerability Reporting is disabled, `main` is unprotected, and no ruleset is configured. Dependabot configuration is committed; an authenticated owner must enable and record Private Vulnerability Reporting, secret scanning/push protection, security updates, code scanning, immutable releases, and least-privilege branch/input settings before Publish. |
| Stable Publish | Blocked | macOS Tahoe lifecycle is still `Pending`, Windows 11 25H2 lifecycle retains the historical `Fail`, and repository security settings are not verified. Keep the generated Release as Draft until those rows pass, the strict gate succeeds from a clean checkout, the Publish Date matches the current Asia/Shanghai date, and the second human authorization is recorded. |

Known Windows failure evidence:
`release/evidence/windows-resident-lifecycle-20260731.md`.

The candidate Publish Date is `20260803`. The immutable `v1.0.0` source tag and
official Draft assets are already fixed; any artifact-affecting correction must
use a new semantic version. Continue with the exact-Draft real-host acceptance
and repository security checks.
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
