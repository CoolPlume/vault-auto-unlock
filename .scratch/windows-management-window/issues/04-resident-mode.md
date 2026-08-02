# Implement Resident Mode

Status: wontfix

Spec: [../spec.md](../spec.md)

## Work

- 实现托盘图标、双击恢复和最小菜单。
- 实现 startup 组合行为、延迟解锁和后台结果通知。
- 实现窗口与托盘间的单实例切换。

## Acceptance

- 关闭到托盘不退出进程。
- 托盘手动解锁始终显示结果通知。
- 自动成功静默，自动失败通知。

## Comments

- 2026-07-29 second-batch boundary: existing tray behavior is retained, but an
  independent Resident Surface requires runtime-owned Session/OperationHost
  and Management Window destruction/recreation. That extraction is deferred
  and this issue is not marked complete.
- 2026-07-30: Historical ticket. The retained Resident Mode contract and its
  Windows implementation now belong to liquid-glass-ui issue 17.
