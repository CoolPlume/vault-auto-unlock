# Accept the exact Windows 11 25H2 x64 release lifecycle

Status: ready-for-human

Blocked by: 09

Spec: [../spec.md](../spec.md)

Runbook: [Windows 11 25H2 acceptance runbook](../../../release/WINDOWS_25H2_ACCEPTANCE_RUNBOOK.md)

Windows Codex handoff: [runbook section 14](../../../release/WINDOWS_25H2_ACCEPTANCE_RUNBOOK.md#14-在-windows-端让-codex-继续)

## Work

- On a real Windows 11 25H2 x64 host at build `26200` or later, download the exact official draft Setup and record its hash, attestation, OS/build, architecture, security-policy state, and prior installed/data/startup state.
- Verify current-user installation without elevation, exact install root, complete self-contained payload, Start menu shortcut, default-checked desktop shortcut, default-unchecked launch option, installed-apps entry, and no implicit Login Unlock/Resident Startup.
- Exercise Manual Open, real 1Password Not Running/Locked/Unlocked behavior, Manual Unlock Test, Login Unlock, Resident Startup/Resident Mode, close/reopen, second-instance activation redirection, and bounded Direct Quit. Record the exact stable 1Password version/build used as an acceptance sample; do not generalize it into a compatibility promise for every 1Password release.
- Starting from a controlled older installed Setup with synthetic test data, run the exact official Draft Setup as the upgrade and prove normal shutdown plus settings/data retention. Then invoke the controlled older Setup to verify downgrade refusal; do not use a newer internal Setup as the upgrade target.
- Exercise explicit Legacy Portable Settings Import with controlled synthetic data, requiring the blocking plaintext-risk acknowledgement before copying a password and keeping Login Unlock/Resident Startup disabled after import. Then exercise uninstall with default data removal and explicit retention; verify startup flags are cleared in both branches, allowlisted cleanup, and absence of executable leftovers in the retain branch.
- Record SmartScreen, Defender, Smart App Control, or enterprise policy behavior without changing it programmatically; verify the external guidance remains reachable when Setup itself cannot start.

## Acceptance

- Every Windows row required by the spec is `Pass` against the exact recorded Setup; skipped, simulated, or source-only behavior blocks publication.
- Every row declares its evidence target (`exact Draft artifact` or `real host`); local source/package checks remain `Source` and cannot become runtime `Pass`.
- Second-instance activation redirection finishes successfully; the prior `AppInstance` failure remains historical evidence and is linked through supersession metadata, never erased or overwritten.
- Only the exact named Windows 11 25H2 x64 baseline contract is no-advisory; other in-floor or above-baseline Windows versions remain `Untested` with an advisory.
- Install/upgrade/uninstall paths satisfy the exact scope, defaults, data retention, version gates, and no-elevation contract.
- Evidence records that binaries are unsigned/unknown publisher and makes no reputation, antivirus, or enterprise-policy guarantee.
- Credential-bound evidence is redacted and never contains a saved password or real Settings File content.

## Comments

- Windows builds `19045-26199` remain deliberately `Untested`; no warning-range compatibility run is required.
- 2026-08-02 readiness audit: no official Draft Setup, exact hash/attestation, or replacement Windows 11 25H2 lifecycle evidence exists. The historical second-instance activation-redirection failure remains `Fail`, not `Pending`, and continues to block the Atomic Stable Release.
- 2026-08-02 local source follow-up: `windows/app/main.cpp` now captures `AppActivationArguments` before `FindOrRegisterForKey`, then performs the async redirection with agile WinRT references on the MTA thread. The historical `Fail` is retained; this source change is not Windows runtime evidence and requires a replacement exact-Draft run on Windows 11 25H2.
- 2026-08-02: Added the Windows 11 25H2 runbook for local source diagnostics, unsigned Setup lifecycle, evidence redaction, and later exact-Draft acceptance. It does not authorize remote or Stable publication actions.
- 2026-08-02 documentation-only contract update: Windows acceptance now records the exact 1Password build as a sample, gates import password copying on acknowledgement, clears startup flags in both uninstall branches, and preserves the historical failure through supersession. No status or runtime evidence changed.
- 2026-08-02 handoff audit: no post-fix Windows build, resident lifecycle, Setup lifecycle, or exact-Draft evidence has synced back. The runbook now contains a copy-paste Windows Codex continuation task; local results cannot promote the retained `Fail` gate.
- 2026-08-03 Windows local source run: Release build, contracts, launch routing, ResidentActivation, full Resident lifecycle, second-instance redirection, payload audit, and unsigned Setup construction passed on Windows 11 25H2 build 26200. Fresh install, user-controlled Setup/security review, real 1Password flows, import, both uninstall branches, controlled upgrade/downgrade, and exact-Draft acceptance remain incomplete; the matrix stays `Fail`.
- 2026-08-03 synchronized final local result: fresh current-user install, default options, real 1Password `8.12.30.21` sample flows, Legacy Portable Settings Import, and both uninstall data branches passed against the local unsigned Setup. Upgrade and downgrade remain `Pending` without a controlled Setup below `1.0.0`; exact-Draft identity, five-asset hashes/provenance, macOS Tahoe acceptance, and official release controls remain required. The matrix stays `Fail`.
- 2026-08-04 replacement candidate: the exact Draft Setup is now available as
  `VaultAutoUnlock-Windows-x64-20260804-v1.0.0-Setup.exe` with SHA-256
  `07d02df452e587074ab30a9a41be9b769302c9fb63f968b23a665bfcd1afcfca`, and its
  source/workflow/provenance identity passed. No eligible Windows 11 25H2 x64 host is
  available locally: the Parallels guest is ARM64, and CrossOver or emulation cannot replace
  the required real-host evidence. A controlled Setup below `1.0.0` is also still required
  for upgrade retention and downgrade refusal. The active row remains historical `Fail`.
