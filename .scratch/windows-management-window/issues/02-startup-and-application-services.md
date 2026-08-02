# Expose startup and application services

Status: wontfix

Spec: [../spec.md](../spec.md)

## Work

- 为 GUI 暴露 Current State 探测和可取消 Automatic Unlock 接口。
- 实现当前用户 Run 值的检查、应用、删除和失配报告。
- 实现 Management Window/Resident Mode 单实例激活。
- 保持命令模式退出码和互斥行为。

## Acceptance

- GUI 不需要复制命令解析或 UI Automation 逻辑。
- 自动解锁可响应取消请求。
- 注册表目标状态与实际状态可独立报告。

## Comments

- 2026-07-29 first-batch update: `ApplicationCore` and `ManagementSession` now
  receive the Last Result capability explicitly. Probe, Unlock, settings save,
  startup repair, and management precondition failures publish credential-free
  stable codes through the Session boundary.
- 2026-07-30: Historical ticket. One-EXE routing, the WinUI session bridge, and
  Resident integration are now owned by liquid-glass-ui issues 13, 14, and 17.
