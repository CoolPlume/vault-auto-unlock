# Build official dual-platform release and provenance workflows

Status: ready-for-human

Blocked by: 05, 06, 07

Spec: [../spec.md](../spec.md)

## Work

- Add GitHub Actions workflows that validate Release Metadata, build/test Windows x64 and macOS arm64 from the same clean public Git commit, and treat GitHub Actions as the sole official artifact origin.
- Use locked dependency restore, GitHub-hosted platform runners, full-SHA-pinned third-party Actions with version comments, read-only default permissions, and job-scoped minimum write permissions only for draft assets and attestations.
- Generate the exact Setup, DMG, two SPDX JSON SBOMs, and `SHA256SUMS.txt`; reject unlisted release assets, stale files, local-user state, architecture drift, version drift, and filename drift.
- Generate GitHub artifact attestations that connect each official artifact to repository/workflow/commit inputs. Do not add signing keys, personal tokens, long-lived secrets, Authenticode, Developer ID, or notarization.
- Create/update only a non-prerelease Draft Release after both platform build jobs pass. An update is permitted only when tag, source commit, and exact asset names remain unchanged; otherwise fail closed and require the explicitly authorized [Draft Abandonment Record procedure](../../../release/templates/draft-abandonment-record.md). Reuse of an unpublished Draft, canonical tag, or asset names is allowed only after that record retires the old candidate and narrow human authorization permits reuse; no silent retargeting or byte replacement is allowed. Keep publication a separate human gate, require both exact-artifact runtime matrices, and prevent local/manual asset substitution.
- Encode the Publish Date invariant: the checked-in date remains stale until a human authorizes the actual stable-publication date; if publication would cross an `Asia/Shanghai` date, fail and require manifest update, dual rebuild, and full revalidation.
- Keep the source implementation and the authorized operational run separate. The first human authorization must select and record the owner/org, initialize the public repository, configure pre-Draft security settings, push the canonical tag, and run this workflow to create the official Draft. That operation must stop at Draft and record the artifact source commit, workflow run, exact hashes, and attestation references for issue 09; later acceptance evidence is committed separately as a descendant verification commit. The canonical tag and Draft release target stay on `sourceCommit`; the verification commit must be its pushed descendant and never retargets the release.

## Acceptance

- Workflow/static tests prove every official asset is produced from one manifest/commit and named exactly as the spec requires.
- Permission audit shows read-only defaults, no unneeded write scope, no personal credential/signing secret, and every third-party Action pinned to a full SHA.
- SBOM/checksum/attestation tests cover both artifacts and agree with embedded identity/version/architecture.
- Source-only implementation does not authorize a remote mutation. A later explicitly authorized operational run may initialize the repository and create the official Draft, but it must not publish the Stable Release.
- Draft creation cannot make a runtime matrix `Pass`, and a local artifact cannot replace an attested official artifact.
- An artifact-affecting metadata change cannot silently retarget an existing Draft or move its tag. The workflow fails with the required explicit abandonment/rebuild direction, whose record captures the old exact assets, narrow authorization, outcome, and clean-rebuild reset without credentials or remote commands.
- Every workflow gate declares `tag/CI`, `exact Draft artifact`, or `real host` as its evidence target; local workflow/static checks remain `Source` until the named official target succeeds.
- The owner/org is required before Draft creation, and Stable publication requires a second independent human authorization handled by issue 12.

## Comments

- Public repository initialization, security configuration, canonical-tag push, and Draft creation belong to the explicitly authorized operational run described above. Stable publication remains issue 12's separate human action.
- 2026-08-02 source audit: the Draft-only workflow validates an existing canonical tag, records the checked-out commit, uses full-SHA-pinned Actions and least-privilege permissions, assembles the exact five asset roles, and requests GitHub attestations. Local workflow contract tests pass.
- No GitHub Actions run, official artifact, checksum set, SBOM, attestation, or Draft Release exists. This ticket is `ready-for-human`; source inspection cannot establish the official same-commit build or remote security gates.
- 2026-08-02 documentation-only contract update: workflow contracts now require clean public Git provenance, owner-before-Draft, two human authorization points, stale-until-authorized Publish Date handling, abandonment-gated unpublished Draft reuse, explicit evidence targets, and sourceCommit/descendant verification separation. No status or remote operation changed.
- 2026-08-04 CodeQL diagnosis: both macOS language jobs reached the production DMG
  build through a C/C++ tracer that ran the build shell under Rosetta, so the packager's
  ambient `uname -m` check reported `x86_64` even though the pre-initialization runner check
  had passed as arm64. A seconds-scale regression test reproduced that translated-process
  view. The packager now proves that the host can execute an arm64 system binary with the
  tracer injection removed only for that probe; the production build stays traced and the
  packaged executable remains independently required to be arm64-only. A new exact GitHub
  CodeQL run is still required before this is official CI evidence.
