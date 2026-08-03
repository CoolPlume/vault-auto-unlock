# Official same-commit build

Historical evidence: this `Pass` belongs to the abandoned Build Sequence 0
candidate and is retained for audit history only. It does not satisfy the
replacement Build Sequence 1 gate.

Gate ID: official-same-commit-build
Status: Pass
Evidence Target: tag/CI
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
- Host or control environment: GitHub Actions run 30800172331; macOS 26 arm64 and Windows 2022 x64 build jobs
- Observed 1Password stable version/build (acceptance sample only): Not applicable
- Procedure: The official workflow built the Windows Setup and macOS arm64 DMG from the canonical tag, generated both SPDX SBOMs, assembled the five-asset Draft, and completed all four jobs successfully.
- Result: Every build job checked out source commit `01a391097a204742df25f50282c552c7371c97e4`; the Draft target commit and asset set match that source identity.
- Redactions: No credentials, private paths, runtime data, or raw diagnostics were recorded.

## Reproduction

- Tool and version: GitHub Actions pinned release workflow
- Command or UI path: `Build official Draft Release` run `30800172331`
- Input identity: canonical tag `v1.0.0` at source commit `01a391097a204742df25f50282c552c7371c97e4`
- Output identity: Draft release `20260803 (1.0.0)` with five exact assets
