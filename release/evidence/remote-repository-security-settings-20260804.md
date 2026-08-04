# Remote Repository Security Settings Pass Evidence

Gate ID: remote-repository-security-settings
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

- Observed at (UTC): 2026-08-04T10:48:12Z
- Host or control environment: Authenticated GitHub owner API audit for public repository `CoolPlume/vault-auto-unlock`
- Observed 1Password stable version/build (acceptance sample only): Not applicable
- Procedure: Re-queried repository security controls, Actions permissions, alert surfaces, immutable release policy, the custom CodeQL workflow, and active ruleset `20305254` after the replacement candidate and Draft were created.
- Result: Private Vulnerability Reporting, Secret Scanning and Push Protection, Dependabot security updates and automated fixes, and immutable releases are enabled. Actions default permissions are read-only and SHA pinning is required. The custom CodeQL workflow is SHA-pinned and its Windows C++, macOS C++/Objective-C++, and Swift jobs have passed; current Code and Secret Scanning alert lists are empty. `main-protection` is active, requires PR review, blocks deletion and non-fast-forward updates, and has no bypass actors.
- Redactions: Credentials, private paths, signed URLs, raw API payloads, and security-sensitive identifiers other than public repository controls were omitted.

## Reproduction

- Tool and version: GitHub REST API v2022-11-28 and repository workflow inspection
- Command or UI path: Authenticate as repository owner; inspect security endpoints, Actions permissions, current alerts, CodeQL results, and `/rulesets/20305254`
- Input identity: Repository `CoolPlume/vault-auto-unlock`, source commit `4ac30af919ef455e1642670fae54f1f3d576ad31`, Draft `364784763`
- Output identity: Active protected `main` with empty bypass list and the required repository security controls enabled
