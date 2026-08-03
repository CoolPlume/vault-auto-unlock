# Official assets, checksums, SBOMs, and provenance (Build Sequence 1)

Gate ID: official-assets-checksum-sbom-provenance
Status: Pass
Evidence Target: exact Draft artifact
Official Draft: https://github.com/CoolPlume/vault-auto-unlock/releases/tag/v1.0.0
Source Commit: fbe105034fcb366383617cbed32df0beac346be7
Verification Commit: derived from this committed record
Workflow Run: https://github.com/CoolPlume/vault-auto-unlock/actions/runs/30816143097
Artifact SHA-256:
- VaultAutoUnlock-Windows-x64-20260803-v1.0.0-Setup.exe: 1a96dbb3bf004a5e3d10c9023b2c0e04d097c7f7daf407b2c7f7f210cac1082d
- VaultAutoUnlock-macOS-arm64-20260803-v1.0.0.dmg: 5ad6b7dbf46cab604d9b054e30dfaf6fa460063254749aa636a883041e0db1b5
- VaultAutoUnlock-Windows-x64-20260803-v1.0.0.spdx.json: a427e453d456c9a03c5ed4a901599e5291325d5517bfa81616da3d33734aff18
- VaultAutoUnlock-macOS-arm64-20260803-v1.0.0.spdx.json: 01a35d025315bd32c9b348941c31273f0ea22e027d1092856bf1f4f0804ffd9d
- SHA256SUMS.txt: 193208f7faaf4db65845e6dca9a8bfdc706cf0bfa3837dadd1eff2f073044cfa

## Observation

- Observed at (UTC): 2026-08-03T13:23:51Z
- Host or control environment: GitHub Draft release asset set 364225196, inspected through the authenticated Releases and Attestations APIs
- Observed 1Password stable version/build (acceptance sample only): Not applicable
- Procedure: Inspected the five uploaded asset names and sizes, compared each GitHub asset API `sha256` digest with the four entries in `SHA256SUMS.txt`, inspected both SPDX 2.3 documents, and queried the subject attestation for each digest.
- Result: The Draft contains exactly the five canonical assets. The manifest and API digests match; all five subjects have GitHub Attestation `https://github.com/CoolPlume/vault-auto-unlock/attestations/38573746`.
- Redactions: Temporary download paths, signed storage URLs, credentials, and raw attestation payloads were omitted.

## Reproduction

- Tool and version: GitHub Releases/Attestations API and SHA-256 manifest verifier
- Command or UI path: Inspect Draft `v1.0.0`, retrieve `SHA256SUMS.txt`, compare API asset digests, and query each `sha256:<digest>` attestation
- Input identity: Draft `v1.0.0`, source commit `fbe105034fcb366383617cbed32df0beac346be7`
- Output identity: five-asset set in Draft `364225196`; attestation reference `38573746`
