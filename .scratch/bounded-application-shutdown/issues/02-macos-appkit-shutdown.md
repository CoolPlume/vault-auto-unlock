# Make macOS close and termination asynchronous

Status: ready-for-human

Spec: [../spec.md](../spec.md)

Blocked by: 01

## Work

- Remove the hand-pumped synchronous AppKit sheet loop.
- Model unsaved changes and Close Choice as one non-reentrant asynchronous
  close flow.
- Route lifecycle exits through the native AppKit termination handshake.
- Enforce the two-second drain deadline and non-sensitive timeout fallback.

## Acceptance

- Close Choice Exit no longer freezes with the sheet visible.
- Direct Quit supersedes Close Choice but preserves unsaved-change handling.
- Idle, Probe, Unlock, Resident Mode, and Login Unlock exit paths satisfy the
  confirmed product contract.

## Comments

- 2026-07-29: Removed the hand-pumped RunLoop and all synchronous alert-modal
  loops from the macOS Management Window. Close Choice, unsaved changes,
  reload, reset, error, and information alerts now use asynchronous sheets or
  non-blocking fallback presentation.
- 2026-07-29: AppKit termination now uses `terminate:`,
  `applicationShouldTerminate:`, `NSTerminateLater`, and exactly one
  `replyToApplicationShouldTerminate:`. Confirmed exit hides the window and
  status item before cancellation/drain work, rejects reopen, and has an
  independent two-second hard deadline.
- 2026-07-29: Release UI smoke passed for Close Choice Exit, Direct Quit while
  Close Choice is open, and Direct Quit while the unsaved sheet is open. The
  unsaved Cancel path kept the app running; the temporary draft was discarded.
  The installed bundle then passed the same Close Choice Exit smoke and left no
  process or `shutdown_timeout` result.
