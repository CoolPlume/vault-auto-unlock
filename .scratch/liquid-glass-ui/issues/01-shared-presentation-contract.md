# Establish the shared Presentation contract

Status: ready-for-human

Spec: [../spec.md](../spec.md)

## Work

- 建立供 WinUI 与 AppKit View 共同消费的平台无关 Presentation 合同；只把现有
  Core 事实和命令映射为界面状态、语义与操作，不改变 Core、Settings File、CLI
  或 Automatic Unlock 状态机。
- 为“概览、自动解锁、驻留模式、诊断与维护”定义稳定的目的地标识、进入意图和页面状态；`Manual Open` 与 `gui` 进入“概览”，`setup` 进入“自动解锁”并请求聚焦密码字段。
- 按规格固化 Overview 的总体结论优先级、三个状态行、Last Result 和上下文主操作映射；任一状态暴露零或一个视觉主操作，并保留刷新状态等次级命令。
- 表达 First Configuration 就绪清单、Clean / Dirty / Saving / Saved、字段验证、
  持续问题和进行中操作等 Settings Draft 状态；清单完全从现有事实派生，不新增
  onboarding 完成标记，两项登录行为均关闭时为有效中性状态，Manual Unlock
  Test 不成为持久门槛。保留显式“保存并应用”、取消、Startup Drift、
  Permission Guidance 与 Manual Unlock Test 的既有结果。
- 为导航、状态、操作、图标、Tooltip、无障碍名称与公告定义语义数据；简体中文为首个文案集，所有文案键按语义命名，显示字符串不得参与状态判断。
- 为合同增加平台无关测试，覆盖状态优先级、主操作、进入意图、Settings Draft
  生命周期和敏感信息过滤；共享 Presentation 模块继续只依赖 C++23 标准库，
  不引入平台 UI 或 runtime 类型。

## Acceptance

- 自动化测试覆盖规格列出的全部 Overview 优先级、上下文主操作与明确无操作分支；每个总体结论都可追溯到具体产品事实，且任何组合状态至多产生一个主操作。
- `Manual Open`、`gui`、`setup`、同一 Resident Mode 进程内重开和新进程启动的目的地及聚焦意图符合规格。
- First Configuration 清单在重启后只由 Settings File、权限、Settings Draft、
  Startup Drift 与 Last Result 重建；不会持久化独立完成状态，也不会强迫用户启用
  Login Unlock 或 Resident Startup。
- 回归测试证明 Login Unlock 与 Resident Startup 仍相互独立；清除密码、保存并应用、Startup Drift、Manual Unlock Test、Close Preference、Close Choice 与 Direct Quit 的既有合同没有改变。
- Presentation 数据不包含 Win32、WinRT/XAML、AppKit 或材质渲染类型，WinUI
  与 AppKit View 可从同一语义状态得到 Functional Parity，而无需像素一致。
- 密码不会进入 Last Result、诊断、通知、Tooltip、可访问名称或测试快照；测试仅使用明确的虚构凭据。
- 共享代码可在 Windows 与 macOS 构建中通过，且不新增 shared production
  dependency、跨平台 UI toolkit 或运行时本地化框架；Windows 平台依赖限于
  ADR-0037 批准的依赖图。

## Comments

- 2026-07-29: Implemented the platform-neutral contract in
  `core/presentation_model.h/.cpp`: four destinations, entry intent, Current
  State classification, Overview priority/action ownership, First
  Configuration, Settings Draft phases, Startup Drift, permission readiness,
  cancellation, and semantic text keys. Added contract coverage in
  `tests/core_tests.cpp`.
- 2026-07-29: macOS Debug build and the `core` test pass. Windows compilation
  remains pending and must be recorded through
  [Windows UI Handoff](../windows-handoff.md); this issue is not considered
  cross-platform complete until that evidence exists.
- 2026-07-30: Shared source and contract tests are implemented, and retained
  Windows CTest evidence includes the Core suite. Remaining native acceptance
  belongs to issue 10, so this ticket is `ready-for-human` rather than an
  unimplemented agent task.
