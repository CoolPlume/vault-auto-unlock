# Build the AppKit Management Window

Status: ready-for-human

Spec: [../spec.md](../spec.md)

## Work

- 使用纯代码 Objective-C++ AppKit 实现简体中文 Management Window。
- 对接共享 Presentation Model、设置、状态、启动项与 Manual Unlock Test。
- 实现密码遮罩、确认、清除、未保存保护和 Close Choice。
- 实现异步刷新、解锁、取消以及 Permission Guidance。

## Acceptance

- 窗口功能与 Windows 信息结构和默认值对齐。
- UI 操作不阻塞主线程，销毁期间无迟到回调访问。
- 密码不会进入状态、通知或诊断文本。
- 键盘导航、缩放、滚动和可见区域恢复可用。

## Comments

- 2026-07-28：已完成纯代码 Objective-C++ AppKit 管理窗口及集中式中文文案，
  接入 Presentation Model、异步 probe/unlock、取消、设置与权限引导。
- 实测密码始终遮罩、未保存保护、关闭选择、窗口位置修正及真实 Manual Unlock；
  未读取或显示密码内容。实现已完成，待人工复核。
