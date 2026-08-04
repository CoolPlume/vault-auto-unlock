# Accept the exact macOS 26 arm64 release lifecycle

Status: ready-for-human

Blocked by: 09

Spec: [../spec.md](../spec.md)

## Work

- On a real macOS 26 Tahoe arm64 host, download the exact official draft DMG and record its hash, attestation, OS/build, hardware architecture, and prior installed/data/authorization state.
- Verify mount and drag installation, exact app/volume identity, the unsigned first-open disclosure and preferred Open Anyway path, new Accessibility authorization, and normal Manual Open.
- Exercise real 1Password Not Running/Locked/Unlocked behavior, Manual Unlock Test, Login Unlock, Resident Startup, Resident Mode, reopen, Close Choice, and Direct Quit without exposing the password in evidence. Record the exact stable 1Password version/build used as an acceptance sample; do not generalize it into a compatibility promise for every 1Password release.
- Starting from a controlled older installed application with synthetic test data, install the exact official Draft DMG through explicit app replacement and prove settings/password/preferences remain intact without retaining stale bundle files. Use a separate clean state for fresh installation; do not use a newer internal candidate as the upgrade target. Exercise identity migration from synthetic/controlled old state separately from live authorization evidence, copying only non-sensitive preferences, clearing password/startup state, and requiring fresh plaintext-risk acknowledgement before any new password save.
- Exercise both “准备卸载” data branches: default removal and explicit retention, including startup/resident cleanup, application Trash guidance, and manual Accessibility-entry guidance.
- Record any Gatekeeper/security behavior exactly as observed; an unexpected allow or block is evidence, not permission to change global security settings.

## Acceptance

- Every macOS row required by the spec is `Pass` against the exact recorded DMG; skipped, inaccessible, or simulated behavior remains `Pending`/`Source` and blocks publication.
- Every row declares its evidence target (`exact Draft artifact` or `real host`); local source/package checks remain `Source` and cannot become runtime `Pass`.
- The installed app is arm64, ad-hoc signed with Hardened Runtime, and truthfully lacks Developer ID, notarization, and staple. Only the exact named macOS 26 Tahoe arm64 baseline is no-advisory; other in-floor or above-baseline macOS versions remain `Untested` with an advisory.
- Upgrade preserves intended data; both uninstall data branches affect only allowlisted data; old app/data and TCC authorization are never falsely claimed as automatically deleted.
- Both uninstall branches clear Login Unlock/Resident Startup flags and application-owned startup registration, including the branch that retains allowed data.
- Credential-bound screenshots/logs are redacted and never contain a saved password or real Settings File content.
- Any failure keeps this issue and the Atomic Stable Release blocked.

## Comments

- Advisory-range macOS 15 compatibility testing is intentionally not part of this issue.
- 2026-08-02 readiness audit: no official Draft DMG, exact hash/attestation, macOS 26 host record, or real 1Password/install/upgrade/uninstall evidence exists. Every required lifecycle row remains `Pending`; local builds and fixture audits are only `Source`.
- 2026-08-02 documentation-only contract update: macOS acceptance now records the exact 1Password build as a sample, tests non-sensitive migration with fresh acknowledgement and startup clearing, and binds every row to an exact-artifact/real-host target. No status or runtime evidence changed.
- 2026-08-04 exact-Draft validation: the real Not Running branch failed twice with
  `timeout_no_password_field`, including the configured 90-second timeout. A sanitized
  post-failure probe then observed the compatible locked target. The current Official
  Draft remains failed and cannot receive macOS Pass Evidence.
- 2026-08-04 source diagnosis: headless process discovery used the run-loop-refreshed
  `NSWorkspace.runningApplications` snapshot. A credential-free native regression test
  reproduced the stale snapshot and passed after switching discovery to the live
  bundle-identifier query while retaining the official Team ID signature check. This is
  local source verification only; a new exact Official Draft and full real-host rerun are
  still required.
- 2026-08-04 replacement exact-Draft partial run: the 20260804 DMG hash, image structure,
  arm64/build identity, ad-hoc Hardened Runtime signature, SPDX linkage, provenance, and a
  credential-free Tahoe probe passed. The host has Gatekeeper globally disabled and the
  DMG lacks quarantine, so Open Anyway is not proved. Replacement installation/run awaits
  action-time confirmation; TCC, complete real 1Password scenarios, login/resident startup,
  controlled migration, and both uninstall branches remain `Pending`.
