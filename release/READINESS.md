# Stable release readiness

This file records epistemic status; it is not a substitute for evidence. A
stable Release must not be published unless every required row is `Pass` and
the required release identity and exact-artifact evidence are complete.

The public repository owner is recorded as `CoolPlume/vault-auto-unlock`. The
Build Sequence 0 Draft was retired because artifact-affecting lifecycle fixes
are required. Its identity and completed retirement outcome remain in a Draft
Abandonment Record; no exact asset evidence carries into the pending Build
Sequence 1 candidate.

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
| Clean tracked-source audit | Pending | The replacement candidate must run `scripts/audit_source_tree.py --tracked` against its recreated canonical tag in a clean GitHub Actions checkout. Build Sequence 0 evidence is historical. |
| Automated source and contract checks | Source | Local Python contracts, macOS localization and frontend contracts, focused CMake tests, and SwiftUI arm64 compilation cover the current fixes. Windows PowerShell/MSVC/Inno checks and a replacement official same-commit run have not executed; local/static results are not runtime `Pass`. |
| Localization and disabled update seam | Source | macOS String Catalog coverage, Windows `.resw`/`x:Uid`, Win32 pre-XAML/resident/version-warning resources, and the Inno zh-Hans resource are statically audited. The disabled update provider has no I/O. Exact-artifact UI/runtime checks remain pending. |
| macOS pre-15 Unsupported Platform Gate | Source | Deterministic source tests cover rejection before product operations. This may become `Pass` only after the exact official source commit records the platform-gate test result; it is not pre-15 compatibility acceptance. |
| Windows pre-19045 Unsupported Platform Gate | Source | Deterministic source tests cover rejection before product operations. This may become `Pass` only after the exact official source commit records the platform-gate test result; it is not pre-19045 compatibility acceptance. |
| GitHub canonical same-commit build | Pending | Build Sequence 1 has not run from the replacement `v1.0.0` tag. Run `30800172331` and its evidence belong only to abandoned Build Sequence 0. |
| Exact assets, checksums, SBOMs, and provenance | Pending | No Build Sequence 1 Draft assets exist. The prior five hashes and attestation are preserved in `release/evidence/draft-abandonment-20260803-v1.0.0-3.md` and cannot be reused. |
| macOS Tahoe 26 arm64 acceptance | Pending | Must validate the exact downloaded Draft DMG, install/upgrade, Gatekeeper, TCC, real lock/unlock, startup/resident behavior, and both uninstall data choices. Record the exact observed stable 1Password version/build as an acceptance sample only, not a compatibility guarantee. |
| Windows 11 25H2 x64 acceptance | Fail | Existing Resident Lifecycle smoke did not finish second-instance redirection; a local source fix now follows the Windows App SDK capture-before-registration pattern, but exact Draft Setup acceptance and replacement host evidence have not run. A later exact-Draft `Pass` must link the historical `Fail`, never delete or relabel it. Record the exact observed stable 1Password version/build as an acceptance sample only. |
| macOS 15 Sequoia | Untested | Warning behavior is required; runtime compatibility testing is intentionally not required. |
| Windows build 19045-26199 | Untested | Warning behavior is required; runtime compatibility testing is intentionally not required. |
| Remote repository security settings | Pending | Read-only audit confirms Private Vulnerability Reporting is disabled, `main` is unprotected, and no ruleset is configured. Dependabot configuration is committed; an authenticated owner must enable and record Private Vulnerability Reporting, secret scanning/push protection, security updates, code scanning, immutable releases, and least-privilege branch/input settings before Publish. |
| Stable Publish | Blocked | The replacement official Draft does not exist, macOS Tahoe lifecycle is `Pending`, Windows 11 25H2 lifecycle retains the historical `Fail`, and repository security settings are not verified. Keep any generated Release as Draft until those rows pass, the strict gate succeeds from a clean checkout, and the Publish Date matches the current Asia/Shanghai date. |

Known Windows failure evidence:
`release/evidence/windows-resident-lifecycle-20260731.md`.

The candidate Publish Date is `20260803`. The old Draft and tag are now
observed as unpublished and retired. Recreate `v1.0.0` only for the authorized
clean Build Sequence 1 source, run the official Draft workflow, and restart
every candidate-dependent acceptance row. Sequence 1 is intentional: the
failed Sequence 0 workflow did not create a published Release or immutable
asset.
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
