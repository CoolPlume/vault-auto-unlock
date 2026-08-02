# Route one executable between headless commands and WinUI

Status: ready-for-human

Depends on: 12

Spec: [../spec.md](../spec.md)

## Work

- 使用 `DISABLE_XAML_GENERATED_MAIN` 和自定义 GUI-subsystem `wWinMain` 建立
  唯一 process entry point，在任何 `Application::Start` 之前复用现有命令解析和
  entry-intent 判定。不要创建 launcher、CLI helper 或 Resident helper EXE。
- 把 launch intent 明确分类为 headless 和 UI-hosted。按现有合同不需要 UI 的
  `probe`、`test`、`autounlock` 与 Login Unlock-only startup 走 headless 路径；manual GUI、
  `gui`、`setup`、`tray`、需要 Management Window 的路径以及 Resident Startup 进入
  WinUI UI host。
- headless 路径不得构造 XAML `Application`、启动 DispatcherQueue/UI 消息循环、
  注册窗口类或创建窗口；保持标准输出/错误、退出码、取消、超时以及 GUI-subsystem
  下现有 automation 行为。
- UI-hosted 路径初始化所需 apartment 后调用 `Application::Start`，把已解析的
  entry intent 传入 application lifetime，而不是在 XAML 启动后再次解析命令行。
  `setup` 必须落到正确页面；Resident Startup 可只创建隐藏 UI host/tray，不必立即
  显示 Management Window。
- 保留 pre-XAML 的平台检查与失败边界。Windows 版本不受支持、命令行无效或
  bootstrap 失败时，应使用既有 headless 错误合同或必要的 Win32 TaskDialog，不能
  先启动一个残缺 XAML 应用。
- 让 application shutdown 与命令完成只有一个所有者；headless 结束不能等待 UI
  dispatcher，UI-hosted 结束不能触发第二次 Core shutdown。不要把 WinRT/XAML 类型
  放进共享命令模型或 Core 接口。
- 为 dispatch decision 提取纯函数或窄接口，使每个已支持命令、无参数启动、setup、
  Login Unlock-only 与 Resident Startup 都可在不启动 UI 的单元测试中分类。

## Acceptance

- 产物仍只有一个第一方 EXE；命令矩阵明确列出每个 launch mode、期望 host、
  初始页面/可见性、退出所有者和可观察退出码。
- 自动测试证明所有 headless 命令在分派失败、成功、取消和超时时都未调用 XAML
  application factory 或创建窗口；既有 CLI 输出和退出码回归通过。
- `gui`、manual open 和 `setup` 启动一个 WinUI application lifetime，entry intent
  只解析一次；重复打开不会产生不同配置状态或第二套 `ManagementSession`。
- Login Unlock-only startup 保持无界面、可终止；Resident Startup 初始化 UI host，
  在不显示主窗口时仍可服务 tray/reopen，并能按明确生命周期退出。
- 测试和文档只保证 headless 不初始化 XAML/UI，不把“进程绝不加载任何 Windows
  App SDK DLL”作为验收条件。

## Comments

- 2026-07-30: Preserve ADR-0002's single first-party executable entry. This
  does not imply single-file deployment.
- 2026-07-31: Implemented the shared launch plan and custom production
  `wWinMain`, routed headless commands before XAML startup, passed the parsed
  `LaunchDecision` into the WinUI lifetime, added the hidden Resident host and
  cancellable Login Unlock worker, and implemented the ADR-0038 advisory.
  `Build.ps1 -Configuration Both` passed, Debug and Release each passed `7/7`
  tests, and the staged Release directory passed the 14-row launch smoke on
  Windows 11 25H2 build `26200.8894`. The smoke verified visible GUI/setup,
  windowless CLI and Login Unlock-only paths, hidden Resident hosts, stable
  observed exit codes, and no 25H2 advisory. Lower-version advisory selection
  is covered by pure tests because full acceptance is required only on 25H2.
  See
  [launch-routing-25h2.md](../evidence/winui/windows/launch-routing-25h2.md).
  Resident Surface/reopen/Direct Quit remain Issue 17 work; real page/session
  behavior remains Issues 14-16. The agent-owned Issue 13 scope is complete and
  is now `ready-for-human`.
