# Build the Win32 Management Window

Status: wontfix

Spec: [../spec.md](../spec.md)

## Work

- 实现简体中文单页 Win32 窗口及响应式布局。
- 实现状态、密码、登录行为、高级设置、技术详情和保存操作。
- 实现未保存关闭保护、Close Choice、Close Preference 和窗口位置恢复。
- 实现设置损坏恢复入口。

## Acceptance

- 窗口在高 DPI、缩放和键盘导航下可用。
- 密码默认掩码并按约定重新掩码。
- 保存、失败和未保存状态不会互相混淆。

## Comments

- 2026-07-29 first-batch update: the Win32 view reads Last Result from Session
  state, refreshes it after Probe/Unlock/save/repair, and localizes the newly
  emitted management and Probe codes. It no longer reads the status file
  directly.
- 2026-07-30: Historical Win32 ticket. The current Windows Management Window
  is owned by liquid-glass-ui issues 15 and 16 under ADR-0037.
