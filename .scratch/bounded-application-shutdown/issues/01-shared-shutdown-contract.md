# Add the shared bounded shutdown contract

Status: ready-for-human

Spec: [../spec.md](../spec.md)

## Work

- Replace blocking UI-thread shutdown with an idempotent, asynchronous
  Management Session and Operation Host handshake.
- Propagate cancellation through Probe as well as Unlock.
- Suppress late presentation effects after termination begins.
- Add public-interface contract tests before implementation.

## Acceptance

- Tests cover immediate drain, in-flight cancellation, repeated shutdown, and
  stale completion suppression without asserting internal call order.
- No UI-thread path needs to call a blocking worker `join()`.

## Comments

- 2026-07-29: Implemented `ManagementSession::beginShutdown` and the
  non-blocking `ManagementOperationHost` contract. Shutdown invalidates active
  generations, suppresses late effects, rejects new work, and propagates a
  stop token through Probe as well as Unlock.
- 2026-07-29: Public contract tests pass in macOS Debug and Release. Platform
  adapter tests cover in-flight cancellation, deferred drain, idle drain, and
  post-shutdown work rejection.
