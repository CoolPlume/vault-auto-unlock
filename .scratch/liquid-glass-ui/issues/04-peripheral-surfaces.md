# Align native peripheral surfaces

Status: ready-for-human

Spec: [../spec.md](../spec.md)

## Work

- 固化 Resident Mode 菜单顺序为“打开管理窗口、立即尝试解锁、最近结果、
  退出”；Last Result 是不可点击信息项，Direct Quit 不读取 Close Preference。
  本票据实现 macOS menu bar；Windows notification area 由 issue 17 负责。
- 保持 Background Result Notification 合同：Login Unlock 成功静默，后台失败
  和用户从 Resident Mode 发起的结果提供简短结果与可执行下一步。本票据实现
  macOS 通知；Windows 通知由 issues 17 和 10 实现并验收。
- 统一 Close Choice、未保存修改、重置损坏设置和 Permission Guidance 的语义与
  具体按钮标签；本票据实现 macOS 附着 Sheet。运行中的 WinUI `ContentDialog`
  由 issue 16 负责，pre-XAML `TaskDialog` 由 issue 17 负责。
- macOS Popover 从触发控件出现，中心 Modal 保持中心来源，并优先使用系统动画、
  焦点、阴影、材质和屏幕边缘放置；Windows transient surfaces 由 issues 16 和
  17 按相同共享语义实现。
- macOS 继续由 15.0 deployment target 与操作系统阻止旧版本启动。Windows
  unsupported-OS pre-XAML path 由 issues 17 和 10 实现并验收；两条路径都不得
  初始化 Application services 或 Management Window。
- 为共享菜单、通知和 dialog 语义补齐平台术语、本地化键、可访问名称、焦点恢复
  和敏感信息过滤；本票据覆盖 macOS，Windows 对应实现归 issues 16 和 17。

## Acceptance

- macOS Resident Mode 菜单的项目、顺序、启用状态、键盘操作和 Last Result 展示
  符合规格；“退出”始终执行 Direct Quit，关闭 Management Window 才按 Close
  Preference 进入 Close Choice。Windows 的对应验收归 issues 17 和 10。
- macOS Login Unlock 成功不会发送通知；每个应通知的失败或用户发起结果都有
  确定的标题和下一步，且通知不包含密码、原始异常、长路径或原始状态码。
  Windows 的同一合同由 issues 17 和 10 验收。
- macOS Close Choice、未保存修改与设置重置分别覆盖确认、取消、记住选择和焦点
  恢复路径；按钮标签描述具体结果，不出现泛化“确定”或多余连续确认。WinUI
  对应 workflow 归 issue 16。
- macOS Sheet 可由键盘和 VoiceOver 完整操作，在 Reduced Motion / Reduced
  Transparency 与 Increased Contrast 下保持清晰边界和正确焦点；WinUI
  `ContentDialog` 的 UI Automation 验收归 issues 16 和 10。
- macOS Resident menu 使用系统拥有的 blur、shadow 与定位；实现中没有为菜单或
  通知新增跨平台 UI toolkit、第三方玻璃 runtime 或自定义屏幕捕获。Windows
  dependency 与视觉验收归 issues 17 和 10。
- macOS 14 及更早版本由 deployment target 与操作系统拒绝启动，且不初始化
  Application services 或 Management Window。低于 Windows 11 24H2 的对应合同
  由 issues 17 和 10 验收。

## Comments

- 2026-07-29: macOS source uses native menu-bar items/sheets and includes the
  third-party declaration. Windows source uses notification-area menu glyphs,
  readable disabled Last Result text, sanitized notification copy, specific
  Task Dialog buttons, Direct Quit routing, and an icon-bearing unsupported-OS
  dialog before service initialization.
- 2026-07-29: Windows resident menu, notifications, Task Dialog focus, and
  unsupported-platform behavior require Windows runtime/UI Automation evidence.
  Follow [Windows UI Handoff](../windows-handoff.md); do not infer Pass from
  source inspection.
- 2026-07-29 Windows partial evidence: isolated Resident Mode smoke confirmed
  that the window hides, can be reopened in the same process, and Direct Quit
  exits with code 0 without consulting Close Preference. `gui` and `setup`
  entry behavior also passed. See
  [runtime entry smoke](../evidence/windows/runtime-entry-smoke.tsv).
- 2026-07-29 boundary: menu order/Last Result rendering, notification behavior,
  Close Choice variants, Task Dialog keyboard/UIA/focus restoration, and the
  unsupported-OS GUI path were not exercised. This issue remains
  `ready-for-human`; those surfaces are Pending rather than inferred from
  source.
- 2026-07-30: Issue 16 owns in-window WinUI `ContentDialog` flows; issue 17
  owns Windows Resident and peripheral integration. Legacy Task Dialog results
  are historical except for pre-XAML system failures.
