# Implement macOS Application Lifecycle and Command Routing

Status: ready-for-human

Spec: [../spec.md](../spec.md)

## Work

- 统一 Finder、GUI、Resident Mode、startup 和 headless command 入口。
- Manual Open 唤醒已有实例且不触发 Automatic Unlock。
- 实现正常 Dock 与 accessory 激活策略切换。
- 保留命令退出码、Last Result 和操作互斥。

## Acceptance

- Finder 无参数启动只显示一个 Management Window。
- `gui`、`setup`、`tray` 正确复用 AppKit 实例。
- `probe`、`test`、`autounlock` 无需 UI 事件循环即可运行。
- Direct Quit 与 Close Preference 不混淆。

## Comments

- 2026-07-28：已统一 Finder、`gui`、`setup`、`tray`、`startup` 与
  headless command 路由；实测单实例唤醒、`setup` 密码框聚焦、正常/Accessory
  激活策略、Close Choice 与 Direct Quit。
- 无效命令稳定返回 64；双开复用同一 PID。实现已完成，待人工复核。
