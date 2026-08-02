# Apple Music-inspired UI Revision Handoff

Date: 2026-07-31

Status: architecture and design approved; Windows Issues 11-17 implemented through current Release build/contracts on 25H2; visible Issues 17-18 and macOS acceptance pending

Spec: [spec.md](spec.md)

## Start here

下一次 Codex 会话先读取以下文件，不再重新做设计访谈：

1. [Adaptive Liquid Glass UI](spec.md)
2. [Wireframes](wireframes.md)
3. [Domain language](../../CONTEXT.md)
4. [ADR-0037: WinUI 3 for Windows Management](../../docs/adr/0037-adopt-winui-3-for-windows-management.md)
5. [Windows App SDK / WinUI 3 research](research/windows-app-sdk-winui3.md)
6. [07: Sidebar Presentation Preference](issues/07-sidebar-presentation-preference.md)
7. [08: macOS Apple Music-inspired window](issues/08-macos-apple-music-inspired-window.md)
8. [11-18: Windows migration issues](#execution-order)
9. [Current Windows Resident/lifecycle evidence](evidence/winui/windows/resident-lifecycle-25h2.md)
10. [10: revision cross-platform verification](issues/10-revision-cross-platform-verification.md)

共享 Sidebar preference 与 AppKit revision source 已实现。Windows Issues 11-17
已经建立 production WinUI `.vcxproj`、locked NuGet restore、self-contained
staging、one-EXE routing、`ManagementSession` DispatcherQueue bridge、完整
Management Window source、Resident Surface 与 bounded lifecycle。当前 Debug 与
Release 构建均通过各自 11/11 无可见 UI 测试，artifact audit 与 Release headless
smoke 已在 25H2 主机通过；
可见 Resident/关闭/UIA 验收及 Issue 18 legacy cutover 仍为 Pending。macOS runtime
acceptance 仍为 Pending；现有 Win32/Direct2D 源码与 2026-07-29 Windows 证据是
historical baseline，不满足 WinUI 3 合同。

## Execution order

```text
07 shared preference and Settings Draft isolation
└── 08 macOS AppKit revision
    └── 11 validate Windows App SDK architecture
        └── 12 establish Windows MSBuild delivery
            └── 13 route one EXE between CLI and WinUI
                └── 14 bridge ManagementSession into WinUI
                    └── 15 build WinUI XAML shell
                        └── 16 migrate pages and dialogs
                            └── 17 integrate Resident Mode and peripherals
                                └── 18 cut over and remove legacy Windows UI
                                    └── 10 cross-platform acceptance
```

Issues 07 and 08 retain their existing scope and macOS validation boundary. After they are complete, execute the Windows migration in strict order:

- [11: validate Windows App SDK architecture](issues/11-validate-windows-app-sdk-architecture.md)
- [12: establish Windows MSBuild delivery](issues/12-establish-windows-msbuild-delivery.md)
- [13: route one executable between CLI and WinUI](issues/13-route-one-executable-between-cli-and-winui.md)
- [14: bridge ManagementSession into WinUI](issues/14-bridge-management-session-into-winui.md)
- [15: build WinUI XAML shell](issues/15-build-winui-xaml-shell.md)
- [16: migrate Management pages and dialogs](issues/16-migrate-management-pages-and-dialogs.md)
- [17: integrate Resident Mode and peripherals](issues/17-integrate-resident-mode-and-peripherals.md)
- [18: cut over and remove legacy Windows UI](issues/18-cut-over-and-remove-legacy-windows-ui.md)

[09: Windows Fluent Direct2D window](issues/09-windows-fluent-direct2d-window.md) is `wontfix` and historical only. It is not an implementation step or fallback destination. Issue 10 runs only after 07, 08, and 18 are complete.

## Approved decisions that must not be reopened

- Sidebar 始终存在，只在约 `64` 的 Compact 与约 `200-300` 的 Expanded 之间切换；既有明确收展命令，也有 Expanded width 调整。窄窗口的 forced Compact 不覆盖保存的偏好。
- macOS 继续使用 Apple Music-inspired AppKit；Windows 使用相同信息架构，但采用 WinUI 3、Windows App SDK、native C++/WinRT、XAML 和 code-behind。
- Windows Management Window 是完整替换，不把旧 Win32/Direct2D View 包进 XAML，也不保留两套可长期切换的生产 UI。
- Windows UI 优先采用 WinUI 内建 controls、`Controls.Primitives`、`VisualState`、theme resources、系统动画和 UI Automation。WIL 只管理 Win32/COM 资源与错误边界。
- `CommunityToolkit.WinUI.Controls.Sizers` 与 `CommunityToolkit.WinUI.Controls.SettingsControls` 当前只含 managed .NET assets，纯 native C++/WinRT 不采用。不得为这些 controls 引入 CLR、拆出 C# UI，或复制其源码/模板。
- Windows production app 由官方 MSBuild `.vcxproj`/solution 与锁定版本 NuGet 构建。CMake 继续负责 shared Core、tests 和 macOS，不手工驱动 XAML/C++/WinRT/PRI targets。
- Windows 采用 unpackaged self-contained directory deployment，包括 Windows App SDK payload 与 Hybrid CRT；它不是 single-file executable。
- 本 revision 交付 portable run-in-place 完整目录；正式 installer、upgrade、repair 和 uninstall lifecycle 另行立项。
- 继续只有一个 first-party GUI-subsystem EXE entry，覆盖 GUI、CLI、startup 与 automation。自定义 `wWinMain` 在启动 XAML 前分流；headless 路径不创建 XAML/UI，但允许 self-contained auto-initializer 在 `main` 前加载 Windows App Runtime DLL。
- ManagementSession、Settings Draft、Automatic Unlock 与 CLI exit code 仍是既有行为所有者；XAML code-behind 只做 intent/result 映射。
- 改造覆盖完整 Management Window。四个目的地为 Overview、Automatic Unlock、Resident Mode、Diagnostics；About 在平台菜单中。
- 使用现有青绿色品牌色并完全跟随系统外观。两端都保留原生窗口操作；动效无弹跳、可中断，Reduced Motion/Animations Off 有正式结果。

## Critical implementation seams

### Presentation preference

Issue 07 的专用呈现偏好保存/合并路径已存在。写盘基底来自已保存功能设置，
不来自 native control Settings Draft；两端共用 resolver 处理断点、默认几何、
合法宽度与 forced Compact。保存 presentation preference 不得触发
`Save and Apply`、`Saved` feedback、Startup Registration，或清空/提交
Settings Draft。

### Windows build and deployment

Issue 11 用最小 vertical slice 在当前 Windows 11 25H2 主机证明 native
C++/WinRT WinUI、同 EXE dispatch、unpackaged self-contained output 和 Hybrid CRT
可行。workload detection、干净 NuGet restore 和明确停止条件属于该 issue；按
ADR-0038 不要求 clean VM，且 host-only 结果不得声称 clean-machine independence。

Issue 12 再建立官方 `.vcxproj`/solution、central version pinning/lock、restore/build/stage 路径。`Build.ps1` 负责协调 CMake shared tests 与 MSBuild app build；完整 staged directory 才是可复制、验证和发布的单元。

### One EXE startup dispatch

Issue 13 使用 `DISABLE_XAML_GENERATED_MAIN` 和自定义 `wWinMain`。先解析 command intent：GUI、setup、`tray` 与 Resident Startup 初始化 STA 并调用 `Application::Start`，Resident 的 Management Window 可以保持隐藏；`probe`、`test`、`autounlock`、Login Unlock-only startup 和其他 headless automation 不创建 XAML `Application`、Window、DispatcherQueue 或 page，并保持原状态码。

### Session bridge

Issue 14 已用 `DispatcherQueue` adapter 替换 WinUI 路径的旧 HWND completion
message。`ManagementSession` 继续拥有异步行为、generation、cancellation 和
nonblocking shutdown；UI shell 在 owner thread 断开 effect，XAML-free Runtime
只保留到 worker drain。生产 `dispatcher-smoke` 已在 25H2 无窗口通过真实
session/generation/XAML owner-thread 更新，且 WinRT/XAML 类型未进入 Core 或
management public contract。证据见
[management-session-bridge-25h2.md](evidence/winui/windows/management-session-bridge-25h2.md)。

### WinUI shell and workflow

Issues 15-16 使用标准 `NavigationView`、`TitleBar`/`AppWindowTitleBar`、`MicaBackdrop`、`InfoBar`、`ContentDialog`、`PasswordBox`、`NumberBox`、`ToggleSwitch`、`Expander`、`Slider`/局部 `Thumb` adapter 与 `VisualState`。系统 controls 提供基础交互与 UIA，产品仍必须补齐 label、accessible name、selection、RangeValue、Settings Draft/error announcement 与 focus restoration。

### Native peripherals

Issue 17 保留 Windows App SDK 没有等价能力的 Win32 seam：`WindowsSettingsStore`、Startup Registration、Last Result、trusted 1Password UI Automation/unlock adapter、`Shell_NotifyIcon`、unsupported-OS TaskDialog、manifest/icon、`asInvoker`、Per-Monitor V2 DPI，以及 placement/tray 所需的最小 HWND/AppWindow interop。通知区消息循环优先隔离到 message-only HWND。

Issue 18 只有在 workflow parity、Resident/peripheral parity、当前 25H2 主机的
完整 staged-directory launch 和全部 launch-mode gates 通过后，才切换默认 GUI
并删除 legacy `WindowState`、Direct2D renderer/layout、自定义 HWND UIA providers
与 obsolete tests。按 ADR-0038 不要求 clean-machine launch，也不得把 host-only
证据写成 clean-machine independence。迁移完成前旧代码只是可工作的历史基线，
不是新架构的一部分。

## Platform source map

macOS 入口保持不变：

- `platform/macos/management_window_macos.mm`
- `domain/settings.h/.cpp`
- `management/presentation_model.h/.cpp`
- `management/management_session.h/.cpp`

Windows migration 从现有边界读取行为，不围绕旧 renderer 扩展：

- `platform/windows/application_windows.cpp`：当前同 EXE command dispatch 和 unsupported-OS boundary
- `platform/windows/management_window_windows.cpp`：legacy behavior map；最终由 WinUI shell 取代
- `platform/windows/settings_windows.cpp` 及 startup/Last Result/unlock adapters：应保留的平台服务
- `CMakeLists.txt`：shared Core/tests；迁移后不再是 Windows production app 的 canonical build
- `Build.ps1`：未来协调 restore、CMake tests、MSBuild app build 与 directory staging

## Hard boundaries

- 不改变密码、Login Unlock、Resident Startup、Close Preference、Startup Drift、Manual Unlock Test、取消、CLI 状态码或 Automatic Unlock 状态机。
- 不把 WinRT/XAML、`DispatcherQueue` 或 UI framework 类型泄漏进 shared Core/management contracts。
- 不引入跨平台 UI toolkit、WebView、Win2D、WPF、Qt、Dear ImGui、third-party glass runtime、screen capture、refraction shader、global hook、DLL injection 或 undocumented composition API。
- 不引入 managed Community Toolkit controls，不复制 Toolkit 源码或 control templates，不为获得它们而改变 native C++/WinRT 决策。
- 不把 Apple Music 粉红色、媒体卡片、商标或 macOS caption controls 搬到 Windows；只借鉴结构和精致度。
- 不声称 self-contained 是单文件或零运行时内容；本 revision 的 staging、复制、
  启动、完整性检查、disposable cleanup、验证和文档必须处理完整目录，正式
  installer、upgrade、repair 与 uninstall lifecycle 另行立项。
- 不读取或修改仓库 `settings.ini`。测试只使用 disposable fixture 和明确虚构的密码，证据不得包含凭据。
- 不对整个仓库运行无关格式化，不覆盖用户已有文件，不依赖 Git 命令判断工作区改动；当前目录不是 Git worktree。
- 每个平台只声明自己实际运行过的结果。没有真实 Mac/Windows 证据时保持 `Source` 或 `Pending`。

## Build and release gates

macOS 继续使用现有 CMake presets 和平台验证，不因 Windows 架构迁移改变。

Windows 的最终 gate 由 Issues 11-18 建立并记录，至少包括：

- workload/component detection、clean NuGet restore、锁定包版本；
- CMake shared Core/tests 与 MSBuild x64 Debug/Release app build；
- staged self-contained directory 内容审计，包括 Hybrid CRT、PRI/resources、manifest 和 Windows App SDK files；
- 同一 GUI-subsystem EXE 的 GUI/setup/Resident/CLI/probe/test/Login Unlock/automation 分流，headless paths 不创建 XAML/UI；
- 当前 Windows 11 25H2 主机从完整 staged directory 启动，并明确记录已安装前提；按 ADR-0038 不要求 clean VM 或 Windows Sandbox，也不声明 clean-machine independence；
- Light/Dark、High Contrast、Transparency/Animations Off、DPI、窄窗口、多显示器、keyboard、UIA/Narrator、dialog、tray、notification 与 shutdown evidence。

## Definition of done

- 07 与 08 满足各自 acceptance；macOS 未实测项保持 Pending。
- 11-18 严格按依赖完成，Issue 18 删除旧 Windows Management Window 后，默认 Windows GUI 只走 WinUI 3。
- Windows 官方 build 是 MSBuild/NuGet，交付物是已在当前 25H2 主机验证的 unpackaged self-contained directory；不扩展为 clean-machine 结论。
- 同一个 first-party EXE 继续承担所有入口，headless commands 不启动 XAML/UI，既有 exit code 和 Automatic Unlock 行为不变。
- Sidebar preference、Settings Draft isolation、四页 workflow、Resident/peripherals、accessibility、system fallback 和 portable 完整目录生命周期有新证据。
- Issue 10 最后合并两个真实平台的证据；旧 Win32/Direct2D Windows evidence 始终标记为 historical only。

## Copy-paste prompt for the next Codex session

```text
请按 .scratch/liquid-glass-ui/revision-handoff.md 落实已批准的界面修订，不再做设计访谈。Windows Issues 11-16 已完成；Issue 17 的 source、build 和 static contracts 已在 25H2 通过，但可见 Resident、close 和 UIA 验收仍为 Pending。继续完成 Issue 17 的可见验收，再执行 18 和 10。Windows 使用 native C++/WinRT XAML/code-behind、WinUI built-in controls/Primitives/VisualState、WIL、MSBuild+NuGet 和 unpackaged self-contained directory；不得采用或复制 managed CommunityToolkit.WinUI controls，不把旧 Direct2D View 包进 XAML。只在真实目标平台把有新证据的项目标为 Pass，不声称 clean-machine independence。
```
