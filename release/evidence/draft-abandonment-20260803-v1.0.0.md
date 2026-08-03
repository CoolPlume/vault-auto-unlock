# Draft Abandonment Record: 20260803 v1.0.0

- Record status: `Completed`
- Record schema: `1`
- Created at (UTC): `2026-08-03T08:16:00Z`
- Completed or stopped at (UTC): `2026-08-03T08:19:00Z`
- Repository: `CoolPlume/vault-auto-unlock`
- Scope: `Unpublished Draft and canonical tag only`

## Why the Existing Candidate Cannot Continue

- Trigger: `workflow/provenance invalidated`
- Public-safe summary: Both official workflow runs completed without creating a
  Draft because the Windows job could not locate the required Visual Studio
  toolchain on the `windows-2025` image. The macOS job passed, but no asset set
  was assembled. The normal updater must not reuse this failed candidate run.
- Affected Release Metadata fields and old-to-new values: `None; Release
  Metadata remains 20260803 (1.0.0), Build Sequence 0.`
- Stable Release check: `No Stable Release or Draft was present when recorded.`

## Pre-Abandonment Snapshot

- Draft tag: `v1.0.0`
- Draft title/display version: `20260803 (1.0.0)`
- Draft target/source commit: `281c1ff8fc4df30f561a27c41e804eab1ebd9d6f`
- Draft verification commit: `None`
- Draft workflow runs: `30796074116`, `30796094809`
- Draft state observed at (UTC): `2026-08-03T08:14:00Z`
- Draft/prerelease state: `Draft: not created; prerelease: not applicable`
- Draft release reference: `Not available`

| Role | File name | SHA-256 | Attestation or provenance reference |
| --- | --- | --- | --- |
| Windows x64 Setup | `Not available` | `Not available` | `Not available` |
| macOS arm64 DMG | `Not available` | `Not available` | `Not available` |
| Windows SPDX SBOM | `Not available` | `Not available` | `Not available` |
| macOS SPDX SBOM | `Not available` | `Not available` | `Not available` |
| Checksum manifest | `Not available` | `Not available` | `Not available` |
| Unexpected attachment | `None` | `Not available` | `Not available` |

## Explicit Human Authorization

- Authorization status: `Approved`
- Authorization recorded at (UTC): `2026-08-03T08:16:00Z`
- Public-safe decision reference: `The current task explicitly authorizes full
  repository and release operation, including continuation after this failed
  Draft-preparation run.`
- Authorized abandonment scope: `Retire this unpublished candidate tag and
  any associated unpublished Draft state, if present.`
- Replacement remote-operation scope: `Reuse v1.0.0, v1.0.0 asset names, and
  20260803 metadata only after the failed tag is retired and the corrected
  source is tagged.`

## Authorized Outcome

- Draft outcome: `not found`
- Canonical tag outcome: `retired and recreated only after retirement`
- Outcome observed at (UTC): `2026-08-03T08:19:00Z`
- Stable Release remained unpublished: `yes`
- Public-safe outcome summary: `The failed tag was deleted after confirming that
  no Draft or Stable Release existed. A replacement annotated tag with the same
  canonical text now points to the corrected source commit; no prior asset bytes
  or exact-artifact evidence were carried forward.`

## Replacement Release Identity

- Replacement Semantic Version: `1.0.0`
- Replacement Publish Date (Asia/Shanghai): `20260803`
- Replacement Build Sequence: `0`
- Replacement display version: `20260803 (1.0.0)`
- Replacement canonical tag: `v1.0.0`
- Replacement source commit: `790ba38a05795fdc340ae94ddce1581c000edd67`
- Relationship to the abandoned tag: `Authorized reuse after retirement`

## Required Clean Rebuild and Acceptance Reset

- [x] Regenerate and validate the Release Metadata projections.
- [x] Confirm authorization covers replacement tag and Draft creation.
- [ ] Run the official Draft workflow from the replacement tag.
- [ ] Record new exact asset hashes, SBOMs, attestations, source commit, and
      workflow run.
- [ ] Rerun every required release gate and restart candidate-dependent and
      exact-artifact acceptance rows.
- [x] Retain historic `Fail` evidence; do not relabel it as `Pass`.
- [x] Do not carry any prior exact-artifact evidence forward.
