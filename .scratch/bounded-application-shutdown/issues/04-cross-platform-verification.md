# Verify bounded shutdown across platforms

Status: wontfix

Spec: [../spec.md](../spec.md)

Blocked by: 01, 02, 03

## Work

- Run shared and platform adapter tests.
- Build macOS Debug and Release without new warnings.
- Exercise the installed macOS app through Close Choice, Direct Quit,
  Resident Mode, and in-flight operation exits.
- Prepare exact Windows 11 24H2 build and runtime checks.

## Acceptance

- macOS verification distinguishes automated, build, signing, installed-app,
  and visible-behavior evidence.
- Windows is never reported as runtime-verified without a real Windows result.
- Any remaining human step uses the canonical `ready-for-human` status.

## Comments

- 2026-07-29 macOS automated: Debug and Release configure/build completed; all
  three CTest targets passed (`core`, `management-operation-host-macos`, and
  `settings-macos`).
- 2026-07-29 macOS delivery: the Release bundle passed strict deep codesign
  verification, was installed at `/Applications/OnePasswordAutoUnlock.app`,
  and the installed executable exactly matched the tested Release binary.
- 2026-07-29 macOS visible behavior: Close Choice Exit, Close Choice → Direct
  Quit, unsaved → Direct Quit → Cancel, and clean Direct Quit all behaved as
  specified. No app process remained; Last Result was not overwritten with
  `shutdown_timeout` on normal drain.
- Windows handoff: run both `clion-msvc-debug` and `clion-msvc-release`, then
  CTest including `management-operation-host-windows`. On Windows 11 24H2,
  smoke Close Choice Exit/Resident, tray Direct Quit during Close Choice,
  unsaved Save/Discard/Cancel, in-flight Probe/Unlock exit, Login Unlock
  auto-exit, reopen rejection, and the two-second non-cooperative fallback.
- 2026-07-30: The recorded macOS results remain historical evidence for the
  active shared contract. Current Windows and final cross-platform acceptance
  moved to liquid-glass-ui issue 10 after issues 14, 17, and 18; this legacy
  verification ticket has no remaining owner.
