# Normalize Probe and Current State

Status: ready-for-human

Spec: [../spec.md](../spec.md)

## Work

- 让 Unlock adapters 返回语义化 Current State、target readiness 与 indeterminate reason。
- 把原始计数收敛为 diagnostics，移除 Core 与 Views 的重复分类。
- 让 Probe 通过 Management Session 执行并忽略过期结果。

## Acceptance

- Current State 只有 glossary 规定的五种值。
- Ambiguous 仅作为 Indeterminate reason。
- Presentation 不使用原始计数推导 Current State。

## Comments

- 2026-07-29: Added semantic `CurrentState`, `LockTargetReadiness`, and
  `IndeterminateReason` values. Platform adapters now return
  credential-free `UnlockObservation` values with raw inspection data kept
  under `UnlockDiagnostics`.
- 2026-07-29: Routed the Windows probe through a composition-selected
  `UnlockObserver` and `ManagementSession`; Win32 and AppKit Views consume
  semantic observations rather than reclassifying raw counts. Probe
  generations continue to reject late completions.
- 2026-07-29: Added interface tests for all five Current State values,
  ambiguous observations, temporary target unavailability, failed probes,
  late results, and unlock failures that must not become Current State
  failures.
- 2026-07-29: macOS Debug and Release builds complete without new warnings;
  both `core` and `settings-macos` tests pass in each configuration. Windows
  MSVC Debug/Release build and Management Window smoke verification remain
  required before cross-platform completion.
- 2026-07-29: Windows build, test, native smoke, security, and result-reporting
  steps are documented in
  [`docs/windows-layered-refactor-handoff.md`](../../../docs/windows-layered-refactor-handoff.md).
  This issue remains `ready-for-human` until those checks pass on Windows.
- 2026-07-29 Windows partial closure: Debug/Release builds and both CTest
  targets passed. Isolated `probe` and case-insensitive `PROBE` each returned
  exit 0 with semantic `probe_verified_4_raw_0_compatible_0_lock_0_unlocked_0`;
  the Management Window and repeated UIA frame probes remained responsive.
- 2026-07-29 boundary: runtime fixtures for all five Current State values and
  stale-result timing were not recreated against a live 1Password surface; the
  corresponding interface tests pass, but native manual coverage remains
  `ready-for-human`.
- 2026-07-29 first-batch update: Probe completions now publish semantic
  `probe_*` Last Result codes through `ManagementSession`; interface tests
  cover every Current State/readiness/reason mapping. MSVC Debug/Release and
  all three CTest cases pass, while live five-state smoke remains pending.
- 2026-07-30: The shared Current State contract remains active. Current
  Windows runtime acceptance belongs to liquid-glass-ui issue 10 after the
  WinUI cut-over; prior Win32 evidence is historical only.
