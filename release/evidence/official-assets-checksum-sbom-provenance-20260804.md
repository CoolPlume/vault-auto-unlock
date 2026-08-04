# Official Assets, Checksums, SBOMs, and Provenance Pass Evidence

Gate ID: official-assets-checksum-sbom-provenance
Status: Pass
Evidence Target: exact Draft artifact
Official Draft: https://github.com/CoolPlume/vault-auto-unlock/releases/tag/v1.0.0
Source Commit: 4ac30af919ef455e1642670fae54f1f3d576ad31
Verification Commit: derived from this committed record
Workflow Run: https://github.com/CoolPlume/vault-auto-unlock/actions/runs/30900259989
Artifact SHA-256:
- VaultAutoUnlock-Windows-x64-20260804-v1.0.0-Setup.exe: 07d02df452e587074ab30a9a41be9b769302c9fb63f968b23a665bfcd1afcfca
- VaultAutoUnlock-macOS-arm64-20260804-v1.0.0.dmg: 9488469f96abc471929ceb7d2685fa915d0d8af8bd30b0c5f5e6d6cd9ada6478
- VaultAutoUnlock-Windows-x64-20260804-v1.0.0.spdx.json: 9d57b92ebefe8d93ab96b057f3cd1d285ffdb6b91e0113b86a16762ba46a1b1c
- VaultAutoUnlock-macOS-arm64-20260804-v1.0.0.spdx.json: e3041aca8d213a8fe25c38ac99baf38eff5df4a541b84461414a7cf579cb3c71
- SHA256SUMS.txt: 1fb05872784433cde9abfa404d5e9dc27618e295658ae2c164ecf3fd062942a8

## Observation

- Observed at (UTC): 2026-08-04T10:47:30Z
- Host or control environment: GitHub Draft `364784763` plus an isolated local directory containing exactly the five downloaded assets
- Observed 1Password stable version/build (acceptance sample only): Not applicable
- Procedure: Compared all release API digests and sizes, downloaded the exact assets, verified the four manifest entries, checked both documents as SPDX 2.3 with package data, and cryptographically verified every asset against the repository, source commit, tag ref, and pinned signer workflow.
- Result: The Draft is unpublished and non-prerelease and contains exactly the five canonical assets. All local hashes match the API and `SHA256SUMS.txt`; each subject verifies against attestation `https://github.com/CoolPlume/vault-auto-unlock/attestations/38766001` from `.github/workflows/release-draft.yml` at source commit `4ac30af919ef455e1642670fae54f1f3d576ad31`.
- Redactions: Credentials, temporary download paths, signed storage URLs, and raw attestation bundles were omitted.

## Reproduction

- Tool and version: GitHub Releases API, GitHub CLI attestation verifier, SHA-256 verifier, and jq
- Command or UI path: Inspect Draft `364784763`; verify the exact five downloaded files and the downloaded Sigstore bundle with repository, source, ref, and signer constraints
- Input identity: Draft `v1.0.0`, source commit `4ac30af919ef455e1642670fae54f1f3d576ad31`
- Output identity: Five verified subjects under attestation `38766001`
