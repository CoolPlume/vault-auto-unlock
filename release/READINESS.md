# Stable release readiness

This file records epistemic status; it is not a substitute for evidence. A
stable Release must not be published unless every required row is `Pass` and
the required release identity and exact-artifact evidence are complete.

The public repository owner is recorded as `CoolPlume/vault-auto-unlock`. The
20260803 Build Sequence 1 Draft is being retired because artifact-affecting
macOS fixes landed and the Publish date rolled over. Its identity and outcome
remain in a Draft Abandonment Record. The active 20260804 Build Sequence 0
candidate has no official Draft yet; candidate-dependent gates must restart,
while repository security settings and the main ruleset remain evidenced.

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
| Canonical metadata | Pending | Await the official metadata job on the new `v1.0.0` tag; the 20260803 record is historical. |
| Clean tracked-source audit | Pending | Await a clean `scripts/audit_source_tree.py --tracked` result for the new candidate. |
| Automated source and contract checks | Pending | The source fix requires the metadata and platform contract suite to run again. |
| Localization and disabled update seam | Pending | Await the resource-bound localization and disabled no-I/O update checks on the new tag. |
| macOS pre-15 Unsupported Platform Gate | Pending | Await the deterministic pre-15 rejection gate on the new tag. |
| Windows pre-19045 Unsupported Platform Gate | Pending | Await the deterministic pre-19045 rejection gate on the new tag. |
| GitHub canonical same-commit build | Pending | Retire the old Draft/tag, create the new canonical tag, and run the official five-asset workflow. |
| Exact assets, checksums, SBOMs, and provenance | Pending | The old five-asset Draft is historical; new hashes, SBOMs, and attestations are required. |
| macOS Tahoe 26 arm64 acceptance | Pending | Must validate the exact downloaded Draft DMG, install/upgrade, Gatekeeper, TCC, real lock/unlock, startup/resident behavior, and both uninstall data choices. Record the exact observed stable 1Password version/build as an acceptance sample only, not a compatibility guarantee. |
| Windows 11 25H2 x64 acceptance | Fail | Existing Resident Lifecycle smoke did not finish second-instance redirection; a local source fix now follows the Windows App SDK capture-before-registration pattern, but exact Draft Setup acceptance and replacement host evidence have not run. A later exact-Draft `Pass` must link the historical `Fail`, never delete or relabel it. Record the exact observed stable 1Password version/build as an acceptance sample only. |
| macOS 15 Sequoia | Untested | Warning behavior is required; runtime compatibility testing is intentionally not required. |
| Windows build 19045-26199 | Untested | Warning behavior is required; runtime compatibility testing is intentionally not required. |
| Remote repository security settings | Pass | Authenticated owner API evidence confirms Private Vulnerability Reporting, Secret Scanning/Push Protection, Dependabot security updates, immutable releases, read-only default Actions permissions, SHA pinning, a SHA-pinned CodeQL workflow, and active `main-protection` ruleset `20305254` with PR review plus deletion/non-fast-forward protection. Historical unsuccessful CodeQL analyses remain retained. Evidence: `release/evidence/remote-repository-security-settings-20260803.md`. |
| Stable Publish | Blocked | The replacement Draft is not built yet; after it exists, macOS Tahoe remains `Pending` and Windows 11 25H2 retains the historical `Fail`. Keep Stable unpublished until every required row passes and the strict five-asset gate succeeds. |

Known Windows failure evidence:
`release/evidence/windows-resident-lifecycle-20260731.md`.

The active candidate Publish Date is `20260804`. The old 20260803 Draft and tag
are being retired under `release/evidence/draft-abandonment-20260804-v1.0.0.md`.
The replacement `v1.0.0` tag and official Draft will point to Build Sequence 0;
all candidate-dependent and lifecycle gates require direct acceptance.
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
