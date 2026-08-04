# Windows Pre-19045 Unsupported Platform Gate Pass Evidence

Gate ID: windows-pre-19045-unsupported-platform-gate
Status: Pass
Evidence Target: tag/CI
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

- Observed at (UTC): 2026-08-04T10:28:49Z
- Host or control environment: GitHub Actions Windows-2022 x64 build job on the canonical tag
- Observed 1Password stable version/build (acceptance sample only): Not applicable
- Procedure: The official Release build/test path ran the deterministic installer and application compatibility contracts that refuse Windows builds below 19045 before product operations.
- Result: The Windows x64 build/test job completed successfully and produced the exact unsigned current-user Setup; this is a floor-gate result, not a compatibility claim for unsupported systems.
- Redactions: Credentials, private paths, runtime data, and raw diagnostics were omitted.

## Reproduction

- Tool and version: GitHub Actions Windows-2022 x64 runner and repository PowerShell build/test path
- Command or UI path: Run `30900259989`, `Build and test the self-contained application`
- Input identity: Source commit `4ac30af919ef455e1642670fae54f1f3d576ad31`
- Output identity: Successful deterministic pre-19045 rejection contracts and exact Windows asset
