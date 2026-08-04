# Automated Contract Tests Pass Evidence

Gate ID: automated-contract-tests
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
- Host or control environment: Official GitHub Actions metadata, Windows x64, and macOS arm64 build jobs
- Observed 1Password stable version/build (acceptance sample only): Not applicable
- Procedure: The metadata job ran the complete Python contract suite; the Windows job ran the repository Release build/test path; the macOS job ran a fresh Release configure/build and the complete CTest suite before packaging.
- Result: Every official metadata and platform build/test step completed successfully before the five-asset Draft was assembled.
- Redactions: Credentials, private paths, runtime data, and raw test diagnostics were omitted.

## Reproduction

- Tool and version: GitHub Actions pinned release workflow with Python, CMake/CTest, MSBuild, and Xcode
- Command or UI path: Run `30900259989`; inspect the metadata, Windows, and macOS test steps
- Input identity: Source commit `4ac30af919ef455e1642670fae54f1f3d576ad31`
- Output identity: All official contract and platform build/test steps succeeded
