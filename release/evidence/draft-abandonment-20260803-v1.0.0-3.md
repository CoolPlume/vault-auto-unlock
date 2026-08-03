# Draft Abandonment Record: 20260803 v1.0.0 (4)

- Record status: `Completed`
- Record schema: `1`
- Created at (UTC): `2026-08-03T12:19:46Z`
- Completed or stopped at (UTC): `2026-08-03T12:46:21Z`
- Repository: `CoolPlume/vault-auto-unlock`
- Scope: `Unpublished Draft and canonical tag only`

## Why the Existing Candidate Cannot Continue

- Trigger: `accepted lifecycle gaps require artifact-affecting source fixes`
- Public-safe summary: Exact-Draft macOS inspection found that automatic legacy
  migration preserved Resident Startup, the SwiftUI host did not identify Login
  Item launches from the Open Application Apple Event, successful uninstall
  preparation did not hand off to Applications and bounded application exit,
  and an embedded startup-registration error could allow uninstall data removal
  to continue. The macOS DMG predates all four fixes. The CodeQL macOS job also
  used an unsupported combined-language manual-build configuration.
- Affected Release Metadata fields and old-to-new values: `Build Sequence 0 ->
  1. Semantic Version and Publish Date remain 1.0.0 and 20260803.`
- Stable Release check: `The recorded release is an unpublished,
  non-prerelease Draft; no Stable Release has been published.`

## Pre-Abandonment Snapshot

- Draft tag: `v1.0.0`
- Draft title/display version: `20260803 (1.0.0)`
- Draft target/source commit: `01a391097a204742df25f50282c552c7371c97e4`
- Draft verification commit: `02ccaa1e68b5ad65e96db0abdf5cd64d3b2479ed`
- Draft workflow run: `30800172331`
- Draft state observed at (UTC): `2026-08-03T09:17:29Z`
- Draft/prerelease state: `Draft: yes; prerelease: no`
- Draft release reference: `GitHub release ID 364095249`

| Role | File name | SHA-256 | Attestation or provenance reference |
| --- | --- | --- | --- |
| Windows x64 Setup | `VaultAutoUnlock-Windows-x64-20260803-v1.0.0-Setup.exe` | `da011c675177d9fd4ef4062f4d23de1447a2f809ffc787ac4927881d1ac657c6` | `https://github.com/CoolPlume/vault-auto-unlock/attestations/38533785` |
| macOS arm64 DMG | `VaultAutoUnlock-macOS-arm64-20260803-v1.0.0.dmg` | `58403b1c26d302aa139c79408a026850f2a97d30a09e54a16cfec239b1ce5c7e` | `https://github.com/CoolPlume/vault-auto-unlock/attestations/38533785` |
| Windows SPDX SBOM | `VaultAutoUnlock-Windows-x64-20260803-v1.0.0.spdx.json` | `1e765762debc1deec42c2379985765f3bd9dec6969ed2fd41ffda29590d4fdc1` | `https://github.com/CoolPlume/vault-auto-unlock/attestations/38533785` |
| macOS SPDX SBOM | `VaultAutoUnlock-macOS-arm64-20260803-v1.0.0.spdx.json` | `37b74a05c2a59a7c5b99ace387cc541e3dde4371d5f5a4798acd34d3bd02a776` | `https://github.com/CoolPlume/vault-auto-unlock/attestations/38533785` |
| Checksum manifest | `SHA256SUMS.txt` | `3372974257cb1d8374b69c5d96dc1b309cad2ea5db55641609dd25402f662ae9` | `https://github.com/CoolPlume/vault-auto-unlock/attestations/38533785` |
| Unexpected attachment | `None recorded` | `Not applicable` | `Not applicable` |

## Explicit Human Authorization

- Authorization status: `Approved`
- Authorization recorded at (UTC): `2026-08-03T12:19:46Z`
- Public-safe decision reference: `The current task grants full authority to
  continue improving the dual-platform release, synchronize it to GitHub, and
  use Git version control after previously directing that a release be made.`
- Authorized abandonment scope: `Retire only unpublished Draft release
  364095249 and the v1.0.0 candidate tag after confirming it is still Draft.`
- Replacement remote-operation scope: `Reuse Semantic Version 1.0.0, canonical
  tag v1.0.0, and the existing public asset names only for a clean Build
  Sequence 1 candidate built from the corrected source.`

## Authorized Outcome

- Draft outcome: `retired`
- Canonical tag outcome: `retired`
- Outcome observed at (UTC): `2026-08-03T12:46:21Z`
- Stable Release remained unpublished: `yes`
- Public-safe outcome summary: `GitHub confirmed that Draft release 364095249
  and its candidate v1.0.0 tag were removed while no Stable Release existed.
  The preserved hashes and provenance remain historical evidence only.`

## Replacement Release Identity

- Replacement Semantic Version: `1.0.0`
- Replacement Publish Date (Asia/Shanghai): `20260803`
- Replacement Build Sequence: `1` (the failed Sequence 0 workflow produced no
  published Release or immutable asset, so the replacement is the first clean
  same-day candidate)
- Replacement display version: `20260803 (1.0.0)`
- Replacement canonical tag: `v1.0.0`
- Replacement source commit: `Pending`
- Relationship to the abandoned tag: `Authorized clean reuse after retirement`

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
