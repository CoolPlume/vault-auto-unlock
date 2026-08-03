# Stable release readiness

This file records epistemic status; it is not a substitute for evidence. A
stable Release must not be published unless every required row is `Pass` and
the required release identity and exact-artifact evidence are complete.

The public repository owner is recorded as `CoolPlume/vault-auto-unlock`. The
Build Sequence 0 Draft was retired because artifact-affecting lifecycle fixes
were required. Its identity and completed retirement outcome remain in a Draft
Abandonment Record. Build Sequence 1 now has an official Draft and verified
tag/CI and asset evidence; host acceptance and repository security remain open.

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
| Canonical metadata | Source | `release/release.json` and its checked-in Xcode/MSBuild projections agree on the authorized candidate `20260803 (1.0.0)`, which is the identity used by the official tag build and Draft assets. Host acceptance remains required. |
| Clean tracked-source audit | Pass | Build Sequence 1 run `30816143097` completed `scripts/audit_source_tree.py --tracked` in the clean metadata checkout. Evidence: `release/evidence/clean-source-audit-20260803-sequence1.md`. |
| Automated source and contract checks | Source | The official metadata job ran the Python contract suite; local macOS localization/frontend contracts, focused CMake tests, and SwiftUI arm64 compilation cover the current fixes. Host runtime checks remain outside this source gate, so the row stays `Source`. |
| Localization and disabled update seam | Source | macOS String Catalog coverage, Windows `.resw`/`x:Uid`, Win32 pre-XAML/resident/version-warning resources, and the Inno zh-Hans resource are statically audited. The disabled update provider has no I/O. Exact-artifact UI/runtime checks remain pending. |
| macOS pre-15 Unsupported Platform Gate | Source | Deterministic source tests cover rejection before product operations. This may become `Pass` only after the exact official source commit records the platform-gate test result; it is not pre-15 compatibility acceptance. |
| Windows pre-19045 Unsupported Platform Gate | Source | Deterministic source tests cover rejection before product operations. This may become `Pass` only after the exact official source commit records the platform-gate test result; it is not pre-19045 compatibility acceptance. |
| GitHub canonical same-commit build | Pass | Run `30816143097` built both platforms and completed the Draft workflow from `v1.0.0` at `fbe105034fcb366383617cbed32df0beac346be7`. Evidence: `release/evidence/official-same-commit-build-20260803-sequence1.md`. |
| Exact assets, checksums, SBOMs, and provenance | Pass | Draft `364225196` contains the exact five assets. GitHub asset API digests match `SHA256SUMS.txt`; each subject has attestation `38573746`. Evidence: `release/evidence/official-assets-checksum-sbom-provenance-20260803-sequence1.md`. |
| macOS Tahoe 26 arm64 acceptance | Pending | Must validate the exact downloaded Draft DMG, install/upgrade, Gatekeeper, TCC, real lock/unlock, startup/resident behavior, and both uninstall data choices. Record the exact observed stable 1Password version/build as an acceptance sample only, not a compatibility guarantee. |
| Windows 11 25H2 x64 acceptance | Fail | Existing Resident Lifecycle smoke did not finish second-instance redirection; a local source fix now follows the Windows App SDK capture-before-registration pattern, but exact Draft Setup acceptance and replacement host evidence have not run. A later exact-Draft `Pass` must link the historical `Fail`, never delete or relabel it. Record the exact observed stable 1Password version/build as an acceptance sample only. |
| macOS 15 Sequoia | Untested | Warning behavior is required; runtime compatibility testing is intentionally not required. |
| Windows build 19045-26199 | Untested | Warning behavior is required; runtime compatibility testing is intentionally not required. |
| Remote repository security settings | Pending | Read-only audit confirms Private Vulnerability Reporting is disabled, `main` is unprotected, and no ruleset is configured. Dependabot configuration is committed; an authenticated owner must enable and record Private Vulnerability Reporting, secret scanning/push protection, security updates, code scanning, immutable releases, and least-privilege branch/input settings before Publish. |
| Stable Publish | Blocked | The official Draft exists, but macOS Tahoe lifecycle is `Pending`, Windows 11 25H2 lifecycle retains the historical `Fail`, and repository security settings are not verified. Keep the Draft unpublished until those rows pass, the strict gate succeeds from a clean checkout with the five assets, and the Publish Date matches the current Asia/Shanghai date. |

Known Windows failure evidence:
`release/evidence/windows-resident-lifecycle-20260731.md`.

The candidate Publish Date is `20260803`. The old Draft and tag were observed
as unpublished and retired. The replacement `v1.0.0` tag and official Draft now
point to Build Sequence 1; lifecycle and security gates still require direct
acceptance.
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
