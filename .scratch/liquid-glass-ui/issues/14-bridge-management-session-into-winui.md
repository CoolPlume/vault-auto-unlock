# Bridge ManagementSession into the WinUI DispatcherQueue

Status: ready-for-human

Depends on: 13

Spec: [../spec.md](../spec.md)

## Work

- 在 Windows presentation 边界增加窄的 DispatcherQueue adapter，将现有
  `ManagementSession` 的异步完成、状态变化和取消结果安全投递到 WinUI UI 线程。
  adapter 取代旧 HWND completion-message 路径，不复制 session 状态机。
- Core、management model、settings、startup、unlock/probe 与 shared presentation
  层继续是平台无关 C++。这些目录的 public header 和数据类型不得出现 WinRT、
  XAML、`DispatcherQueue`、`IInspectable` 或 UI 控件所有权。
- adapter 只转换线程调度、lifetime 和 presentation snapshot；View 通过现有
  `ManagementPresentation`/`ManagementSession` 命令提交 intent，不能直接写
  Settings File、同步 Startup Registration 或调用 unlock implementation。
- 保留现有 generation/token 语义：过期完成不能覆盖较新操作，取消后完成不能
  复活 busy 状态，关闭/重开窗口不能把前一个 View 的结果投递到新 View。
- 使用 weak lifetime 或显式 subscription token，确保 dispatcher 已关闭、window
  已销毁、enqueue 失败和 Core shutdown 竞态都不会 use-after-free。UI 线程不得
  同步等待 worker；shutdown 不得等待一个只有 UI 线程才能处理的 callback。
- 保留 ADR-0035 的 bounded-shutdown seam：adapter 只异步发出一次 drain 完成信号，
  shutdown 开始后拒绝新工作并抑制 late presentation effects；两秒 deadline、
  surface removal、reopen rejection 和 `shutdown_timeout` fallback 由 issue 17 的
  Application Lifecycle 拥有，不能藏进 queue adapter。
- 为 adapter 建立可替换 scheduler/queue seam，在不加载 WinUI 的测试中覆盖 enqueue、
  顺序、拒绝投递、取消和 generation；另加最小 Windows 集成测试证明 callback 在
  UI thread 更新 presentation。
- 旧 HWND completion path 在迁移期间可被 legacy window 使用，但新 WinUI View
  不得同时订阅两套投递。删除旧路径留给 18，避免在本任务扩大切换范围。

## Acceptance

- 静态依赖检查证明 Core/management/shared presentation headers 不依赖 Windows
  App SDK 或 WinRT；平台依赖只存在于 Windows adapter/View 边界。
- 单元测试覆盖 worker completion、连续两次操作、取消、window close/reopen、queue
  shutdown 与 enqueue failure；只有最新 generation 能改变可见 presentation。
- 所有 UI 变更都发生在拥有 XAML tree 的线程，后台线程不访问控件；UI 线程无
  blocking wait，非阻塞 shutdown 在 queue 已停止时也能完成。
- adapter tests 覆盖重复 shutdown、in-flight cancel、late completion suppression、
  queue rejection 和单次异步 drain notification，使 issue 17 可以在不等待 UI
  callback 的情况下执行两秒 deadline。
- 保存、放弃、probe、Manual Unlock Test、startup sync 和错误呈现继续由同一个
  `ManagementSession` 行为合同驱动，迁移前的 management 回归测试全部通过。
- 新 adapter 不记录密码或把敏感字段复制到 diagnostic/error 字符串，取消与失败
  路径不泄漏凭据。

## Comments

- 2026-07-30: This issue changes the presentation scheduler boundary only;
  page controls and workflows belong to issues 15 and 16.
- 2026-07-31: Implemented the production DispatcherQueue completion adapter,
  shared scheduled operation host, real WinUI `ManagementSession` bridge, and
  no-window session/XAML integration smoke. Debug and Release passed `8/8`
  CTest tests, and the complete Release staged directory passed the 15-row
  launch matrix on Windows 11 25H2 build `26200.8973`. Evidence:
  [management-session-bridge-25h2.md](../evidence/winui/windows/management-session-bridge-25h2.md).
  This is host-only validation and makes no clean-machine claim.
