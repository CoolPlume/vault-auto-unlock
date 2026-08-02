# Windows 上的 Apple-like Liquid Glass：开源实现调研

> **Superseded architecture note (2026-07-30):** 本文按已退役的 Win32、零生产依赖与单 EXE 合同筛选开源方案，只保留为 historical research。当前 Windows 决策是 WinUI 3 + Windows App SDK + native C++/WinRT，使用 built-in controls 与 unpackaged self-contained directory deployment；以 [Windows App SDK / WinUI 3 架构调研](windows-app-sdk-winui3.md) 和 [ADR-0037](../../../docs/adr/0037-adopt-winui-3-for-windows-management.md) 为准。本文不构成当前 dependency、renderer 或 implementation recommendation。

> 调研快照：2026-07-29（Asia/Shanghai）  
> 资料范围：只使用项目仓库的 README、源码、构建文件、许可证、Release/仓库元数据，以及 Microsoft 官方 API 文档。  
> 活动日期：除明确列出的 Release 外，均采用调研时 GitHub repository metadata 的 `pushed_at`；它表示仓库最近一次 push，不等同于稳定性承诺。

## 结论

Windows **能实现 Liquid Glass 风格**，但要区分两个目标：

1. **平台原生的玻璃材质表达：可做，且适合本项目。** Windows 11 公开提供 Mica、Desktop Acrylic 和 Mica Alt 系统 backdrop。`DWM_SYSTEMBACKDROP_TYPE` 在 Windows 11 Build 22621 起受支持，可通过现有的 `Dwmapi.lib` 直接用于原生 Win32；Windows 11 24H2 已覆盖这一基线。官方枚举明确把 `DWMSBT_MAINWINDOW` 映射为 Mica、`DWMSBT_TRANSIENTWINDOW` 映射为 Desktop Acrylic、`DWMSBT_TABBEDWINDOW` 映射为 Mica Alt，并且材质绘制在整个窗口边界之后（[Microsoft：`DWM_SYSTEMBACKDROP_TYPE`](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwm_systembackdrop_type)、[`DwmSetWindowAttribute`](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/nf-dwmapi-dwmsetwindowattribute)）。
2. **复刻 Apple Liquid Glass 的实时折射、色散、边缘高光和形变：技术上可做，但 Windows 没有对应的一行式公开 API。** 已有开源项目用屏幕捕获加 D3D/HLSL 或 Win2D shader 实现，证明效果可行；它们同时证明了代价：新的 GPU 渲染管线、捕获/共享冲突、多显示器与 HDR 处理、额外 DLL/运行时或大量移植工作。

因此，本项目的推荐路线是：

- **生产实现不引入第三方 UI/材质依赖。** Management Window 使用公开 DWM backdrop；主窗口使用 Mica，真正的瞬态窗口才使用 Desktop Acrylic。配合自绘的半透明色层、细边缘高光、阴影和克制动效，表达 Windows 原生的 Liquid Glass-inspired 设计。
- **不要把“像 Apple 一样实时折射桌面”写成首版硬性验收项。** 若未来仍需要，单独做实验原型并先改写 ADR-0003/ADR-0017 的约束或证明纯系统 API、自绘 D3D、内嵌 shader 仍可保持单 EXE。
- **不安装、不捆绑、也不要求用户运行任何全局 DWM 修改工具。** Mica For Everyone 可用于理解 DWM 属性；DWMBlurGlass、TranslucentFlyouts 只应作为反例或视觉参考。

截至该日期，没有找到一个同时满足以下条件的成熟 drop-in 开源库：**C++23、原生 Win32、Windows 11 24H2、生产零第三方依赖、单 EXE、局部作用于本应用、无全局注入/系统 patch，并提供 Apple 式实时折射。**

## 本仓库的判断基线

本调研按已有长期决定评估，而不是只看效果截图：

- Management Window 必须继续使用 Win32/Common Controls，而不是 Qt、WebView 或 Windows App SDK，以保持单 EXE（[ADR-0003](../../../docs/adr/0003-use-native-win32-for-the-management-window.md)）。
- 生产代码只能依赖标准库和操作系统原生框架（[ADR-0017](../../../docs/adr/0017-keep-production-dependency-free.md)）。
- Windows 最低版本是 Windows 11 24H2；无需为 Windows 10 降级（[ADR-0018](../../../docs/adr/0018-target-windows-11-24h2-and-macos-15.md)）。
- 当前构建使用 C++23、静态 MSVC CRT，并已链接 `Dwmapi.lib`（[CMakeLists.txt](../../../CMakeLists.txt)）。

## 能力边界

| 层级 | Windows 能力 | 视觉结果 | 对本项目的代价 | 结论 |
|---|---|---|---|---|
| 系统 backdrop | `DwmSetWindowAttribute` + Mica/Desktop Acrylic/Mica Alt | 壁纸取色、模糊/半透明、系统主题和降级策略 | 低；无新依赖 | **采用** |
| 自绘材质细节 | Win32 owner-draw、Direct2D/DirectComposition 绘制 tint、stroke、noise、shadow | 可明显增强“玻璃”层级，但没有真实背景折射 | 中；需要重做部分原生控件绘制 | **可纳入 UI 实现** |
| 实时折射 | Windows.Graphics.Capture 或 DXGI Desktop Duplication + D3D/HLSL/Win2D | 折射、色散、边缘光、动态模糊 | 高；新渲染器、GPU/捕获/部署风险 | **只做独立实验** |
| 全局 DWM 修改 | 注入、hook、符号解析、DWM 私有接口 | 可改变全系统标题栏/菜单 | 极高；影响其他进程和系统稳定性 | **禁止** |

Microsoft 将 Mica 定义为一种**不透明、动态、只采样一次桌面壁纸**的长生命周期窗口底材；在关闭透明效果、电池节能、低端硬件、窗口失活或不支持的系统上会回退到实色（[Microsoft：Mica](https://learn.microsoft.com/en-us/windows/apps/design/style/mica)）。Desktop Acrylic 才会显示当前应用后面的桌面/窗口，官方主要建议用于菜单、flyout、非模态 popup 等瞬态表面，并明确警告不要叠加多层 acrylic（[Microsoft：Acrylic](https://learn.microsoft.com/en-us/windows/apps/design/style/acrylic)）。这两者都不是 Apple 式的几何折射镜片。

另一个关键限制是：纯 DWM backdrop 位于**整个顶层 HWND** 后面，不会自动把某个 Win32 child control 变成独立玻璃面板。现有 `STATIC`、`BUTTON`、`EDIT` 等控件若保持不透明背景，材质会被遮住。侧边栏、内容层和交互层仍需透明/自绘表面；Windows App SDK 的 `SystemBackdropElement` 可以把系统材质限定在 XAML 元素内，但这会引入项目明确排除的 WinUI/Windows App SDK 技术栈（[Microsoft：在桌面应用中应用 Mica/Acrylic](https://learn.microsoft.com/en-us/windows/apps/windows-app-sdk/system-backdrop-controller)）。

## 原生 Win32 / DWM 参考

### 1. 公开 DWM API（推荐生产路线；不是第三方仓库）

- **来源与许可：** Windows SDK / 操作系统 API，不需要额外开源依赖；头文件 `dwmapi.h`、链接库 `Dwmapi.lib`（[官方 API 要求](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwm_systembackdrop_type#requirements)）。
- **语言/框架：** 任意 Win32 语言；本项目直接使用 C++23。
- **能力：** 主窗口 Mica、瞬态窗口 Desktop Acrylic、Mica Alt、系统深浅色/透明度策略和实色 fallback。
- **集成成本：低。** 本仓库已经链接 `Dwmapi.lib`，只需在窗口创建/主题变化时设置 DWM 属性，并让需要透出的 client layer 使用透明或自绘背景。
- **风险：** 它只提供系统 backdrop，不提供折射、色散、液态形变，也不替应用解决控件主题、对比度和自绘。应检查 `HRESULT`，保留实色 fallback；不要复制依赖未公开 uxtheme ordinal 的深色模式技巧。
- **适配结论：完全符合。** 这是唯一无需调整 ADR 就能进入生产实现的材质底座。

### 2. [wesmar/KittyPasswordDecryptor](https://github.com/wesmar/KittyPasswordDecryptor)

- **许可：** MIT（[LICENSE.md](https://github.com/wesmar/KittyPasswordDecryptor/blob/main/LICENSE.md)）。
- **语言/框架：** C++23、纯 Win32、静态 CRT；仓库声称零外部依赖和单独 EXE（[README：Feature Overview / Build](https://github.com/wesmar/KittyPasswordDecryptor/blob/main/README.md#feature-overview)）。
- **最近 Release/活动：** `latest`，2026-03-17（[Release](https://github.com/wesmar/KittyPasswordDecryptor/releases/tag/latest)；[metadata](https://api.github.com/repos/wesmar/KittyPasswordDecryptor)）。
- **能力：** 示例直接设置 `DWMWA_SYSTEMBACKDROP_TYPE = DWMSBT_MAINWINDOW`，并同时设置深色标题栏和圆角（[MainDialog.cpp](https://github.com/wesmar/KittyPasswordDecryptor/blob/main/src/ui/MainDialog.cpp)）。
- **集成成本：低，但只应作为几行 API 调用的参考。** 它不是材质库。
- **风险：** 项目规模小、公开历史短；其深色控件路径还动态调用未公开的 `uxtheme.dll` ordinals（[DarkMode.h](https://github.com/wesmar/KittyPasswordDecryptor/blob/main/src/ui/DarkMode.h)），这部分不应复制。README 对 Mica 的最低 build 判断也比当前官方 `DWM_SYSTEMBACKDROP_TYPE` 文档宽松；本项目应以官方 Build 22621 要求为准。
- **适配结论：参考价值高，依赖价值为零。** 可借鉴公开 DWM 调用，不应 vendoring 整个项目。

### 3. [selastingeorge/Win32-Acrylic-Effect](https://github.com/selastingeorge/Win32-Acrylic-Effect)

- **许可：** MIT（[LICENSE](https://github.com/selastingeorge/Win32-Acrylic-Effect/blob/master/LICENSE)）。
- **语言/框架：** C++、Win32、DirectComposition、DWM 私有 API。
- **最近 Release/活动：** 无 GitHub Release；最近 push 2021-09-06（[metadata](https://api.github.com/repos/selastingeorge/Win32-Acrylic-Effect)、[commits](https://github.com/selastingeorge/Win32-Acrylic-Effect/commits/master/)）。
- **能力：** 从 desktop/host backdrop 建立 DirectComposition visual，再加 Gaussian blur、饱和度等；README 也比较了 Desktop Duplication 与 `SetWindowCompositionAttribute` 路线（[README：Possible Methods](https://github.com/selastingeorge/Win32-Acrylic-Effect#possible-methods)）。
- **集成成本：高。** 需要用 DirectComposition 绘制所有叠加内容，不能直接套在当前 common controls 上。
- **风险：** 核心使用 `DwmpCreateSharedThumbnailVisual`、`DwmpCreateSharedVirtualDesktopVisual` 等 DWM 私有 API；作者明确列出非实时、airspace、图标缺失等限制，并只验证 Windows 10 20H2（[README：Known Limitations / Supported Versions](https://github.com/selastingeorge/Win32-Acrylic-Effect#known-limitations)）。长期未维护，不足以证明 24H2 可靠性。
- **适配结论：拒绝。** 只用于理解历史技术路线，不能作为生产依赖或实现基础。

## Windows App SDK / WinUI 参考

### 4. [microsoft/WindowsAppSDK-Samples](https://github.com/microsoft/WindowsAppSDK-Samples) 的 Mica C++ Win32 sample

- **许可：** MIT（[LICENSE](https://github.com/microsoft/WindowsAppSDK-Samples/blob/main/LICENSE)）。
- **语言/框架：** C++/WinRT、原生 HWND、Windows App SDK Composition System Backdrops。
- **最近活动：** 最近 push 2026-07-21（[metadata](https://api.github.com/repos/microsoft/WindowsAppSDK-Samples)、[commits](https://github.com/microsoft/WindowsAppSDK-Samples/commits/main/)）。仓库的 GitHub Release 主要是旧 sample template，不代表各 sample 版本；应按 release branch 与 package version 使用（[根 README：Samples versioning](https://github.com/microsoft/WindowsAppSDK-Samples#-samples-versioning)）。
- **能力：** 官方 `cpp-win32` sample 为 HWND 建立 composition target，然后调用 `MicaController::SetTarget`（[MicaWindow.cpp](https://github.com/microsoft/WindowsAppSDK-Samples/blob/main/Samples/Mica/cpp-win32/WinAppSDKMicaSample/MicaWindow.cpp)）。
- **集成成本：中高。** 示例工程通过 NuGet 引入 Windows App SDK、Windows SDK BuildTools 与 C++/WinRT（[vcxproj](https://github.com/microsoft/WindowsAppSDK-Samples/blob/main/Samples/Mica/cpp-win32/WinAppSDKMicaSample/WinAppSDKMicaSample.vcxproj)）。
- **风险：** Windows App SDK runtime/deployment、C++/WinRT 初始化与 composition lifetime 扩大了构建和安装面；sample 不是稳定的 embeddable library。即使选择 self-contained 部署，通常也是一组框架文件，不是当前单 EXE 合同。
- **适配结论：官方语义和生命周期参考；不引入。** 本项目只需要 backdrop 时，公开 DWM API 更浅、更符合 ADR。

### 5. [microsoft/WinUI-Gallery](https://github.com/microsoft/WinUI-Gallery)

- **许可：** MIT（[LICENSE](https://github.com/microsoft/WinUI-Gallery/blob/main/LICENSE)）。
- **语言/框架：** C#、WinUI 3、Windows App SDK。
- **最近 Release/活动：** v2.9.3，2026-05-27（[Release](https://github.com/microsoft/WinUI-Gallery/releases/tag/v2.9.3)；[metadata](https://api.github.com/repos/microsoft/WinUI-Gallery)）。
- **能力：** 展示 WinUI 3 控件、NavigationView、响应式布局、设计与无障碍用法（[README：Features](https://github.com/microsoft/WinUI-Gallery#-features)）；也是 Microsoft Mica 文档指向的交互参考。
- **集成成本：极高，且没有必要。** 它是完整 C#/XAML 示例应用，不是 C++ Win32 主题库。
- **风险：** 引入将直接推翻 ADR-0003 和 ADR-0017；即便不引入，也不能假定 WinUI 控件的视觉/响应行为会自动出现在 common controls 中。
- **适配结论：仅作为视觉、信息架构、响应式和无障碍参考。**

### 6. [WolfyIt/MuteMic](https://github.com/WolfyIt/MuteMic)

- **许可：** MIT（[LICENSE](https://github.com/WolfyIt/MuteMic/blob/main/LICENSE)）。
- **语言/框架：** C++/WinRT、WinUI 3、Windows App SDK 1.6、Win2D、Windows.Graphics.Capture、D3D11/HLSL。
- **最近 Release/活动：** v1.0.0，2026-07-20（[Release](https://github.com/WolfyIt/MuteMic/releases/tag/v1.0.0)；[metadata](https://api.github.com/repos/WolfyIt/MuteMic)）。
- **能力：** 这是最直接证明“Windows 可做真实折射”的开源应用。它捕获显示器，将窗口后方区域送入 Win2D `PixelShaderEffect`，实现边缘折射、Gaussian frosting、noise 与 glow；HLSL 只在窗口边缘带折射，中央保持清晰（[LiquidGlass.hlsl](https://github.com/WolfyIt/MuteMic/blob/main/Core/LiquidGlass.hlsl)、[LiquidGlassBackdrop.cpp](https://github.com/WolfyIt/MuteMic/blob/main/Core/LiquidGlassBackdrop.cpp)）。
- **集成成本：很高。** 需迁移整个捕获/Win2D/XAML composition 管线，或重新用纯 D3D/DirectComposition 实现。仓库要求用户安装 Windows App Runtime 1.6，并在输出旁复制 `Microsoft.Graphics.Canvas.dll` 和 `LiquidGlass.cso`（[README：Build](https://github.com/WolfyIt/MuteMic#build)、[vcxproj](https://github.com/WolfyIt/MuteMic/blob/main/MuteMic.vcxproj)）。
- **风险：** 捕获模式需要 `WDA_EXCLUDEFROMCAPTURE` 避免窗口捕获自身；这会影响屏幕共享，因此项目又实现冻结 snapshot 模式。代码还要管理每显示器捕获、frame pool、窗口移动重捕获、GPU 资源释放和约 30fps 节流；官方文档也要求先检查 capture 支持并处理 resize、device loss、HDR 像素格式与 UI-thread composition（[Microsoft：Screen capture](https://learn.microsoft.com/en-us/windows/uwp/audio-video-camera/screen-capture)）。当前 vcxproj 包含指向作者本机 NuGet cache 的 Win2D DLL 路径，并维护手写 XAML 生成文件，生产可复现性仍需额外治理。
- **适配结论：最有价值的实验参考，但不能直接采用。** 它不满足零依赖、单 EXE 和原生 common-controls 边界。

## 全局 DWM 修改工具

### 7. [MicaForEveryone/MicaForEveryone](https://github.com/MicaForEveryone/MicaForEveryone)

- **许可：** MIT（[LICENSE](https://github.com/MicaForEveryone/MicaForEveryone/blob/reset-winui3/LICENSE)）。
- **语言/框架：** 当前 2.x rewrite 是 C#、WinUI 3；独立配置工具/后台组件。
- **最近 Release/活动：** 2.0.6.0，2026-05-26；最近 push 2026-07-17（[Release](https://github.com/MicaForEveryone/MicaForEveryone/releases/tag/2.0.6.0)、[metadata](https://api.github.com/repos/MicaForEveryone/MicaForEveryone)）。
- **能力：** 通过 `DwmSetWindowAttribute` 等方式，按规则给其他 Win32 应用的 frame/background 请求 Mica 或其他 backdrop；README 明确说明它本身不渲染材质，只要求 Windows 渲染（[README](https://github.com/MicaForEveryone/MicaForEveryone/blob/reset-winui3/README.md)）。
- **集成成本：不适用。** 它是面向系统范围的最终用户工具，不是 C++ embeddable library。
- **风险：** 需要独立安装、运行与规则配置；UI 效果受目标应用绘制方式和 DWM 决策影响。要求本项目用户安装它会让视觉依赖外部全局状态，并影响其他窗口。
- **适配结论：不集成。** 可用来验证不同 DWM backdrop 的外观，但生产代码应直接调用相同的公开 DWM API，只修改自己的 HWND。

### 8. [Maplespe/DWMBlurGlass](https://github.com/Maplespe/DWMBlurGlass)

- **许可：** LGPL-3.0（[COPYING.LESSER](https://github.com/Maplespe/DWMBlurGlass/blob/master/COPYING.LESSER)）。
- **语言/框架：** C++，DWM reverse engineering、hook、MinHook、WIL、pugixml、MiaoUI 等。
- **最近 Release/活动：** 2.3.2 Beta3，2025-12-19；最近 push 2026-03-26（[Release](https://github.com/Maplespe/DWMBlurGlass/releases/tag/2.3.2b3)、[metadata](https://api.github.com/repos/Maplespe/DWMBlurGlass)）。
- **能力：** 对全局标题栏应用 Blur、Aero、Acrylic、Mica/Mica Alt，可调半径、混色、反射与视差；也提供仅用公开接口的 `SystemBackdrop` 模式（[README：Effects / Material Effects](https://github.com/Maplespe/DWMBlurGlass#effects)）。
- **集成成本：不可接受。** 工具需要安装到系统，非公开模式会下载 DWM symbols 并 hook 系统 compositor；依赖清单包含 MinHook 等（[README：Install / Dependencies](https://github.com/Maplespe/DWMBlurGlass#how-to-use)）。
- **风险：** Windows 更新后的符号兼容、DWM 稳定性、系统范围影响、安全软件误报，以及 LGPL/第三方依赖合规。项目 README 自己说明其 custom blur 来自 DWM reverse analysis。
- **适配结论：拒绝。** 不应成为应用要求、依赖或代码来源；只可观察不同材质配方。

### 9. [ALTaleX531/TranslucentFlyouts](https://github.com/ALTaleX531/TranslucentFlyouts)

- **许可：** LGPL-3.0（[COPYING.LESSER](https://github.com/ALTaleX531/TranslucentFlyouts/blob/master/COPYING.LESSER)）。
- **语言/框架：** C++、Detours/WIL、全局应用注入与自定义 Win32 popup menu 绘制。
- **最近 Release/活动：** v3.1.1，2024-03-25；最近 push 2024-08-02；仓库已经 archived（[Release](https://github.com/ALTaleX531/TranslucentFlyouts/releases/tag/v3.1.1)、[metadata](https://api.github.com/repos/ALTaleX531/TranslucentFlyouts)）。
- **能力：** 为 Win32 popup menu 增加 Acrylic、Mica/Mica Alt、自绘和 Fluent animation。
- **集成成本/风险：不可接受。** README 明确宣布停止开发，并说明全局注入会导致 .NET 应用和部分带 anti-cheat 的游戏崩溃，首次或 Windows 更新后还需下载 symbols（[README 顶部声明](https://github.com/ALTaleX531/TranslucentFlyouts/blob/master/README.md)）。
- **适配结论：明确拒绝。** 这正是“无全局系统 patching”约束要排除的路线。

## 原生 shader、Web 与视觉算法参考

### 10. [Pondot/liquidDX11](https://github.com/Pondot/liquidDX11)

- **许可：** 原创应用代码 MIT；捆绑的 Dear ImGui、FreeType、字体/图标各自保留许可证（[LICENSE.txt](https://github.com/Pondot/liquidDX11/blob/main/LICENSE.txt)、[THIRD-PARTY-NOTICES](https://github.com/Pondot/liquidDX11/blob/main/examples/example_win32_directx11/THIRD-PARTY-NOTICES.md)）。
- **语言/框架：** C++、Win32、Direct3D 11、HLSL、DXGI Desktop Duplication、Dear ImGui、FreeType。
- **最近 Release/活动：** 无 GitHub Release；最近 push 2026-06-01（[metadata](https://api.github.com/repos/Pondot/liquidDX11)、[commits](https://github.com/Pondot/liquidDX11/commits/main/)）。
- **能力：** 实时桌面折射、Dual Kawase blur、色散、边缘光、阴影、rounded SDF panes、spring widgets；是真正的 Win32 GPU overlay，而非浏览器效果（[README：Overview / Key Features](https://github.com/Pondot/liquidDX11#overview)）。
- **集成成本：极高。** README 明确称其为 source release 而不是 SDK；UI 建立在 Dear ImGui custom widget kit 上，包含字体、资源、配置与可选 ffmpeg recorder。
- **风险：** DXGI Desktop Duplication 在 remote desktop、非标准 session 或特殊 GPU/display 上可能失败；窗口需使用 `SetWindowDisplayAffinity` 避免捕获自身，且 capture 可见性会影响 OBS/截图行为（[README：Important Notes](https://github.com/Pondot/liquidDX11#important-notes)）。移植 effect 意味着为当前 Win32 controls 新建完整渲染层。
- **适配结论：shader、参数和性能原型参考；不引入。**

### 11. [OverShifted/LiquidGlass](https://github.com/OverShifted/LiquidGlass)

- **许可：** MIT（[LICENSE](https://github.com/OverShifted/LiquidGlass/blob/master/LICENSE)）。
- **语言/框架：** C++17、CMake、OpenGL renderer、Dear ImGui；依赖 `OverEngine` git submodule（[CMakeLists.txt](https://github.com/OverShifted/LiquidGlass/blob/master/CMakeLists.txt)、[.gitmodules](https://github.com/OverShifted/LiquidGlass/blob/master/.gitmodules)）。
- **最近 Release/活动：** 无 GitHub Release；最近 push 2026-05-23（[metadata](https://api.github.com/repos/OverShifted/LiquidGlass)、[commits](https://github.com/OverShifted/LiquidGlass/commits/master/)）。
- **能力：** 用近似 SDF 的 shader 绘制 squircle refraction，并组合 blur、noise 与 glow；README 提供完整效果、纯折射和反向折射对照（[README](https://github.com/OverShifted/LiquidGlass/blob/master/README.md)）。
- **集成成本：高。** 它折射的是自己 renderer 里的背景 framebuffer，不是 Windows 窗口后方的桌面；要移植到本项目仍需先解决 backdrop acquisition 和 Win32/DirectComposition 合成。
- **风险：** 引擎、OpenGL、ImGui 和资源依赖偏离现有架构；demo 参数不是无障碍、HDR、多 DPI 或低功耗产品策略。
- **适配结论：可借鉴 shader 数学与视觉参数，不可直接依赖。**

### 12. [shuding/liquid-glass](https://github.com/shuding/liquid-glass)

- **许可：** MIT（[LICENSE](https://github.com/shuding/liquid-glass/blob/main/LICENSE)）。
- **语言/框架：** JavaScript + SVG filters。
- **最近 Release/活动：** 无 GitHub Release；最近 push 2026-03-26（[metadata](https://api.github.com/repos/shuding/liquid-glass)、[commits](https://github.com/shuding/liquid-glass/commits/main/)）。
- **能力：** 一个很小的网页实验，通过生成 displacement map 并应用 SVG filter，复现边缘折射（[README](https://github.com/shuding/liquid-glass/blob/main/README.md)、[liquid-glass.js](https://github.com/shuding/liquid-glass/blob/main/liquid-glass.js)）。
- **集成成本/风险：** 无法嵌入原生 Win32；浏览器 filter 的采样对象、坐标系和合成器与 DWM/DirectComposition 不同。
- **适配结论：适合校准视觉语言和位移曲线，不是 Windows 实现依赖。**

### 13. [rdev/liquid-glass-react](https://github.com/rdev/liquid-glass-react)

- **许可：** MIT（[LICENSE](https://github.com/rdev/liquid-glass-react/blob/master/LICENSE)）。
- **语言/框架：** TypeScript、React 18+、SVG `feDisplacementMap`、Canvas 生成的 displacement map、CSS `backdrop-filter`（[package.json](https://github.com/rdev/liquid-glass-react/blob/master/package.json)、[src/index.tsx](https://github.com/rdev/liquid-glass-react/blob/master/src/index.tsx)）。
- **最近 Release/活动：** 无 GitHub Release；最近 push 2025-06-13（[metadata](https://api.github.com/repos/rdev/liquid-glass-react)、[commits](https://github.com/rdev/liquid-glass-react/commits/master/)）。
- **能力：** 多折射模式、frost、色差、edge highlight、hover/click 和 elastic mouse response；README 明确说明 Safari/Firefox 只能部分呈现，`shader` 模式最准但最不稳定（[README](https://github.com/rdev/liquid-glass-react/blob/master/README.md)）。
- **集成成本/风险：** Web-only；将网页坐标、DOM backdrop 和浏览器兼容策略机械翻译到 Win32 不可靠。仓库缺少近期维护活动和正式 Release。
- **适配结论：只用于交互动效和参数参考。**

### 14. [iyinchao/liquid-glass-studio](https://github.com/iyinchao/liquid-glass-studio)

- **许可：** MIT（[LICENSE](https://github.com/iyinchao/liquid-glass-studio/blob/main/LICENSE)）。
- **语言/框架：** TypeScript、WebGL2/WebGPU、多 pass shader。
- **最近 Release/活动：** 无 GitHub Release；最近 push 2026-06-26（[metadata](https://api.github.com/repos/iyinchao/liquid-glass-studio)、[commits](https://github.com/iyinchao/liquid-glass-studio/commits/main/)）。
- **能力：** refraction、dispersion、Fresnel、superellipse、blob merging、glare、Gaussian blur masking、spring animation，并提供实时参数调节（[README：Features / Technical Highlights](https://github.com/iyinchao/liquid-glass-studio#features)）。
- **集成成本/风险：** 完整 WebGL/WebGPU 工具，不是 native library；README 的 TODO 仍把“UI Content inside of shape”列为未完成，说明它更适合作为材质实验室而非应用控件系统。
- **适配结论：很好的视觉 tuning reference；不引入。**

## 推荐决策

### 生产方案

1. Management Window 顶层 HWND 使用公开的 `DWMSBT_MAINWINDOW`。不要把 `DWMSBT_TRANSIENTWINDOW` 强行用于长生命周期主窗口；官方语义和性能策略都把 Desktop Acrylic 定位为瞬态材质。
2. 侧边栏与统一标题栏让底层 Mica 可见；内容区使用近实色、低透明度的自绘层。交互层用细高光、边缘 tint、阴影和短促状态动画模拟光学层级，而不是在每个 card 上创建一个 backdrop。
3. 原生 menu、flyout、Close Choice/Task Dialog 优先采用系统自身的瞬态材质和主题；不要为它们安装全局 menu hook。
4. 关闭透明度、高对比度、节能、失活窗口和 composition 不可用时必须有明确实色 token。DWM 的 Mica 会自动退化，但自绘层仍需显式配合。
5. 文档中把 Windows 成果称为“Windows 原生的 Liquid Glass 诠释”或“Liquid Glass-inspired”，不要承诺与 macOS 26 的折射行为像素一致。

### 可选实验方案

如果未来要评估真实折射，先建立与生产 UI 隔离的 prototype，并至少验证：

- 100%–200% DPI、不同缩放比例的多显示器和跨屏移动；
- SDR、HDR、不同色彩空间；
- 电池/集显性能、空闲 GPU 占用、窗口移动和 resize latency；
- Remote Desktop、锁屏/安全桌面、显示设备丢失；
- Teams/Zoom/OBS/系统截图中的可见性与 `WDA_EXCLUDEFROMCAPTURE` 行为；
- Reduced Transparency、High Contrast、Reduced Motion 的实色/无形变 fallback；
- shader bytecode 内嵌资源后是否仍能保持单 EXE，以及是否能完全避免 Win2D、WinUI、Dear ImGui 等运行时依赖。

参考优先级应为：`MuteMic` 的 Windows capture/composition lifecycle > `liquidDX11` 的 D3D11 blur/refraction pipeline > `OverShifted/LiquidGlass` 的 SDF/折射数学 > Web 项目的交互参数。实验通过前，不应把任何一个仓库加入 production dependency graph。

## 一句话答复

**可以。** Windows 11 24H2 能用公开 DWM API做出可靠、原生、零依赖的 Mica/Acrylic 玻璃界面；GitHub 也有真正折射式 Liquid Glass 的 C++ 开源实现。但在本项目现有“C++23 + 原生 Win32 + 单 EXE + 零生产依赖 + 不改全局系统”的约束下，最合理的是直接采用系统 DWM 材质并自绘细节，开源 shader 项目仅作为未来实验和视觉参考。
