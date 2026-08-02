# Move Unlock and Cancellation behind the Operation Host

Status: ready-for-human

Spec: [../spec.md](../spec.md)

## Work

- 建立 `ManagementOperationHost` interface 及 macOS 与测试 adapters；WinUI
  DispatcherQueue adapter 由 liquid-glass-ui issue 14 负责。
- 让 Manual Unlock Test、取消、generation 和完成回送由 Session/Host 协作管理。
- 保留同步、可取消的 Application Unlock workflow 和平台原生 UI-thread dispatch。

## Acceptance

- Native Views 不再直接持有 Probe/Unlock `std::jthread`。
- 销毁、取消和过期完成均由 interface tests 覆盖。
- Background Result Notification 与 Last Result 行为保持不变。

## Comments

- 2026-07-29: Added the management-owned `ManagementOperationHost`
  interface with typed Probe/Unlock tasks, UI-thread completions, cancellation,
  and shutdown. `ManagementSession` now owns generation handling and emits
  typed credential-free effects only after accepting the matching completion.
- 2026-07-29: Added Win32 message-queue and AppKit main-queue Host adapters;
  Native Management Windows no longer own `std::jthread`, stop tokens, or
  completion generations. Windows unlock attempts use an operation-scoped
  COM/UIAutomation adapter injected through Application.
- 2026-07-29: Interface tests cover duplicate starts, successful typed effects,
  cancellation, stale completions, and Host shutdown during Session teardown.
- 2026-07-29: macOS Debug and Release builds and both core/settings tests pass
  without new warnings. Windows MSVC Debug/Release build, tests, and native
  smoke verification remain required.
- 2026-07-29: Windows build, test, native smoke, security, and result-reporting
  steps are documented in
  [`docs/windows-layered-refactor-handoff.md`](../../../docs/windows-layered-refactor-handoff.md).
  This issue remains `ready-for-human` until those checks pass on Windows.
- 2026-07-29 Windows partial closure: the Win32 operation host compiled in
  clean Debug/Release builds; both test suites passed, and Management Window
  resize/scroll/probe plus Resident hide/reopen/Direct Quit smoke stayed
  responsive.
- 2026-07-29 boundary: `test --timeout 30` and `autounlock --timeout 90`
  intentionally ran without a saved credential and returned stable code 4.
  A real saved-credential unlock, cancellation, notification, and stale
  completion run remains `ready-for-human`; no password was requested, stored,
  or written to evidence.
- 2026-07-29 first-batch update: accepted Unlock completions now publish their
  stable Last Result through `ManagementSession`, and duplicate native writes
  were removed. MSVC Debug/Release and all three CTest cases pass; the real
  credential, cancellation, and notification matrix remains `ready-for-human`.
- 2026-07-30: The synchronous cancellable Core contract remains active. The
  WinUI DispatcherQueue adapter is owned by liquid-glass-ui issue 14 and its
  runtime acceptance by issue 10; the Win32 host is historical.
