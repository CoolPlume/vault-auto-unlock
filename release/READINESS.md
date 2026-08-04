# Stable release readiness

This file records epistemic status; it is not a substitute for evidence. A
stable Release must not be published unless every required row is `Pass` and
the required release identity and exact-artifact evidence are complete.

The public repository owner is recorded as `CoolPlume/vault-auto-unlock`. The
20260803 Build Sequence 1 Draft was retired because artifact-affecting macOS
fixes landed and the Publish Date rolled over. Its identity and outcome remain
in a Draft Abandonment Record. The active 20260804 Build Sequence 0 Official
Draft is bound to source commit `4ac30af919ef455e1642670fae54f1f3d576ad31`
and workflow run `30900259989`. Its exact five assets, candidate controls,
repository security settings, and main ruleset are evidenced.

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
| Canonical metadata | Pass | Run `30900259989` validated `20260804 (1.0.0)`, its projections, repository request, and canonical tag/source identity. |
| Clean tracked-source audit | Pass | The canonical-tag checkout passed `scripts/audit_source_tree.py --tracked` before either platform build. |
| Automated source and contract checks | Pass | The official Python contracts and both platform Release build/test paths passed before asset assembly. |
| Localization and disabled update seam | Pass | The resource-bound localization contracts and disabled no-I/O update provider passed on the canonical source. |
| macOS pre-15 Unsupported Platform Gate | Pass | The official macOS arm64 CTest path passed the deterministic pre-15 rejection contract. |
| Windows pre-19045 Unsupported Platform Gate | Pass | The official Windows x64 build/test path passed the deterministic pre-19045 rejection contracts. |
| GitHub canonical same-commit build | Pass | Both platform artifacts and SBOMs were built from `v1.0.0` at `4ac30af919ef455e1642670fae54f1f3d576ad31` in run `30900259989`. |
| Exact assets, checksums, SBOMs, and provenance | Pass | Draft `364784763` contains exactly five assets; API/local hashes, manifest, SPDX 2.3 structure, and all five signer-constrained attestations passed. |
| macOS Tahoe 26 arm64 acceptance | Pending | Exact DMG identity, packaging, provenance, and a credential-free Tahoe probe passed. Gatekeeper Open Anyway, replacement install, TCC, complete real 1Password, login/resident, migration, and both uninstall branches remain incomplete. |
| Windows 11 25H2 x64 acceptance | Fail | Existing Resident Lifecycle smoke did not finish second-instance redirection; a local source fix now follows the Windows App SDK capture-before-registration pattern, but exact Draft Setup acceptance and replacement host evidence have not run. A later exact-Draft `Pass` must link the historical `Fail`, never delete or relabel it. Record the exact observed stable 1Password version/build as an acceptance sample only. |
| macOS 15 Sequoia | Untested | Warning behavior is required; runtime compatibility testing is intentionally not required. |
| Windows build 19045-26199 | Untested | Warning behavior is required; runtime compatibility testing is intentionally not required. |
| Remote repository security settings | Pass | A candidate-specific owner API audit confirms the required controls, empty current alert lists, successful three-surface CodeQL coverage, and active `main-protection` ruleset `20305254` with no bypass actors. Evidence: `release/evidence/remote-repository-security-settings-20260804.md`. |
| Stable Publish | Blocked | The exact Draft exists and all non-lifecycle gates pass. macOS Tahoe remains `Pending` and Windows 11 25H2 x64 remains `Fail`; keep Stable unpublished until both pass and the strict five-asset gate succeeds. |

Known Windows failure evidence:
`release/evidence/windows-resident-lifecycle-20260731.md`.

The active candidate Publish Date is `20260804`. The old 20260803 Draft and tag
were retired under `release/evidence/draft-abandonment-20260804-v1.0.0.md`.
The replacement `v1.0.0` tag and Official Draft point to the Build Sequence 0
source commit. Candidate-dependent non-lifecycle gates have been re-established;
both lifecycle gates still require direct acceptance.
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
