# Add bounded Win32 application shutdown

Status: wontfix

Spec: [../spec.md](../spec.md)

Blocked by: 01

## Work

- Retain native Task Dialog interactions.
- Move confirmed exit into a non-blocking Win32 message-loop shutdown state.
- Cancel active work, remove the Management Window and notification-area
  surface, and enforce the same two-second deadline.
- Best-effort record `shutdown_timeout` before deadline fallback without
  delaying process termination.

## Acceptance

- Windows retains native Close Choice and unsaved-change dialogs.
- Window destruction and message-loop teardown never synchronously wait on an
  in-flight worker.
- Shared tests pass; Windows 11 24H2 runtime verification is explicitly handed
  off when no Windows environment is available.

## Comments

- 2026-07-29: Implemented the Win32 message-loop shutdown handshake, shared
  lifetime worker host, cooperative Probe/Unlock cancellation, immediate
  surface removal, reopen rejection, and the independent two-second
  `ExitProcess` fallback. Close Choice remains a native Task Dialog; Direct
  Quit can supersede that dialog while an unsaved dialog remains protected.
- 2026-07-29: Added a Windows-only Operation Host test target for non-blocking
  cancellation/drain behavior. Source and portable shared tests were reviewed
  on macOS; an MSVC build and Windows 11 24H2 runtime verification remain
  required before reporting this platform as runtime-verified.
- 2026-07-30: Historical Win32 adapter. The shared shutdown contract remains
  active, but WinUI dispatch/lifecycle ownership moved to liquid-glass-ui
  issues 14, 17, and 18. Do not perform new acceptance against this ticket.
