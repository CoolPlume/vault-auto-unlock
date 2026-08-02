# Bounded Application Shutdown

> **Windows architecture update (2026-07-30):** The shared two-second shutdown
> contract and macOS implementation remain active. The Win32 message-loop
> adapter below is historical; liquid-glass-ui issues 14, 17, and 18 own its
> WinUI application-host replacement, and issue 10 owns runtime acceptance.

## Problem

On macOS, choosing Exit from Close Choice can leave the sheet and Management
Window frozen until the process is force-quit. The AppKit adapter converts an
asynchronous sheet into a synchronous result by manually pumping a nested run
loop. Both platform Operation Hosts also perform unbounded worker-thread joins
during UI teardown, so Windows and macOS can both violate Functional Parity
when Probe or Unlock does not return promptly.

## Product Contract

- Close Choice, Close Preference, Direct Quit, Resident Mode, and unsaved
  Management Window changes retain their domain meanings.
- macOS presents Close Choice and unsaved-change decisions as asynchronous
  native sheets. A running WinUI Management Window uses `ContentDialog`;
  `TaskDialog` is limited to failures before XAML starts.
- Only one close flow may be active. Repeated window-close requests coalesce.
- Direct Quit supersedes a pending Close Choice, but it never bypasses
  unsaved-change protection.
- Once exit is confirmed, Management Window and Resident Mode surfaces
  disappear immediately and reopen requests are ignored.
- Close Choice Exit, Direct Quit, and lifecycle-hosted exit after Login Unlock
  use one idempotent, non-blocking shutdown handshake.
- Probe and Unlock consume cancellation throughout their work; platform
  automation calls are bounded.
- Normal cleanup has two seconds to drain. The native Application Lifecycle
  then best-effort records `shutdown_timeout` without sensitive diagnostics
  and ends the process without entering a blocking worker destructor.
- Headless `probe`, `test`, and `autounlock` commands retain synchronous exit
  behavior.

## Confirmed Test Seams

### Shared Management seam

Tests call the public Management Session and Operation Host interfaces and
verify that shutdown:

- invalidates active presentation generations and suppresses late effects;
- requests cancellation once and remains idempotent;
- reports worker drain asynchronously rather than joining on the UI thread;
- completes immediately when no operation is active.

### Native Application Lifecycle seam

Platform tests or smoke verification observe only native behavior:

- Close Choice and Direct Quit preserve unsaved-change protection;
- confirmed exit removes visible surfaces and rejects reopen;
- idle and in-flight Probe/Unlock exits end within two seconds plus a small
  test scheduling margin;
- a non-cooperative worker reaches the deadline fallback and records only
  `shutdown_timeout`;
- Resident choice keeps the process alive and can reopen the Management Window.

## Verification Boundary

macOS Debug and Release builds, automated tests, and installed-app smoke
verification cover the AppKit adapter. Shared contract tests remain current.
The legacy Win32 implementation and its evidence are historical; current
Windows 11 24H2 build, UIA, `ContentDialog`, notification-area, and
process-deadline acceptance runs only after the WinUI cut-over through
liquid-glass-ui issue 10.

## Decisions

- [Domain glossary](../../CONTEXT.md)
- [ADR-0035](../../docs/adr/0035-use-nonblocking-bounded-shutdown-handshakes.md)
