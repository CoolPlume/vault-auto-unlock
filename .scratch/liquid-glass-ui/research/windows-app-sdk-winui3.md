# Windows App SDK / WinUI 3 架构调研

调研日期：2026-07-30

## 结论

Windows Management Window 可以改为 **unpackaged、self-contained Windows App SDK + WinUI 3 + C++/WinRT**，并继续由同一个 GUI-subsystem EXE 承担图形界面和命令模式。Windows UI 应由 MSBuild `.vcxproj` 和 `Microsoft.WindowsAppSDK` NuGet 包构建；XAML、C++/WinRT 生成代码、PRI 资源和 Windows App SDK 部署文件不应由项目自行拼装。[Use the Windows App SDK in an existing project](https://learn.microsoft.com/en-us/windows/apps/windows-app-sdk/use-windows-app-sdk-in-existing-project) [Microsoft self-contained C++/WinUI sample project](https://github.com/microsoft/WindowsAppSDK-Samples/blob/main/Samples/SelfContainedDeployment/cpp/cpp-winui-unpackaged/SelfContainedDeployment.vcxproj)

已确认的部署属性是：

```xml
<WindowsPackageType>None</WindowsPackageType>
<WindowsAppSDKSelfContained>true</WindowsAppSDKSelfContained>
```

这个组合会把 Windows App SDK Framework 内容复制到输出目录中，允许 xcopy，
技术上也可供未来另行设计的安装器部署；本 revision 选择 xcopy-style portable
delivery。它交付的是 **EXE 加 DLL、资源等文件的目录**，不是“仍然只有一个
EXE”。C++ 还必须按微软文档导入 `HybridCRT.props`，否则不能称为完整
self-contained。[Self-contained deployment guide](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/self-contained-deploy/deploy-self-contained-apps) [Hybrid CRT guidance](https://github.com/microsoft/WindowsAppSDK/blob/main/docs/Coding-Guidelines/HybridCRT.md) [Official C++ self-contained sample](https://github.com/microsoft/WindowsAppSDK-Samples/tree/main/Samples/SelfContainedDeployment/cpp/cpp-winui-unpackaged)

同 EXE 的启动分流可行，但合同必须写准确：**`probe`、`test`、`autounlock` 和仅执行 Login Unlock 的 `startup` 路径不启动 XAML/UI；`gui`、`setup`、`tray` 和启用 Resident Startup 的 `startup` 路径初始化可见或隐藏的 WinUI host**。这不能承诺 headless 路径完全不加载 Windows App Runtime。XAML 编译器支持用 `DISABLE_XAML_GENERATED_MAIN` 关闭生成入口并由应用提供自己的 `wWinMain`；入口可以先解析命令，只有需要 Management Window 或 Resident Mode 的分支才初始化 STA 并调用 `Microsoft::UI::Xaml::Application::Start`。[WinUI XAML compiler entry template](https://github.com/microsoft/microsoft-ui-xaml/blob/main/src/XamlCompiler/BuildTasks/Microsoft/Xaml/XamlCompiler/CodeGenerators/CppWinRT/CppWinRT_AppPass2.tt) [Microsoft custom-main sample](https://github.com/microsoft/WindowsAppSDK-Samples/blob/main/Samples/Islands/SimpleIslandApp/cpp-win32-unpackaged/pch.h) [Sample `wWinMain`](https://github.com/microsoft/WindowsAppSDK-Samples/blob/main/Samples/Islands/SimpleIslandApp/cpp-win32-unpackaged/SimpleIslandApp.cpp)

一个访谈假设必须撤回：当前 Windows Community Toolkit 的 `GridSplitter`、`SettingsCard` 和 `SettingsExpander` 是托管 .NET 控件，不能直接用于纯 native C++/WinRT WinUI 3 应用。因此保留 C++/WinRT 时，不引入这两个 Toolkit 包；改用 WinUI 原生控件和一个很薄的布局适配层。[Sizers package](https://www.nuget.org/packages/CommunityToolkit.WinUI.Controls.Sizers/8.2.250402) [SettingsControls package](https://www.nuget.org/packages/CommunityToolkit.WinUI.Controls.SettingsControls/8.2.250402) [Sizers C# project](https://github.com/CommunityToolkit/Windows/blob/main/components/Sizers/src/CommunityToolkit.WinUI.Controls.Sizers.csproj) [SettingsControls C# project](https://github.com/CommunityToolkit/Windows/blob/main/components/SettingsControls/src/CommunityToolkit.WinUI.Controls.SettingsControls.csproj)

## 决策状态

| 项目 | 调研结果 | 架构合同 |
| --- | --- | --- |
| UI 框架 | WinUI 3 是 Windows App SDK 的原生桌面 UI 框架 | 采用 C++/WinRT + XAML |
| 部署 | unpackaged self-contained 可 xcopy，但输出为多文件目录 | 接受目录交付；不再承诺 dependency-free 单 EXE |
| 入口 | 可以关闭 XAML 生成的 main 并自定义 `wWinMain` | 同 EXE；仅 GUI 分支调用 `Application::Start` |
| CLI 隔离 | 默认 self-contained auto-initializer 在 `main` 前加载 Windows App Runtime DLL | 只承诺“不启动 XAML/UI”，不承诺“不加载 Runtime” |
| 构建 | 官方项目使用 `.vcxproj`、NuGet、XAML/PRI MSBuild targets | Windows app 由 MSBuild 构建；CMake 保留共享 Core、测试和 macOS |
| Toolkit | 当前目标控件只发布托管 .NET 资产 | C++ UI 不采用 Toolkit Controls |
| WIL | 微软的 header-only C++ 辅助库 | 可用于 Win32/COM 资源和错误处理，不用于 UI 状态机 |

## 1. Unpackaged self-contained 的真实边界

Windows App SDK 默认是 framework-dependent；self-contained 会随应用携带 Windows App SDK 依赖，不要求目标机另装匹配的 Windows App Runtime。其代价是 unpackaged 输出更大、启动更慢、内存代码页不能与其他应用共享，并且 Windows App SDK 修复不会由框架包自动服务，项目必须重新构建和发布应用。[Deployment overview](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/deploy-overview)

设置 `WindowsAppSDKSelfContained=true` 后，Framework 包内容会提取到 build
output。对于 unpackaged 应用，文件复制到 EXE 旁即可 xcopy-style 分发；本
revision 不提供正式 installer lifecycle。[Self-contained deployment guide](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/self-contained-deploy/deploy-self-contained-apps)

C++ self-contained 不是简单切换一个属性。微软明确要求 Hybrid CRT，并推荐从 `Directory.Build.props` 导入官方 `HybridCRT.props`；官方样例同时设置 `WindowsPackageType=None`、`WindowsAppSDKSelfContained=true`、`UseWinUI=true`，并包含 XAML `ApplicationDefinition`、`Page`、MIDL 和 PRI 资源项目项。[Hybrid CRT guidance](https://github.com/microsoft/WindowsAppSDK/blob/main/docs/Coding-Guidelines/HybridCRT.md) [Sample `Directory.Build.props`](https://github.com/microsoft/WindowsAppSDK-Samples/blob/main/Samples/SelfContainedDeployment/cpp/cpp-winui-unpackaged/Directory.Build.props) [Sample `.vcxproj`](https://github.com/microsoft/WindowsAppSDK-Samples/blob/main/Samples/SelfContainedDeployment/cpp/cpp-winui-unpackaged/SelfContainedDeployment.vcxproj)

Self-contained 不等于所有 Windows App SDK API 都摆脱 MSIX 组件。通知、Push 等少数 API 仍依赖 Singleton 等额外包；若未来改用 Windows App SDK App Notifications，必须先调用其 `IsSupported` 并另做部署决定。当前 Win32 托盘/通知实现不应为了 UI 迁移被无意替换。[Additional MSIX package dependencies](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/self-contained-deploy/deploy-self-contained-apps#dependencies-on-additional-msix-packages)

## 2. 同一 C++ EXE 的启动边界

WinUI 的 C++ XAML 编译器生成入口时会调用 `Application::Start`；定义 `DISABLE_XAML_GENERATED_MAIN` 可关闭该入口。微软自己的 XAML Islands 样例用这一宏提供自定义 `wWinMain`，证明入口归应用管理是受支持的工程形态。[XAML compiler template](https://github.com/microsoft/microsoft-ui-xaml/blob/main/src/XamlCompiler/BuildTasks/Microsoft/Xaml/XamlCompiler/CodeGenerators/CppWinRT/CppWinRT_AppPass2.tt) [Custom-main sample](https://github.com/microsoft/WindowsAppSDK-Samples/tree/main/Samples/Islands/SimpleIslandApp/cpp-win32-unpackaged)

本项目入口应遵守以下次序：

1. `wWinMain` 只解析命令行并决定 `Gui` 或 `NonInteractive` 路径；在这一步不构造任何 XAML/WinRT UI 对象。
2. `probe`、`test`、`autounlock` 和仅执行 Login Unlock 的 `startup` 直接调用现有 Application Core 并返回既有 exit code；不得创建 `Application`、`Window`、`DispatcherQueue` 或页面。
3. `gui`、`setup`、`tray` 和启用 Resident Startup 的 `startup` 在 UI 线程调用 `winrt::init_apartment(winrt::apartment_type::single_threaded)`，再调用 `Microsoft::UI::Xaml::Application::Start` 并创建可见或隐藏的 `App` host。[Microsoft custom `wWinMain` sample](https://github.com/microsoft/WindowsAppSDK-Samples/blob/main/Samples/Islands/SimpleIslandApp/cpp-win32-unpackaged/SimpleIslandApp.cpp) [C++/WinRT apartment initialization](https://learn.microsoft.com/en-us/windows/uwp/cpp-and-winrt-apis/get-started)
4. 命令解析、Settings File 路径解析和 Core 依赖不得放在 XAML 类的静态初始化中；否则实际行为会越过上述边界。

Unpackaged self-contained EXE 默认启用 `WindowsAppSdkUndockedRegFreeWinRTInitialize`。Windows App SDK 的 MSBuild targets 会注入一个静态 auto-initializer，并在用户静态对象和 `main` 之前加载 `Microsoft.WindowsAppRuntime.dll`。这不会创建 XAML `Application`，但意味着 CLI 进程可能已加载 Windows App Runtime。[Self-contained auto-initialization contract](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/self-contained-deploy/deploy-self-contained-apps#opting-out-of-or-into-automatic-undockedregfreewinrt-support) [Auto-initializer source](https://github.com/microsoft/WindowsAppSDK/blob/main/dev/Common/WindowsAppRuntimeAutoInitializer.cpp) [Undocked loader source](https://github.com/microsoft/WindowsAppSDK/blob/main/dev/UndockedRegFreeWinRT/UndockedRegFreeWinRT-AutoInitializer.cpp) [MSBuild default](https://github.com/microsoft/WindowsAppSDK/blob/main/build/NuSpecs/Microsoft.WindowsAppSDK.UndockedRegFreeWinRTCommon.targets)

不建议为了让 CLI 的模块列表更“纯”而关闭这个 initializer。官方文档将它定义为 unpackaged self-contained 所需支持，关闭后自行延迟加载 Runtime 会把部署激活细节变成项目维护的自研基础设施。[Self-contained deployment guide](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/self-contained-deploy/deploy-self-contained-apps#opting-out-of-or-into-automatic-undockedregfreewinrt-support)

## 3. MSBuild、NuGet 与 C++/WinRT/XAML

Windows UI 项目应是官方 MSBuild `.vcxproj`。通过 NuGet 引用主包 `Microsoft.WindowsAppSDK`；微软建议一般安装主包，而不是分别选择其内部子包。`UseWinUI`、XAML `ApplicationDefinition`/`Page`、C++/WinRT 代码生成、MIDL、PRI 和 self-contained copy targets 都由该工程图负责。[Existing-project guidance](https://learn.microsoft.com/en-us/windows/apps/windows-app-sdk/use-windows-app-sdk-in-existing-project) [Official sample project](https://github.com/microsoft/WindowsAppSDK-Samples/blob/main/Samples/SelfContainedDeployment/cpp/cpp-winui-unpackaged/SelfContainedDeployment.vcxproj)

Windows UI 不应继续由 CMake 手工调用 XAML compiler。仓库可以继续让 CMake拥有平台无关 Core、纯逻辑测试和 macOS；`Build.ps1` 负责按固定顺序调用 CMake 和 MSBuild，并让 Windows `.vcxproj` 链接同一 Core，而不是复制 `ManagementSession` 或 Settings Draft 状态机。

NuGet 版本必须固定到 stable 版本，并将 restore 作为干净构建的一部分；不能使用浮动版本。升级 Windows App SDK 时必须连同 self-contained 输出、Hybrid CRT、UIA 和系统材质回归一起验证。这是 self-contained“由应用负责服务更新”的直接结果。[Deployment trade-offs](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/deploy-overview)

## 4. 使用系统控件的 Management Window

### NavigationView

`NavigationView` 是自适应顶层导航控件，原生提供左侧 Expanded、Compact、Minimal 模式、pane toggle、选中项、Settings 入口、键盘行为和 UI Automation 基础。应以它替换自绘 Sidebar、导航 hit testing 和手写 pane toggle。[NavigationView guidance](https://learn.microsoft.com/en-us/windows/apps/develop/ui/controls/navigationview) [NavigationView API](https://learn.microsoft.com/en-us/windows/windows-app-sdk/api/winrt/microsoft.ui.xaml.controls.navigationview)

项目不能直接把 `PaneDisplayMode=Auto` 当成领域决策。`Auto` 会根据控件自己的默认阈值在 Left、LeftCompact、LeftMinimal 之间切换；现有 Sidebar preference/Settings Draft resolver 仍应决定用户选择，而窗口空间不足时的 Forced Compact 只投影到控件属性且不得覆盖已保存偏好。[NavigationView adaptive behavior](https://learn.microsoft.com/en-us/windows/apps/develop/ui/controls/navigationview#adaptive-behavior)

### MicaBackdrop / SystemBackdrop

主窗口使用 `Window.SystemBackdrop` + `MicaBackdrop`。Mica 是长期窗口的高性能基础层；Desktop Acrylic 只适用于 flyout、menu 等短暂表面。系统材质不可用时由系统 backdrop 降级，应用正文仍必须有可读的主题资源底色。[System backdrops](https://learn.microsoft.com/en-us/windows/apps/develop/ui/system-backdrops) [Mica guidance](https://learn.microsoft.com/en-us/windows/apps/design/style/mica) [Acrylic guidance](https://learn.microsoft.com/en-us/windows/apps/design/style/acrylic)

不要为 Sidebar 重新实现 DWM alpha、Direct2D 透明清屏或自定义 backdrop controller。只有设计明确需要局部材质时才评估 `SystemBackdropElement`；主窗口方案优先使用 `Window.SystemBackdrop`。[System backdrops](https://learn.microsoft.com/en-us/windows/apps/develop/ui/system-backdrops)

### TitleBar 与 AppWindowTitleBar

Windows App SDK 1.7 起提供原生 `Microsoft.UI.Xaml.Controls.TitleBar`，用于标题、图标、pane toggle、back button 和 caption-button 留白，并能与 `NavigationView` 集成。它比手写标题栏 drag rectangles 更符合“采用现有方案”的目标。[TitleBar control](https://learn.microsoft.com/en-us/windows/apps/develop/ui/controls/title-bar)

`AppWindowTitleBar` 仍负责系统 caption buttons 和低层标题栏属性；系统 Minimize、Maximize/Restore、Close 不应由应用重画。WinUI Window 与 AppWindow 从 Windows App SDK 1.4 起共享同一个 `AppWindowTitleBar` 对象。[Title-bar customization](https://learn.microsoft.com/en-us/windows/apps/develop/title-bar)

### InfoBar 与 ContentDialog

`InfoBar` 用于持久、非阻塞的状态变化，例如保存失败、权限缺失、后台结果或需要用户处理的环境问题。优先使用内建 `Severity`，因为其颜色、图标、主题和辅助技术语义已经配套；颜色不能成为唯一状态信号。[InfoBar guidance](https://learn.microsoft.com/en-us/windows/apps/develop/ui/controls/infobar)

字段校验继续显示在字段附近，不用 dialog。只有用户必须阅读/确认，或执行不可恢复操作时才使用 `ContentDialog`；WinUI 3 要在 `ShowAsync` 前设置 `XamlRoot`，同一窗口一次只能打开一个 dialog。[ContentDialog guidance](https://learn.microsoft.com/en-us/windows/apps/develop/ui/controls/dialogs-and-flyouts/dialogs)

## 5. Windows Community Toolkit 核实结果

当前控件与命名如下：

| 控件 | NuGet 包 | XAML/C# namespace | 官方 API 记录版本 |
| --- | --- | --- | --- |
| `GridSplitter` | `CommunityToolkit.WinUI.Controls.Sizers` | `CommunityToolkit.WinUI.Controls` | `8.2.250402` |
| `SettingsCard` | `CommunityToolkit.WinUI.Controls.SettingsControls` | `CommunityToolkit.WinUI.Controls` | `8.2.250402` |
| `SettingsExpander` | `CommunityToolkit.WinUI.Controls.SettingsControls` | `CommunityToolkit.WinUI.Controls` | `8.2.250402` |

来源：[GridSplitter API](https://learn.microsoft.com/en-us/dotnet/api/communitytoolkit.winui.controls.gridsplitter.-ctor) [SettingsCard API](https://learn.microsoft.com/en-us/dotnet/api/communitytoolkit.winui.controls.settingscard.-ctor) [SettingsExpander API](https://learn.microsoft.com/en-us/dotnet/api/communitytoolkit.winui.controls.settingsexpander.-ctor)

但这些包的当前 NuGet 资产是 `net8.0-windows` / `net9.0-windows` 托管 DLL，仓库实现文件是 `.cs`/`.xaml`，包内没有供 native C++/WinRT 消费的 WinMD/native build 资产。因此“C++/WinRT + 直接使用 Toolkit SettingsControls/Sizers”不是成立的组合。[Sizers NuGet](https://www.nuget.org/packages/CommunityToolkit.WinUI.Controls.Sizers/8.2.250402) [SettingsControls NuGet](https://www.nuget.org/packages/CommunityToolkit.WinUI.Controls.SettingsControls/8.2.250402) [GridSplitter source](https://github.com/CommunityToolkit/Windows/tree/main/components/Sizers/src/GridSplitter) [Settings controls source](https://github.com/CommunityToolkit/Windows/tree/main/components/SettingsControls/src)

保留 C++/WinRT 后采用以下替代：

- 设置页由标准 `Grid`、`TextBlock`、`ToggleSwitch`、`TextBox`、`PasswordBox`、`NumberBox`、`Button` 和原生 `Expander` 组成；使用系统 theme resources，不复制 Toolkit 的源码或模板。
- Sidebar 宽度优先用原生 `Slider` 绑定有效宽度范围，并用紧凑模板表现为 divider，以直接获得键盘步进和 UIA RangeValue 语义。[Slider API](https://learn.microsoft.com/en-us/windows/windows-app-sdk/api/winrt/microsoft.ui.xaml.controls.slider) [Slider accessibility guidance](https://learn.microsoft.com/en-us/windows/apps/develop/ui/controls/slider)
- 如果 `Slider` 无法满足最终交互，局部 `Thumb` 适配器必须保持很薄，并实现匹配的 AutomationPeer；不得重新引入一套通用布局/渲染框架。[Thumb API](https://learn.microsoft.com/en-us/windows/windows-app-sdk/api/winrt/microsoft.ui.xaml.controls.primitives.thumb) [Custom automation peers](https://learn.microsoft.com/en-us/windows/apps/design/accessibility/custom-automation-peers)

## 6. WIL 的适用范围

WIL 是微软维护的 header-only C++ 库，提供 HANDLE/HWND/COM 等 RAII wrapper、Win32 helper、registry helper 和统一的 HRESULT/error handling。官方 NuGet 包名是 `Microsoft.Windows.ImplementationLibrary`；header-only 意味着它不会为 self-contained 交付新增 WIL runtime DLL。[WIL README](https://github.com/microsoft/wil) [WIL NuGet](https://www.nuget.org/packages/Microsoft.Windows.ImplementationLibrary/)

本项目可用 WIL 管理 Win32 handle、COM interop、AppWindow HWND 获取、注册表/启动项和错误边界；WinUI 依赖属性、XAML 对象 lifetime 和 `ManagementSession` 结果仍使用各自原生模型。WIL 不是 UI framework，也不应包装成第二套异常/结果状态机。[WIL facilities](https://github.com/microsoft/wil#readme)

## 7. 可访问性与系统动效

标准 XAML controls 原生提供键盘和 UI Automation 基础，包括 Tab 导航、按钮 Enter/Space 激活及控件对应 patterns；这正是采用 `NavigationView`、`ToggleSwitch`、`NumberBox`、`PasswordBox`、`Slider` 和系统 caption buttons 的主要收益。[Accessibility overview](https://learn.microsoft.com/en-us/windows/apps/design/accessibility/accessibility-overview) [Keyboard accessibility](https://learn.microsoft.com/en-us/windows/apps/design/accessibility/keyboard-accessibility)

系统控件并不自动补齐业务语义。实现仍必须为无可见标签的图标按钮设置可本地化的 accessible name，为输入框建立 label 关系，保持 XAML 顺序与视觉/Tab 顺序一致，并验证导航 selection、pane toggle、divider RangeValue、Settings Draft 状态和错误通知的 UIA properties/patterns。[Basic accessibility information](https://learn.microsoft.com/en-us/windows/apps/design/accessibility/basic-accessibility-information) [AutomationProperties API](https://learn.microsoft.com/en-us/windows/windows-app-sdk/api/winrt/microsoft.ui.xaml.automation.automationproperties)

`InfoBar` 已打开后只修改 Message/Severity 不会自动发 screen-reader notification；需要公告实质变化时，应按官方建议关闭后重新打开，或用经过验证的 UIA live-region 方案，并做去重。[InfoBar updating guidance](https://learn.microsoft.com/en-us/windows/apps/develop/ui/controls/infobar#updating-the-infobar)

动效优先使用控件内建和 XAML theme transitions；微软将系统控件描述为 Fluent by default。任何额外 Composition/XAML 动画都必须查询 `Windows.UI.ViewManagement.UISettings.AnimationsEnabled`，监听设置变化，并在关闭动画时立即呈现最终状态。动效不得承担唯一信息。[Motion in practice](https://learn.microsoft.com/en-us/windows/apps/develop/motion/motion-in-practice) [UISettings.AnimationsEnabled](https://learn.microsoft.com/en-us/uwp/api/windows.ui.viewmanagement.uisettings.animationsenabled) [AnimationsEnabledChanged](https://learn.microsoft.com/en-us/uwp/api/windows.ui.viewmanagement.uisettings.animationsenabledchanged)

颜色和材质使用 theme resources，使 High Contrast 自动解析正确资源；不得用硬编码颜色阻断高对比度资源覆盖。[High-contrast guidance](https://learn.microsoft.com/en-us/windows/apps/design/accessibility/high-contrast-themes)

## 8. 部署与测试限制

必须把以下项目写进后续迁移 issues，尤其是架构验证、入口分流和最终切换任务的验收合同：

1. **Clean deploy**：在没有预装匹配 Windows App Runtime 的干净 Windows 11 24H2 fixture 上，从完整输出目录启动 GUI 和所有 CLI 命令；删除任一必要相邻文件应产生可诊断失败，而不是静默回退。[Self-contained deployment guide](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/self-contained-deploy/deploy-self-contained-apps)
2. **Debug/Release 与架构**：MSBuild/NuGet restore 后分别构建 x64 Debug/Release；若支持 ARM64，C++/WinRT 必须产生独立 ARM64 配置，不能宣称 AnyCPU。[Architecture considerations](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/deploy-overview#architecture-considerations-x64-arm64)
3. **CLI 隔离**：自动化验证 CLI 不创建窗口、不进入 XAML dispatcher、不改变 exit-code/Last Result 合同。允许模块列表包含 `Microsoft.WindowsAppRuntime.dll`，因为这是 self-contained auto-initializer 的正常行为。[Undocked RegFree WinRT initialization](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/self-contained-deploy/deploy-self-contained-apps#opting-out-of-or-into-automatic-undockedregfreewinrt-support)
4. **Core 分层**：现有 CTest 继续覆盖 Sidebar preference、Settings Draft、settings parsing/serialization 和 `ManagementSession`；XAML code-behind 只做 intent/result 映射。
5. **UIA**：在真实交互式桌面按目标 HWND/PID 检查 Name、ControlType、Invoke、SelectionItem、Toggle、RangeValue、焦点顺序和状态变化；Accessibility Insights 自动检查作为门禁，Narrator/键盘作为人工验收。[Accessibility testing](https://learn.microsoft.com/en-us/windows/apps/design/accessibility/accessibility-testing)
6. **视觉与系统状态**：Light/Dark、High Contrast、Transparency off、Animations off、100%/150%/225% DPI、Compact/Expanded、窄窗口、多显示器和 GDI/remote-session 等降级状态分别取证。Backdrop、Narrator、窗口激活和真实 DPI 依赖交互式 Windows composition/session，因此不能用纯 headless 单元测试替代；这是由这些系统集成点得出的测试边界。[System backdrops](https://learn.microsoft.com/en-us/windows/apps/develop/ui/system-backdrops) [Accessibility testing](https://learn.microsoft.com/en-us/windows/apps/design/accessibility/accessibility-testing)
7. **ContentDialog**：测试 `XamlRoot`、单窗口单实例、Esc/Close safe action 和并发请求排队，避免运行时异常。[ContentDialog guidance](https://learn.microsoft.com/en-us/windows/apps/develop/ui/controls/dialogs-and-flyouts/dialogs)
8. **Fixture isolation**：所有验证只使用 disposable settings fixture；不得读取或修改仓库 `settings.ini`，不得调用真实凭据或真实 1Password unlock。

## 对文档修订的直接影响

- 撤销“Windows Management Window 使用 Win32/Common Controls”和“生产依赖为零的 Windows 单 EXE”这两项旧决定；以新的 ADR 明确替代，而不是在旧 ADR 上静默漂移。
- 保留“同一个 EXE 承担 UI 与 automation”，但把边界改写为“非 GUI 路径不启动 XAML/UI”。
- Windows 交付物改称“self-contained application directory”。本 revision 的
  portable copy、启动、完整性检查和 disposable cleanup 必须以完整目录为边界；
  正式 installer、upgrade、repair 和 uninstall lifecycle 留给后续独立决策。
- Issue 09 记录的 renderer、手写 caption、pane toggle、divider UIA peer 和 Direct2D/GDI fallback 不再是目标架构；旧实现只作为切换前的可工作基线保留，并在 WinUI 迁移通过最终验收后删除。
- 不采用 Windows Community Toolkit 控件包。若未来决定将 Windows UI 语言改成 C#，可重新评估它们；当前 C++/WinRT 决策下不复制其托管源码。
- macOS Issue 08 的状态和验证声明不受此调研改变；没有真实 Mac 时继续保持 runtime/material/VoiceOver 项为 Pending。

## 一手来源索引

- [Windows App SDK overview](https://learn.microsoft.com/en-us/windows/apps/windows-app-sdk/)
- [Use Windows App SDK in an existing project](https://learn.microsoft.com/en-us/windows/apps/windows-app-sdk/use-windows-app-sdk-in-existing-project)
- [Deployment overview](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/deploy-overview)
- [Self-contained deployment guide](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/self-contained-deploy/deploy-self-contained-apps)
- [Official self-contained deployment samples](https://github.com/microsoft/WindowsAppSDK-Samples/tree/main/Samples/SelfContainedDeployment)
- [WinUI XAML compiler custom-main support](https://github.com/microsoft/microsoft-ui-xaml/blob/main/src/XamlCompiler/BuildTasks/Microsoft/Xaml/XamlCompiler/CodeGenerators/CppWinRT/CppWinRT_AppPass2.tt)
- [Windows App SDK auto-initializer source](https://github.com/microsoft/WindowsAppSDK/blob/main/dev/Common/WindowsAppRuntimeAutoInitializer.cpp)
- [WinUI controls and system backdrop documentation](https://learn.microsoft.com/en-us/windows/apps/develop/ui/)
- [Windows Community Toolkit official repository](https://github.com/CommunityToolkit/Windows)
- [WIL official repository](https://github.com/microsoft/wil)
- [Windows accessibility testing](https://learn.microsoft.com/en-us/windows/apps/design/accessibility/accessibility-testing)
