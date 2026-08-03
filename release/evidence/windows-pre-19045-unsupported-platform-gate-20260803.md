# Windows Pre-19045 Unsupported Platform Gate Pass Evidence

Gate ID: windows-pre-19045-unsupported-platform-gate
Status: Pass
Evidence Target: tag/CI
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

- Observed at (UTC): 2026-08-03T14:16:50Z
- Host or control environment: GitHub Actions Windows x64 build job on the canonical `v1.0.0` tag
- Observed 1Password stable version/build (acceptance sample only): Not applicable
- Procedure: The Windows Release build/test path ran the deterministic compatibility test for rejecting pre-19045 systems before product operations.
- Result: The Windows x64 build and test job completed successfully; this is a platform-gate result, not a claim of compatibility on Windows versions below the deployment floor.
- Redactions: No credentials, Settings File contents, private paths, or raw diagnostics recorded.

## Reproduction

- Tool and version: GitHub Actions Windows x64 runner with the repository PowerShell build/test path
- Command or UI path: Run `30816143097` Windows `Build and test the self-contained application` step
- Input identity: Source commit `fbe105034fcb366383617cbed32df0beac346be7`
- Output identity: Successful Windows build/test step and Setup bound to the same source commit
