# Separate Close Flow and Resident Surfaces

Status: ready-for-human

Spec: [../spec.md](../spec.md)

## Work

- 把 Close Choice、Close Preference、Direct Quit 与未保存更改响应收敛到 Management Session。
- 将 macOS menu bar 从 Management Window module 中拆成 Resident Surface
  adapter；Windows notification-area integration 由 liquid-glass-ui issue 17
  负责。
- 由 Application Lifecycle 协调 Management Window 与 Resident Surface。

## Acceptance

- macOS Management Window 关闭后 Resident Surface 不依赖原生窗口生命周期；
  Windows 的对应边界由 liquid-glass-ui issues 17 和 18 验收。
- Close Choice、记住选择、Direct Quit 与驻留重开行为保持不变。

## Comments

- 2026-07-29: Added Session-owned close decisions. Close Preference,
  remembered Close Choice failures, Direct Quit, and draft discard now pass
  through one typed management flow while native dialogs and labels remain
  platform-specific.
- 2026-07-29: Interface tests cover saved Resident preference, Direct Quit,
  remembered Exit preference, and persistence failure without cancelling the
  current Close Choice.
- 2026-07-29: Resident Surface extraction is still pending; Win32 notification
  area and AppKit menu-bar implementations remain embedded in their current
  Management Window modules, so this issue stays `ready-for-agent`.
- 2026-07-29: macOS Debug and Release builds and both core/settings tests pass
  after the Close Decision migration; Windows validation remains unavailable.
- 2026-07-29 second-batch boundary: extraction means the platform runtime owns
  `ManagementSession` and `ManagementOperationHost`; the Management Window can
  then be destroyed and recreated from the independent Resident Surface.
  Merely moving notification-area/menu-bar functions does not satisfy this
  acceptance boundary, so the issue remains `ready-for-agent`.
- 2026-07-30: Shared and macOS extraction remain in this ticket. Windows
  Resident/peripheral integration is owned by liquid-glass-ui issue 17 and
  cut-over cleanup by issue 18.
- 2026-07-30 macOS implementation: `MacApplicationRuntime` now owns the
  `ManagementSession`, `MacManagementOperationHost`, and shared
  `ApplicationLifecycle`. `MacResidentSurface` is an independent production
  target, so its AppKit status item and callbacks no longer depend on the
  Management Window implementation or native window lifetime.
- 2026-07-30 automated verification: Resident Surface tests cover idempotent
  show/hide, move ownership, callback dispatch, and destruction during a
  callback. On macOS 26.5.2 arm64, a cold `tray` launch registered as one
  `UIElement` process; `gui` restored the same PID as `Foreground`; native
  Direct Quit exited without a Close Choice. Debug and Release both passed
  all five CTest suites without compiler warnings.
- 2026-07-30 human acceptance remains `Pending`: click the installed app's
  Resident Surface to reopen and Direct Quit, exercise Close Choice and its
  remembered preference with a real unsaved Settings Draft, and verify with
  VoiceOver. Windows Resident Surface work remains with liquid-glass-ui
  issues 17 and 18. The issue is therefore `ready-for-human` rather than
  closed.
