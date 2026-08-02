# Validate the native WinUI 3 architecture on Windows 11 25H2

Status: ready-for-human

Depends on: 08

Spec: [../spec.md](../spec.md)

## Work

- 在隔离 spike 中验证 Windows Management Window 的目标架构：Windows App SDK、
  WinUI 3、C++/WinRT、XAML code-behind、WIL，以及 unpackaged、self-contained
  的目录部署。spike 不进入 production 路径，也不改动现有 Win32 Management
  Window。
- 使用官方 C++/WinRT WinUI 项目能力，确认自定义 GUI-subsystem `wWinMain` 可通过
  `DISABLE_XAML_GENERATED_MAIN` 在同一个第一方 EXE 中先分派命令，再只对 GUI、
  setup 和 Resident UI host 路径调用 `Application::Start`。本任务只验证路径，
  具体路由由 13 实现。
- 在安装了所需 Visual Studio C++ WinUI workload/component 的开发机上记录最小
  工具链清单；构建脚本必须能在组件缺失时给出明确诊断，而不是留下 XAML 编译或
  NuGet restore 的模糊错误。
- 验证 unpackaged self-contained 配置至少包含
  `<WindowsPackageType>None</WindowsPackageType>` 与
  `<WindowsAppSDKSelfContained>true</WindowsAppSDKSelfContained>`，并按 Microsoft
  的原生 C++ 指引接入 Hybrid CRT props。不得把机器上已安装的 Windows App
  Runtime 当作成功前提。
- 产物模型固定为“一个第一方 EXE 加完整依赖目录”，不是单文件发布。审计 staging
  目录中的 WinUI、Windows App SDK、C++/WinRT、CRT 与资源依赖，并区分第一方
  程序数量和实际文件数量。
- 在当前 Windows 11 25H2 x64 主机上，从完整 staging 目录启动最小 GUI，验证
  XAML 内容可见、窗口可关闭；再运行 headless smoke command，验证它不启动
  XAML、窗口或 UI 消息循环。本任务不要求 VM 或 Windows Sandbox，也不得把
  host-only 结果描述为 clean-machine independence。
- 不承诺 headless 进程完全不加载 Windows App SDK 模块：self-contained bootstrap
  或自动初始化可能发生在 `main` 之前。合同仅保证 headless 路径不初始化 XAML/UI，
  不打开窗口，并保持既有命令行为和退出码。
- 记录 Windows Community Toolkit v8.2 的评估结果：
  `CommunityToolkit.WinUI.Controls.Sizers` 与
  `CommunityToolkit.WinUI.Controls.SettingsControls` 当前只提供托管 .NET 资产，
  不能直接用于纯原生 C++/WinRT。不得为这两个控件引入 CLR、C# UI 进程或第二个
  第一方 EXE；仅在未来出现受支持的原生 projection 后重新评估。

## Acceptance

- 有可复现的工具链版本、安装组件、restore/build/stage 命令和完整 staging 文件
  清单；临时 spike 与验证记录不被误当作 production 实现。
- Debug 与 Release x64 都能从空的 task-specific NuGet cache 做 locked restore
  后构建；完整 staging 目录能在当前 Windows 11 25H2 主机启动 WinUI 3 窗口。
  证据列明主机已安装的 runtime/toolchain，不扩展为 clean-machine 结论。
- Hybrid CRT 和 Windows App SDK self-contained 依赖均来自官方包/props，PE
  仍为 GUI subsystem、`asInvoker`，且 staging 中只有一个第一方 EXE。
- 同一 spike EXE 的 headless 命令不调用 `Application::Start`、不创建 XAML
  `Application` 或窗口，输出、退出码和非交互行为与迁移前一致。
- 缺少 C++ WinUI workload/component、restore 失败或 staging 缺文件时，失败信息
  能指出缺失前提，且不会回退到开发机全局安装的隐式依赖。
- Stop condition：当前 25H2 主机无法从完整目录启动、Hybrid CRT 无法被官方方式
  交付、同 EXE 无法在 XAML 启动前可靠路由，或纯原生依赖要求不能成立时，不开始
  12；记录证据并把架构退回人工决策。

## Comments

- 2026-07-30: Added after the approved Windows architecture reset. This issue
  is `ready-for-human` because workload installation and clean-VM validation
  require control of a real Windows environment.
- 2026-07-30: The managed Windows Community Toolkit controls were evaluated
  and intentionally rejected for this pure C++/WinRT architecture.
- 2026-07-30: Passed the ADR-0038 host-only gate on Windows 11 25H2 build
  26200. Debug and Release x64 built after locked restore; the same GUI-subsystem
  EXE returned `0` from `headless-smoke` with no window and launched a visible,
  closable WinUI window on the UI path. See
  [winui-spike-25h2.md](../evidence/revision/windows/winui-spike-25h2.md).
- 2026-07-31 clarification: ADR-0038 supersedes the earlier clean-VM premise.
  Windows acceptance requires the current 25H2 host, records its installed
  prerequisites, and makes no clean-machine independence claim.
