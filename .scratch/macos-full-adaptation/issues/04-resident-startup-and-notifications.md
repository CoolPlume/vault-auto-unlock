# Implement Resident Mode, Startup, and Notifications

Status: ready-for-human

Spec: [../spec.md](../spec.md)

## Work

- 实现菜单栏状态项、菜单操作和正常/Accessory 激活策略。
- 实现 Login Unlock 与 Resident Startup 四态行为。
- 对接 `SMAppService.mainApp` 实际状态、修复和系统设置入口。
- 实现后台结果通知及通知权限拒绝降级。

## Acceptance

- Resident Mode 仅保留菜单栏，打开窗口时恢复 Dock。
- startup 模式不显示窗口或权限弹窗。
- Startup Drift 可见且仅由明确操作修复。
- Login Unlock 成功静默，失败通知；菜单栏解锁总是通知。

## Comments

- 2026-07-28：已实测 Resident Mode 仅保留菜单栏并切换为 `UIElement`，
  重开恢复 Dock/窗口；Direct Quit 与驻留关闭选择均符合约定。
- `SMAppService.mainApp` 已在固定安装路径实际注册为
  `[enabled, allowed, notified]`，随后注销并恢复两个启动开关为关闭；真实注销后的
  四态启动仍按规格保留给用户验收。
