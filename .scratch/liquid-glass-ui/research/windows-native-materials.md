# Windows 原生材质与 Liquid Glass 可行性调研

> **Superseded architecture note (2026-07-30):** 本文按已退役的 Win32、零生产依赖与单 EXE 合同评估 Direct2D/DWM 路线，只保留为 historical research。当前 Windows 决策是 WinUI 3 + Windows App SDK + native C++/WinRT，使用 unpackaged self-contained directory deployment；以 [Windows App SDK / WinUI 3 架构调研](windows-app-sdk-winui3.md) 和 [ADR-0037](../../../docs/adr/0037-adopt-winui-3-for-windows-management.md) 为准。本文的推荐与排除项不得作为当前实现或验收依据。

调研日期：2026-07-29

## 结论

原生 Win32 应用可以在 Windows 11 24H2 上做出明确的“玻璃”视觉语言，但不能把 Windows 的系统材质描述成 Apple Liquid Glass 的等价实现。Apple 对 Liquid Glass 的官方定义包含实时反射、折射、随内容和运动变化的高光，以及控件形态变化；Windows 的公开系统材质提供 Mica、Desktop Acrylic 和 backdrop sampling，但没有一条公开、低成本的系统 API 能直接提供同等的动态折射或透镜效果。[Apple Newsroom](https://www.apple.com/newsroom/2025/06/apple-introduces-a-delightful-and-elegant-new-software-design/) [Apple adoption guide](https://developer.apple.com/documentation/technologyoverviews/adopting-liquid-glass)

对本项目的推荐是：

1. 主窗口通过 `DwmSetWindowAttribute` 把 `DWMWA_SYSTEMBACKDROP_TYPE` 设为 `DWMSBT_MAINWINDOW`，获得系统 Mica 基底；标题栏和侧边栏让基底可见，正文保持稳定、清晰的内容底面。[DWM_SYSTEMBACKDROP_TYPE](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwm_systembackdrop_type) [DwmSetWindowAttribute](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/nf-dwmapi-dwmsetwindowattribute)
2. 首轮生产合同使用 DWM Mica，并允许真正短暂的顶层表面请求公开的 Desktop Acrylic；Acrylic 不得覆盖长期 Management Window。`Windows.UI.Composition` Host Backdrop 只作为有边界区域的候选验证，所有材质都必须保留纯色降级。[Acrylic guidance](https://learn.microsoft.com/en-us/windows/apps/design/style/acrylic) [CreateHostBackdropBrush](https://learn.microsoft.com/en-us/uwp/api/windows.ui.composition.compositor.createhostbackdropbrush?view=winrt-26100)
3. 用半透明着色、细边缘高光、阴影、噪声和短促动效表达“Liquid Glass 风格”；规格应把 Windows 称为“平台原生的 Fluent glass interpretation”，不承诺真实折射。
4. 首轮明确排除“捕获桌面后逐帧做位移着色器”的真实透镜方案。它技术上可行，但会引入一套屏幕捕获、Direct3D/Direct2D、HDR、多显示器、设备丢失和递归捕获处理，不符合这个小型、生产依赖为零的设置工具的风险收益比。[Desktop Duplication API](https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/desktop-dup-api) [Direct2D displacement map](https://learn.microsoft.com/en-us/windows/win32/direct2d/displacement-map)

## 项目约束

本项目已经决定 Management Window 继续使用原生 Win32 和 Windows Common Controls，不采用 Qt、WebView 或 Windows App SDK；生产代码只依赖标准库和操作系统原生框架，并保持单一 Windows 可执行文件。[ADR-0003](../../../docs/adr/0003-use-native-win32-for-the-management-window.md) [ADR-0017](../../../docs/adr/0017-keep-production-dependency-free.md)

最低系统是 Windows 11 24H2，微软将 24H2 标识为 OS Build 26100；共享 Core 以可移植 C++23 为基线，平台 View 可以使用最低系统已有的 API。[Windows release information](https://learn.microsoft.com/en-us/windows/release-health/windows11-release-information) [ADR-0018](../../../docs/adr/0018-target-windows-11-24h2-and-macos-15.md) [ADR-0010](../../../docs/adr/0010-use-portable-modern-cpp-in-the-shared-core.md)

这意味着 Build 22000 或 22621 起提供的 DWM/Composition 能力都在兼容范围内；项目当前也已经链接 `Dwmapi.lib`。[DWM window attributes](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwmwindowattribute) [CMakeLists.txt](../../../CMakeLists.txt)

## 先定义视觉差距

Apple 把 Liquid Glass 描述为“translucent material”且会“reflects and refracts its surroundings”，并说明它使用实时渲染、随运动产生 specular highlights；侧边栏会折射背后内容并反射周围内容和墙纸。[Apple Newsroom](https://www.apple.com/newsroom/2025/06/apple-introduces-a-delightful-and-elegant-new-software-design/)

Apple 的开发者指南进一步把它定义为结合玻璃光学属性和流动感的动态材质，作为控件与导航的独立功能层；标准 AppKit 控件会由系统自动适配透明度、运动和无障碍设置。[Apple adoption guide](https://developer.apple.com/documentation/technologyoverviews/adopting-liquid-glass)

因此，以下能力不能混为一谈：

- **Mica**：个性化的窗口基底，不是透明玻璃。
- **Acrylic/backdrop blur**：对背景进行模糊、着色和噪声合成，接近毛玻璃。
- **Refraction/lensing**：重新采样并空间位移背景像素，是 Liquid Glass 与普通毛玻璃之间最明显的技术差异。
- **Specular and motion response**：可以在 Windows 上用应用自有高光、动画和交互状态近似，但不是系统自动提供的 Liquid Glass 行为。

## 能力矩阵

| 路径 | 能看到什么 | 可做效果 | 真实折射 | 24H2 | 运行时/工程代价 | 本项目判断 |
| --- | --- | --- | --- | --- | --- | --- |
| DWM `DWMWA_SYSTEMBACKDROP_TYPE` | Mica 取墙纸与主题；Desktop Acrylic 显示窗口后的桌面与其他窗口 | 系统管理的 Mica、Desktop Acrylic、Mica Alt | 否 | 是，最低 Build 22621 | `Dwmapi.dll`，纯 Win32 | **主窗口 Mica 与受限的短暂表面 Acrylic 已承诺** |
| Windows App SDK backdrop controllers | 与系统 backdrop 相同 | 可配置 tint、luminosity、fallback，并处理系统策略 | 否 | 是 | Windows App SDK、C++/WinRT、DispatcherQueue；unpackaged 还需匹配的 Runtime Redistributable | **与 ADR 冲突** |
| Inbox `Windows.UI.Composition` + Host Backdrop | 视觉后方、窗口绘制前的背景 | 有边界的 blur、tint、blend、animation | 公共 Composition effect graph 不支持 displacement/custom shader | 是，Win32 host flag 最低 Build 22000 | WinRT interop、composition tree、DPI/命中测试；复杂效果常依赖 Win2D effect descriptions | **仅作受控原型** |
| DirectComposition | 应用自己的 visual subtree | 固定效果，例如 Gaussian blur 和 blend | 无任意 shader；不自动取得跨窗口折射输入 | 是 | 原生 `Dcomp.dll`，但图形基础设施复杂 | **不作为 backdrop 主路径** |
| Direct2D/Direct3D + 捕获 | 应用提供的图像；配合捕获时可取得显示器帧 | 内建 displacement 或自定义 HLSL | 是 | 是 | 屏幕捕获、GPU surface、同步、多显示器/HDR/设备丢失 | **首轮排除** |

矩阵依据：DWM 枚举把 `MAINWINDOW`、`TRANSIENTWINDOW`、`TABBEDWINDOW` 分别映射为当前 Windows 11 的 Mica、Desktop Acrylic、Mica Alt，并声明最低 Build 22621。[DWM_SYSTEMBACKDROP_TYPE](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwm_systembackdrop_type) Win32 可以承载 Windows Runtime Composition visual tree。[Using the Visual Layer with Win32](https://learn.microsoft.com/en-us/windows/uwp/composition/using-the-visual-layer-with-win32) Composition effect graph 使用内建着色器且不允许指定自定义 shader。[CompositionEffectBrush](https://learn.microsoft.com/en-us/uwp/api/windows.ui.composition.compositioneffectbrush?view=winrt-26100) Direct2D 则支持标准 HLSL 自定义效果和内建 displacement map。[Direct2D custom effects](https://learn.microsoft.com/en-us/windows/win32/direct2d/custom-effects) [Direct2D displacement map](https://learn.microsoft.com/en-us/windows/win32/direct2d/displacement-map)

## 1. DWM 系统 backdrop

`DWM_SYSTEMBACKDROP_TYPE` 是公开的 Win32 API，控制 DWM 在整个窗口边界后绘制的系统材质，并包含非客户区；最低支持 Windows 11 Build 22621，因此项目的 Build 26100 基线完整覆盖。[DWM_SYSTEMBACKDROP_TYPE](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwm_systembackdrop_type)

DWM 绘制的是窗口内容之后的 backdrop；现有 GDI/Common Controls 的不透明背景仍会覆盖它，所以希望显示 Mica 的标题栏、侧边栏或留白区域必须避免再次用不透明画刷填满。[DWM_SYSTEMBACKDROP_TYPE](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwm_systembackdrop_type) [Current Win32 controls](../../../platform/windows/management_window_windows.cpp)

当前 Windows 11 映射如下，但微软明确保留未来改变具体材质的权利，所以实现和规格都应该表达窗口的语义角色，而不是依赖某个未承诺永远不变的像素配方。[DWM_SYSTEMBACKDROP_TYPE](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwm_systembackdrop_type)

- `DWMSBT_MAINWINDOW`：长期存在的主窗口，当前对应 Mica。
- `DWMSBT_TRANSIENTWINDOW`：短暂窗口，当前对应最亮的 Desktop Acrylic。
- `DWMSBT_TABBEDWINDOW`：带标签标题栏的窗口，当前对应 Mica Alt。
- `DWMSBT_AUTO`：DWM 可以只在默认标题栏后绘制，也可能基于内部启发式完全不绘制，因此不适合需要确定性视觉结果的主窗口。

### Mica 的边界

Mica 是不透明动态材质，只采样一次桌面墙纸以控制性能，并在窗口失活时回退到中性色；它不会持续显示或折射后方其他应用。[Mica guidance](https://learn.microsoft.com/en-us/windows/apps/design/style/mica)

因此，Mica 很适合本项目长期存在的 Management Window 基底，但不能在规格中被写成“实时透明液态玻璃”。

### Acrylic 的边界

Background Acrylic 会显示当前应用后方的桌面墙纸与其他窗口，其配方由背景、模糊、排除混合、色调和噪声组成，因此它是 Windows 最接近毛玻璃的原生材质。[Acrylic guidance](https://learn.microsoft.com/en-us/windows/apps/design/style/acrylic)

微软建议把 background acrylic 用于短暂表面，并明确反对在应用的大面积背景上使用 Desktop Acrylic；固定垂直面板通常应优先使用不透明背景，只有覆盖内容的面板才建议使用 in-app acrylic。[Acrylic guidance](https://learn.microsoft.com/en-us/windows/apps/design/style/acrylic)

Acrylic 是 GPU 密集效果；Battery Saver、关闭 Transparency Effects、高对比度和低端硬件等状态会让它变成纯色降级。[Acrylic guidance](https://learn.microsoft.com/en-us/windows/apps/design/style/acrylic)

### 24H2 的 alpha 补充能力

`DWMWA_REDIRECTIONBITMAP_ALPHA` 从 Build 26100 起允许 DWM 使用窗口重定向位图中的预乘 alpha；它有助于呈现视觉上透明或非矩形的像素内容，但不改变 HWND 的窗口区域或命中测试形状，而且 API 只定义 alpha 合成，不提供背景模糊、采样或折射。[DWMWINDOWATTRIBUTE](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwmwindowattribute)

## 2. Windows App SDK backdrop controllers

微软当前的 Win32 Mica 指南使用 `MicaController`、`Compositor` 和 `DispatcherQueue`；对于 unpackaged 应用，指南要求引用 Windows App SDK 并安装匹配的 Windows App Runtime Redistributable。[Apply Mica in Win32 apps](https://learn.microsoft.com/en-us/windows/apps/desktop/modernize/ui/apply-mica-win32)

控制器的优势是可以设置 tint、tint opacity、luminosity opacity 和 fallback color，并处理主题、激活状态与系统策略。[Apply system backdrops](https://learn.microsoft.com/en-us/windows/apps/develop/ui/system-backdrops)

`SystemBackdropElement` 也需要明确版本边界：它到 Windows App SDK 2.0 stable（2.0.1）才作为 `Microsoft.UI.Xaml.Controls.SystemBackdropElement` 提供，是 WinUI XAML 控件，不是 Windows App SDK 1.x 或 inbox Win32/Common Controls API。[Windows App SDK 2.0 release notes](https://learn.microsoft.com/en-us/windows/apps/windows-app-sdk/release-notes/windows-app-sdk-2-0) [System backdrops](https://learn.microsoft.com/en-us/windows/apps/develop/ui/system-backdrops)

这条路线技术上支持 Win32 HWND，但会推翻“不要 Windows App SDK”和“生产依赖为零”的现有决定，因此不应在 UI 文档中被默认选中；若未来确实需要控制器的调色和策略能力，应先单独修改 ADR。[Apply Mica in Win32 apps](https://learn.microsoft.com/en-us/windows/apps/desktop/modernize/ui/apply-mica-win32) [ADR-0003](../../../docs/adr/0003-use-native-win32-for-the-management-window.md)

## 3. Inbox Windows Composition 与局部 blur

Win32 C++ 应用可以承载 `Windows.UI.Composition` Visual Layer；官方教程使用 C++/WinRT、`windowsapp.lib`、`DispatcherQueue` 和 `DesktopWindowTarget`，并说明它可以增量叠加到现有 UI，而不替换原有框架。[Using the Visual Layer with Win32](https://learn.microsoft.com/en-us/windows/uwp/composition/using-the-visual-layer-with-win32) [Visual Layer in desktop apps](https://learn.microsoft.com/en-us/windows/uwp/composition/visual-layer-in-desktop-apps)

`CreateHostBackdropBrush` 会采样视觉后方、窗口绘制前的区域；应用不能把像素读回，透明度还受用户设置和电源策略控制。非 UWP Win32 窗口可通过最低 Build 22000 的 `DWMWA_USE_HOSTBACKDROPBRUSH` 启用这一能力。[CreateHostBackdropBrush](https://learn.microsoft.com/en-us/uwp/api/windows.ui.composition.compositor.createhostbackdropbrush?view=winrt-26100) [DWMWINDOWATTRIBUTE](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwmwindowattribute)

这条路径能为限定区域建立 blur、tint、blend 与动画效果，但有三个关键限制：

1. `CompositionEffectBrush` 只编译系统内建着色器，明确不允许指定自定义 shader。[CompositionEffectBrush](https://learn.microsoft.com/en-us/uwp/api/windows.ui.composition.compositioneffectbrush?view=winrt-26100)
2. Win2D 把 `DisplacementMapEffect` 与 `PixelShaderEffect` 都标记为 `NoComposition="true"`，因此不能直接建立“Host Backdrop -> 位移/自定义 pixel shader -> SpriteVisual”的效果链。[DisplacementMapEffect source](https://github.com/microsoft/Win2D/blob/winappsdk/main/winrt/docsrc/effects/DisplacementMapEffect.xml) [PixelShaderEffect source](https://github.com/microsoft/Win2D/blob/winappsdk/main/winrt/docsrc/effects/PixelShaderEffect.xml)
3. 官方桌面集成文档指出复杂 effect chain 依赖 Win2D effect descriptions，同时桌面宿主还需自行处理 hit testing、文本、DPI 和不同 UI 技术间的 airspace。[Visual Layer limitations](https://learn.microsoft.com/en-us/windows/uwp/composition/visual-layer-in-desktop-apps)

因此这条路线适合“局部毛玻璃和高质量动效”的技术验证，不足以单独实现 Apple 式实时折射。

## 4. DirectComposition 与 Direct2D

DirectComposition 的 `SetEffect` 会先把当前 visual 的子树合成到隐式离屏 surface，再把效果输出合成到 composition target；它处理的是应用 visual tree，而不是自动提供任意桌面窗口像素作为可编程输入。[IDCompositionVisual::SetEffect](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-seteffect)

DirectComposition 提供固定的 Gaussian blur 等效果工厂，`Dcomp.dll` 是系统组件；但 `SetEffect` 只接受由同一个 Microsoft DirectComposition device 创建的效果对象，不接受应用自定义实现。[IDCompositionDevice3](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nn-dcomp-idcompositiondevice3) [IDCompositionGaussianBlurEffect](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nn-dcomp-idcompositiongaussianblureffect) [IDCompositionVisual::SetEffect](https://learn.microsoft.com/en-us/windows/win32/api/dcomp/nf-dcomp-idcompositionvisual-seteffect)

Direct2D 则提供内建 displacement map，它根据第二张图的通道强度对第一张图进行空间重采样；Direct2D 还允许使用标准 HLSL 编写自定义 pixel、vertex 或 compute effect。[Direct2D displacement map](https://learn.microsoft.com/en-us/windows/win32/direct2d/displacement-map) [Direct2D custom effects](https://learn.microsoft.com/en-us/windows/win32/direct2d/custom-effects)

这说明 Windows 原生图形栈能够渲染“透镜”，但前提是应用先拥有要被折射的图像。Host Backdrop 不允许读回，而且 Composition 不能把 displacement/custom shader 放入该效果链，所以跨窗口真实折射需要额外捕获路径。[CreateHostBackdropBrush](https://learn.microsoft.com/en-us/uwp/api/windows.ui.composition.compositor.createhostbackdropbrush?view=winrt-26100) [CompositionEffectBrush](https://learn.microsoft.com/en-us/uwp/api/windows.ui.composition.compositioneffectbrush?view=winrt-26100)

## 5. 真实折射的捕获方案

Desktop Duplication API 可以逐帧取得桌面 DXGI surface，并提供 dirty/move rectangles 供 GPU 处理；文档同时要求应用自行处理显示旋转、鼠标指针与多显示器等细节。[Desktop Duplication API](https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/desktop-dup-api)

Windows Graphics Capture 也可取得显示器或应用窗口帧，但标准流程会显示安全选择器和黄色捕获边框；HDR 路径还需选择高精度 surface 并处理 tone mapping。[Windows Graphics Capture](https://learn.microsoft.com/en-us/windows/apps/develop/media-authoring-processing/screen-capture)

为了避免玻璃窗口递归进入自己的捕获画面，可以对本进程顶层窗口使用 `WDA_EXCLUDEFROMCAPTURE`；该能力从 Windows 10 2004 起存在，但微软明确说明它不是严格的内容保护或 DRM 保证。[SetWindowDisplayAffinity](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowdisplayaffinity)

把捕获 surface 输入 Direct2D displacement/custom HLSL 后，的确可以实现真实空间位移。但这会把一次 UI 重设计升级为屏幕捕获和 GPU 渲染子系统。官方合同已经要求处理 DXGI surface、显示旋转、多显示器和 HDR；缩放、窗口跨屏、设备丢失、捕获失败、远程会话和性能降级则是必须另行验证的工程风险。因此本报告将该路线判定为实验性研究，不应进入首轮产品合同。[Desktop Duplication API](https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/desktop-dup-api) [Windows Graphics Capture](https://learn.microsoft.com/en-us/windows/apps/develop/media-authoring-processing/screen-capture)

## 6. 不应使用的旧路径

`DwmEnableBlurBehindWindow` 的文档明确说明，从 Windows 8 开始调用它不再产生 blur 效果，因此它不是 Windows 11 24H2 的现代材质基础。[DwmEnableBlurBehindWindow](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/nf-dwmapi-dwmenableblurbehindwindow)

`SetWindowCompositionAttribute` 没有配套 import library 或 header，微软明确不推荐使用，并要求改用 `DwmSetWindowAttribute`；依赖它的第三方 wrapper 即使当前可运行，也不应成为本项目的长期架构合同。[SetWindowCompositionAttribute](https://learn.microsoft.com/en-us/windows/win32/dwm/setwindowcompositionattribute)

`DwmExtendFrameIntoClientArea` 的“sheet of glass”只描述把 DWM frame 扩展到客户区，不等同 Acrylic 或 Liquid Glass 的实时折射。[DwmExtendFrameIntoClientArea](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/nf-dwmapi-dwmextendframeintoclientarea)

## 7. 对 UI 规格的具体建议

### 必须承诺

- Windows 主窗口以 `DWMSBT_MAINWINDOW` 的语义请求 DWM backdrop；正文使用连续、稳定的内容层，标题栏和侧边栏允许 Mica 基底参与层级表达。[DWM_SYSTEMBACKDROP_TYPE](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwm_systembackdrop_type) [Mica guidance](https://learn.microsoft.com/en-us/windows/apps/design/style/mica)
- Desktop Acrylic 只用于真正短暂的顶层表面；不得让整个长期 Management Window 成为 Acrylic，也不得叠放多个 Acrylic 面板。[Acrylic guidance](https://learn.microsoft.com/en-us/windows/apps/design/style/acrylic)
- 自定义玻璃外观由应用自有的 tint、半透明填充、边缘高光、阴影和噪声表达，且这些修饰不得承担唯一的状态含义。
- Transparency Effects 关闭、High Contrast、Battery Saver、低端硬件或材质不可用时，切换为可读的系统色纯色表面；这些是 Acrylic 官方定义的正常降级状态，不是错误。[Acrylic guidance](https://learn.microsoft.com/en-us/windows/apps/design/style/acrylic)
- 规格使用“共享设计原则与功能一致性”，不要求 Windows 与 macOS 的材质像素一致；这与仓库的 Functional Parity 领域定义一致。[CONTEXT.md](../../../CONTEXT.md)

### 可选技术验证

- 对固定侧边栏或工具浮层制作一个 `Windows.UI.Composition` Host Backdrop 原型，验证 Win32 child controls、键盘焦点、DPI、窗口缩放、Transparency Effects 和多显示器行为。[Using the Visual Layer with Win32](https://learn.microsoft.com/en-us/windows/uwp/composition/using-the-visual-layer-with-win32) [CreateHostBackdropBrush](https://learn.microsoft.com/en-us/uwp/api/windows.ui.composition.compositor.createhostbackdropbrush?view=winrt-26100)
- 如果原型必须引入 Windows App SDK 或 Win2D 二进制依赖，应停止并先提交 ADR，而不是把依赖隐式带入 UI 实现。[Apply Mica in Win32 apps](https://learn.microsoft.com/en-us/windows/apps/desktop/modernize/ui/apply-mica-win32) [ADR-0017](../../../docs/adr/0017-keep-production-dependency-free.md)

### 明确排除

- 不把实时 background displacement、lensing 或桌面捕获作为第一版 Windows UI 的验收条件。
- 不使用 `SetWindowCompositionAttribute`、旧 `DwmEnableBlurBehindWindow` 或依赖未公开 DWM 行为的第三方实现。[SetWindowCompositionAttribute](https://learn.microsoft.com/en-us/windows/win32/dwm/setwindowcompositionattribute) [DwmEnableBlurBehindWindow](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/nf-dwmapi-dwmenableblurbehindwindow)
- 不把 Mica、Acrylic 或静态透明渐变对外称为“与 Apple Liquid Glass 相同”。

## 8. 官方开源参考

这些仓库适合用来理解 API 和验证技术，不应直接被当成产品级 UI 依赖：

- [Windows App SDK C++ Win32 Mica sample](https://github.com/microsoft/WindowsAppSDK-Samples/tree/main/Samples/Mica/cpp-win32)：展示 Win32 HWND、Compositor、DispatcherQueue 和 `MicaController` 的组合；对应指南明确要求 Windows App SDK runtime。[Microsoft Win32 Mica guide](https://learn.microsoft.com/en-us/windows/apps/desktop/modernize/ui/apply-mica-win32)
- [Windows.UI.Composition Win32 samples](https://github.com/microsoft/Windows.UI.Composition-Win32-Samples)：官方 Win32 Visual Layer 示例；Microsoft Learn 的 Win32 教程直接链接其中的 `HelloComposition`。[Using the Visual Layer with Win32](https://learn.microsoft.com/en-us/windows/uwp/composition/using-the-visual-layer-with-win32)
- [WinUI Gallery System Backdrops](https://github.com/microsoft/WinUI-Gallery/tree/main/WinUIGallery/Samples/SystemBackdrops)：观察 Mica、Mica Alt、Acrylic 和系统降级行为，但它是 WinUI/Windows App SDK 示例，不符合当前生产依赖边界。[System backdrops](https://learn.microsoft.com/en-us/windows/apps/develop/ui/system-backdrops)
- [Direct2D custom effects sample](https://github.com/microsoft/Windows-universal-samples/tree/master/Samples/D2DCustomEffects)：展示自定义 pixel、vertex 和 compute shader；它证明自绘折射的图形能力，不提供可直接接入 Host Backdrop 的 Liquid Glass 控件。[Direct2D custom effects](https://learn.microsoft.com/en-us/windows/win32/direct2d/custom-effects)

## 最终建议

在文档中确认 Windows 也“积极拥抱玻璃材质”，但把首轮实现合同写成 **DWM Mica 基底 + 仅限短暂顶层表面的 Desktop Acrylic + 应用自有高光与动效 + 完整纯色降级**。有边界的 Host Backdrop 仍只列为零依赖原型，只有证明不需要 Windows App SDK/Win2D 生产二进制且通过 DPI、可访问性和性能验证后，才能升级为正式合同。这条首轮路线在 Windows 11 24H2 上使用公开 API，保留原生 Win32、C++23、单一可执行文件和生产依赖为零的现有决定。[DWM_SYSTEMBACKDROP_TYPE](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwm_systembackdrop_type) [Acrylic guidance](https://learn.microsoft.com/en-us/windows/apps/design/style/acrylic) [CreateHostBackdropBrush](https://learn.microsoft.com/en-us/uwp/api/windows.ui.composition.compositor.createhostbackdropbrush?view=winrt-26100) [ADR-0003](../../../docs/adr/0003-use-native-win32-for-the-management-window.md) [ADR-0017](../../../docs/adr/0017-keep-production-dependency-free.md)

真实折射/透镜效果应记录为未来独立研究项，只有在产品价值足以承担屏幕捕获与 GPU 渲染子系统后再评估，不能作为本轮 UI 文档的默认承诺。
