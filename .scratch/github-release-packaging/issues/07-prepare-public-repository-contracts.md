# Prepare public repository policy and user documentation

Status: ready-for-human

Blocked by: 01, 03, 04

Spec: [../spec.md](../spec.md)

## Work

- Add/update MIT `LICENSE` with only `Copyright (c) 2026 Vault Auto Unlock contributors`; do not publish a personal author, company, private email, or verified-publisher claim.
- Prepare Chinese-first README and Release Notes templates with a short English overview/summary. Cover system ranges, architecture, install/upgrade/uninstall, unsigned status, SHA-256/provenance verification, plaintext password risk, third-party non-affiliation, current offline behavior, and support boundaries.
- Add `PRIVACY.md`, `SECURITY.md`, `CONTRIBUTING.md`, third-party notices, issue templates, and PR guidance. Route security reports to GitHub Private vulnerability reporting; do not promise a bounty, response time, CLA, or DCO.
- Distinguish SmartScreen, Defender/Protection History, Smart App Control, and enterprise App Control. State that Smart App Control has no per-app exception and provide no automated bypass. Order macOS first-open guidance exactly as the spec requires.
- Harden ignore/audit rules so the current `settings.ini`, Last Result/state, credentials, tokens, signing material, caches, generated binaries, personal paths, and personal evidence are never committed. Do not open the real Settings File while doing this work. The official release source must be a clean public Git checkout, not this workspace.
- Add repository configuration guidance for Issues/PRs, `needs-triage` templates, Private vulnerability reporting, Secret scanning, Push protection, Dependabot, and explicitly scoped CodeQL coverage.
- Require a human-selected owner/org before Draft creation and record the complete `owner/vault-auto-unlock` identity in Release Metadata and the verification matrix; until then the repository value remains `null` and no publishable gate may pass.

## Acceptance

- A clean public-Git-source audit contains no real state/credential, generated local binary, cache, private path, or personal evidence; synthetic fixtures are clearly named and contain no secret-derived value.
- Documentation uses Vault Auto Unlock identity consistently, preserves “1Password” only for the external target, and includes the non-affiliation statement without borrowed branding.
- Security guidance has no executable global/recursive bypass, no automatic security-setting mutation, and accurately distinguishes the Windows/macOS mechanisms in the spec.
- License, privacy, security-report, contribution, localization, unsigned-distribution, and plaintext-risk statements agree across files.
- No remote repository, issue, setting, push, tag, asset, or Release is created in this issue.
- Each repository-trust control names its evidence target (`tag/CI` or `exact Draft artifact`); local configuration inspection remains `Source` until the authorized public workflow runs.

## Comments

- GitHub-hosted settings named here remain a later human operation; local documentation/configuration alone is `Source` evidence.
- 2026-08-02 source audit: MIT, privacy, security, contribution, third-party, issue/PR, unsigned-distribution, plaintext-risk, and Chinese-first release documentation are present as local `Source` evidence.
- The full workspace audit intentionally fails on user-owned runtime/build material (`settings.ini`, `last-status.txt`, an old executable, object files, and one personal-path evidence document). This workspace is not a Git worktree, so the required tracked-source audit must run against the proposed public history without reading or deleting those files. Remote security settings remain `Pending`; no GitHub mutation occurred.
- 2026-08-02 documentation-only contract update: the public-repository issue now requires a clean public Git source and a human-selected owner before Draft, with explicit evidence targets and no local `Source`-to-`Pass` promotion. No status or remote setting changed.
