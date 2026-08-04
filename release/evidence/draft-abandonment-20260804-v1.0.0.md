# Draft Abandonment Record: 20260803 v1.0.0 (5)

- Record status: `Completed`
- Record schema: `1`
- Created at (UTC): `2026-08-04T09:45:36Z`
- Completed or stopped at (UTC): `2026-08-04T09:55:10Z`
- Repository: `CoolPlume/vault-auto-unlock`
- Scope: `Unpublished Draft and canonical tag only`

## Why the Existing Candidate Cannot Continue

- Trigger: `artifact-affecting source fixes and Publish-date rollover`
- Public-safe summary: The exact Build Sequence 1 Draft predates the merged
  macOS process-discovery fix and its CodeQL coverage corrections. The candidate
  also carries the previous Asia/Shanghai Publish date; a new candidate must
  embed the current date before official assets are rebuilt.
- Affected Release Metadata fields and old-to-new values: `publishDate
  20260803 -> 20260804; buildSequence 1 -> 0. Semantic Version remains 1.0.0.`
- Stable Release check: `The recorded release is an unpublished, non-prerelease
  Draft; no Stable Release has been published.`

## Pre-Abandonment Snapshot

- Draft tag: `v1.0.0`
- Draft title/display version: `20260803 (1.0.0)`
- Draft target/source commit: `fbe105034fcb366383617cbed32df0beac346be7`
- Draft verification commit: `derived from the prior committed acceptance records`
- Draft workflow run: `30816143097`
- Draft state observed at (UTC): `2026-08-04T09:45:36Z`
- Draft/prerelease state: `Draft: yes; prerelease: no`
- Draft release reference: `GitHub release ID 364225196`

| Role | File name | SHA-256 | Attestation or provenance reference |
| --- | --- | --- | --- |
| Windows x64 Setup | `VaultAutoUnlock-Windows-x64-20260803-v1.0.0-Setup.exe` | `1a96dbb3bf004a5e3d10c9023b2c0e04d097c7f7daf407b2c7f7f210cac1082d` | `https://github.com/CoolPlume/vault-auto-unlock/attestations/38573746` |
| macOS arm64 DMG | `VaultAutoUnlock-macOS-arm64-20260803-v1.0.0.dmg` | `5ad6b7dbf46cab604d9b054e30dfaf6fa460063254749aa636a883041e0db1b5` | `https://github.com/CoolPlume/vault-auto-unlock/attestations/38573746` |
| Windows SPDX SBOM | `VaultAutoUnlock-Windows-x64-20260803-v1.0.0.spdx.json` | `a427e453d456c9a03c5ed4a901599e5291325d5517bfa81616da3d33734aff18` | `https://github.com/CoolPlume/vault-auto-unlock/attestations/38573746` |
| macOS SPDX SBOM | `VaultAutoUnlock-macOS-arm64-20260803-v1.0.0.spdx.json` | `01a35d025315bd32c9b348941c31273f0ea22e027d1092856bf1f4f0804ffd9d` | `https://github.com/CoolPlume/vault-auto-unlock/attestations/38573746` |
| Checksum manifest | `SHA256SUMS.txt` | `193208f7faaf4db65845e6dca9a8bfdc706cf0bfa3837dadd1eff2f073044cfa` | `https://github.com/CoolPlume/vault-auto-unlock/attestations/38573746` |
| Unexpected attachment | `None recorded` | `Not applicable` | `Not applicable` |

## Explicit Human Authorization

- Authorization status: `Approved`
- Authorization recorded at (UTC): `2026-08-04T09:45:36Z`
- Public-safe decision reference: `The current task explicitly grants full
  authority to complete the GitHub release operation and publish when the
  documented gates permit it.`
- Authorized abandonment scope: `Retire only unpublished Draft release
  364225196 and the v1.0.0 candidate tag after confirming the Draft remains
  unpublished.`
- Replacement remote-operation scope: `Reuse Semantic Version 1.0.0 and the
  canonical v1.0.0 tag only after the old Draft and tag are retired; rebuild
  with Publish Date 20260804 and Build Sequence 0.`

## Authorized Outcome

- Draft outcome: `retired`
- Canonical tag outcome: `retired`
- Outcome observed at (UTC): `2026-08-04T09:55:10Z`
- Stable Release remained unpublished: `yes`
- Public-safe outcome summary: `GitHub confirmed that Draft release 364225196
  and its candidate v1.0.0 tag were removed while no Stable Release existed.
  The preserved hashes and provenance remain historical evidence only.`

## Replacement Release Identity

- Replacement Semantic Version: `1.0.0`
- Replacement Publish Date (Asia/Shanghai): `20260804`
- Replacement Build Sequence: `0`
- Replacement display version: `20260804 (1.0.0)`
- Replacement canonical tag: `v1.0.0`
- Replacement source commit: `4ac30af919ef455e1642670fae54f1f3d576ad31`
- Replacement workflow run: `30900259989`
- Replacement Official Draft: `364784763` (`Draft: yes; prerelease: no`)
- Replacement attestation: `https://github.com/CoolPlume/vault-auto-unlock/attestations/38766001`
- Relationship to the abandoned tag: `Authorized reuse after retirement`

## Required Clean Rebuild and Acceptance Reset

- [x] Record the exact unpublished Draft identity, asset hashes, and provenance.
- [x] Confirm authorization covers retirement and replacement identity.
- [x] Retire the old Draft and canonical tag, then record both outcomes here.
- [x] Regenerate and validate the 20260804 Release Metadata projections.
- [x] Run the official Draft workflow from the replacement tag.
- [x] Record new exact asset hashes, SBOMs, attestations, source commit, and
      workflow run.
- [ ] Rerun every required release gate and restart candidate-dependent and
      exact-artifact acceptance rows.
- [x] Retain historic `Fail` evidence; do not relabel it as `Pass`.
- [x] Do not carry any prior exact-artifact evidence forward.

A completed record will remain historical audit evidence only; it cannot satisfy
a Release Verification Matrix gate for the replacement Draft.
