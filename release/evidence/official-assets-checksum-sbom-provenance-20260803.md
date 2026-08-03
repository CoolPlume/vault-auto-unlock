# Official assets, checksums, SBOMs, and provenance

Historical evidence: this `Pass` belongs to the abandoned Build Sequence 0
candidate and is retained for audit history only. It does not satisfy the
replacement Build Sequence 1 gate.

Gate ID: official-assets-checksum-sbom-provenance
Status: Pass
Evidence Target: exact Draft artifact
Official Draft: https://github.com/CoolPlume/vault-auto-unlock/releases/tag/v1.0.0
Source Commit: 01a391097a204742df25f50282c552c7371c97e4
Verification Commit: derived from this committed record
Workflow Run: https://github.com/CoolPlume/vault-auto-unlock/actions/runs/30800172331
Artifact SHA-256:
- VaultAutoUnlock-Windows-x64-20260803-v1.0.0-Setup.exe: da011c675177d9fd4ef4062f4d23de1447a2f809ffc787ac4927881d1ac657c6
- VaultAutoUnlock-macOS-arm64-20260803-v1.0.0.dmg: 58403b1c26d302aa139c79408a026850f2a97d30a09e54a16cfec239b1ce5c7e
- VaultAutoUnlock-Windows-x64-20260803-v1.0.0.spdx.json: 1e765762debc1deec42c2379985765f3bd9dec6969ed2fd41ffda29590d4fdc1
- VaultAutoUnlock-macOS-arm64-20260803-v1.0.0.spdx.json: 37b74a05c2a59a7c5b99ace387cc541e3dde4371d5f5a4798acd34d3bd02a776
- SHA256SUMS.txt: 3372974257cb1d8374b69c5d96dc1b309cad2ea5db55641609dd25402f662ae9

## Observation

- Observed at (UTC): 2026-08-03T09:17:29Z
- Host or control environment: GitHub Draft release asset set `364095249`, inspected outside the repository
- Observed 1Password stable version/build (acceptance sample only): Not applicable
- Procedure: Downloaded exactly the five named assets, verified the four non-manifest entries with `SHA256SUMS.txt`, compared all five digests with the Draft asset metadata, and inspected both SPDX 2.3 documents.
- Result: The five files matched the following GitHub asset-attestation reference: `https://github.com/CoolPlume/vault-auto-unlock/attestations/38533785`. The Draft remained unpublished and had no unexpected attachments.
- Redactions: Temporary download paths and private host identity were omitted; no credentials or runtime data were recorded.

## Reproduction

- Tool and version: SHA-256 verifier plus GitHub release asset metadata
- Command or UI path: Download the five assets from the Draft and run `sha256sum --check SHA256SUMS.txt`; verify the asset metadata and attestation reference.
- Input identity: Draft tag `v1.0.0`, source commit `01a391097a204742df25f50282c552c7371c97e4`
- Output identity: five-asset set digest table above; attestation reference `38533785`
