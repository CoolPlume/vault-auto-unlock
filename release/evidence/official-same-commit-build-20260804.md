# Official Same-Commit Build Pass Evidence

Gate ID: official-same-commit-build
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
- Host or control environment: GitHub Actions ubuntu-24.04, Windows-2022 x64, and macOS-26 arm64 jobs
- Observed 1Password stable version/build (acceptance sample only): Not applicable
- Procedure: The workflow validated the canonical request, built and tested the self-contained Windows application and unsigned Setup, built and tested the arm64 macOS application and unsigned DMG, generated both SPDX SBOMs, assembled exactly five assets, attested them, and updated the Draft.
- Result: All four jobs completed successfully from source commit `4ac30af919ef455e1642670fae54f1f3d576ad31`; the annotated `v1.0.0` tag and Draft target resolve to that commit.
- Redactions: Credentials, temporary runner paths, signed storage URLs, and raw diagnostics were omitted.

## Reproduction

- Tool and version: GitHub Actions pinned release workflow
- Command or UI path: `Build official Draft Release` run `30900259989`
- Input identity: Canonical tag `v1.0.0` at source commit `4ac30af919ef455e1642670fae54f1f3d576ad31`
- Output identity: Draft `364784763`, title `20260804 (1.0.0)`, with the exact five recorded assets
