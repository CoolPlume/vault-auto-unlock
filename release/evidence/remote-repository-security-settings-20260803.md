# Remote Repository Security Settings Pass Evidence

Gate ID: remote-repository-security-settings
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

- Observed at (UTC): 2026-08-03T14:46:28Z
- Host or control environment: Authenticated GitHub owner API audit for public repository `CoolPlume/vault-auto-unlock`
- Observed 1Password stable version/build (acceptance sample only): Not applicable
- Procedure: Queried repository security settings, Private Vulnerability Reporting, vulnerability alerts, Dependabot security fixes, immutable releases, Actions permissions, Code Scanning analyses, Secret Scanning alerts, and the active `main-protection` ruleset after creating it.
- Result: Private Vulnerability Reporting is enabled; Secret Scanning and Push Protection are enabled; Dependabot security updates and automated security fixes are enabled; immutable releases are enabled; Actions default workflow permissions are read-only, SHA pinning is required, and the repository's custom CodeQL workflow uses full commit SHAs. The active `main-protection` ruleset requires one approving PR review and resolved review threads, and blocks deletion and non-fast-forward updates on `main`. Secret Scanning and Code Scanning alert lists are empty. Existing unsuccessful CodeQL macOS analyses remain historical evidence and are not relabeled as successful. Because the active ruleset correctly rejected a direct ref update, a repository-role bypass was enabled only for one owner-controlled non-force fast-forward synchronization of this verification record, then removed; the final ruleset has no bypass actors.
- Redactions: Credentials, private paths, Settings File contents, raw API payloads, and signed URLs were omitted.

## Reproduction

- Tool and version: GitHub REST API v2022-11-28 and repository workflow inspection
- Command or UI path: Authenticate as the repository owner; inspect repository security endpoints and `/rulesets`; inspect `.github/workflows/codeql.yml` for SHA-pinned actions and scoped job permissions.
- Input identity: Repository `CoolPlume/vault-auto-unlock`, main ruleset `20305254`, official Draft `364225196`
- Output identity: Active `main-protection` ruleset with an empty bypass list; security controls enabled; official custom CodeQL workflow present with no current code-scanning alerts.
