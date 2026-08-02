# Adaptive Liquid Glass UI

Status: Apple Music-inspired navigation revision approved. Shared Sidebar
preference and macOS AppKit revision source are implemented; macOS runtime
acceptance and the Windows WinUI 3 implementation remain pending. The legacy
Windows Win32/Direct2D source is a historical baseline only.

## Goal

重新设计 Windows 与 macOS 的完整原生界面族，使 1Password 自动解锁成为一个状态优先、冷静可信、具有明确空间层级的桌面工具。该合同保持 Functional Parity：两端共享信息架构、行为优先级和设计原则，但继续遵循各自平台的原生控件、窗口行为和材质能力，不要求像素级一致。

macOS 以当前 Apple Music 的持久侧边栏、统一窗口层级和克制材质为设计参考；Windows 采用相同的导航模型与信息层级，但使用现代 Fluent、Mica 和 Windows 原生窗口惯例，不复制 macOS 的窗口按钮、图标或控件外观。改造覆盖完整 Management Window，而不是只更换侧边栏。

本规格是当前实现与验收合同。Core、Settings File、命令模式和
Automatic Unlock 行为仍不在界面改造的可变边界内。平台证据见
[Adaptive UI Verification Matrix](verification-matrix.md)；Windows 继续实现与真机验收见
[Windows UI Handoff](windows-handoff.md)。

## Sources

- 既有 Windows 功能规格：[Windows Management Window](../windows-management-window/spec.md)
- 本规格的布局参考：[Adaptive Liquid Glass UI Wireframes](wireframes.md)
- 下一次实现入口：[Apple Music-inspired UI Revision Handoff](revision-handoff.md)
- 领域语言：[CONTEXT.md](../../CONTEXT.md)
- 当前平台 View 决策：[ADR-0037](../../docs/adr/0037-adopt-winui-3-for-windows-management.md)、[ADR-0006](../../docs/adr/0006-align-native-management-experiences.md)、[ADR-0024](../../docs/adr/0024-build-the-macos-view-with-programmatic-appkit.md)
- 平台与依赖约束：[ADR-0017](../../docs/adr/0017-keep-production-dependency-free.md)、[ADR-0018](../../docs/adr/0018-target-windows-11-24h2-and-macos-15.md)；ADR-0037 为 Windows App SDK 建立 Windows-only 例外。
- 自适应材质决策：[ADR-0033](../../docs/adr/0033-use-platform-native-adaptive-glass-materials.md)；其 Windows App SDK 排除条款由 ADR-0037 取代。
- 已被取代的 Windows 历史决策：[ADR-0003](../../docs/adr/0003-use-native-win32-for-the-management-window.md)、[ADR-0036](../../docs/adr/0036-modernize-win32-with-direct2d-and-directwrite.md)
- Windows App SDK 架构调研：[WinUI 3、部署、入口与控件](research/windows-app-sdk-winui3.md)
- Windows 历史材质调研：[原生能力](research/windows-native-materials.md)、[开源项目筛查](research/windows-liquid-glass-open-source.md)；两者只记录旧 Direct2D/Win32 路线和已排除实验，不构成当前实现候选或依赖。
- Apple 官方采用指南：[Adopting Liquid Glass](https://developer.apple.com/documentation/technologyoverviews/adopting-liquid-glass)
- Microsoft 官方材质说明：[DWM system backdrops](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwm_systembackdrop_type)

## Product Position

### Audience

按未来公开分发的产品质量设计。默认用户知道 1Password 的用途，但不了解 Accessibility、Startup Drift、Settings File 或平台启动项的内部机制。常规界面使用直白、可操作的文案；原始计数、状态码和路径信息只在“诊断与维护”中出现。

### Emotional target

界面应让用户感到冷静、可信、精确。玻璃材质负责表达层级与空间关系，不负责制造视觉表演。颜色只在状态语义需要时出现，动效只解释响应、状态变化或来源关系。

### Identity

- 产品显示名称保持“1Password 自动解锁”。
- 使用独立应用图标，不复用或仿制 1Password 的商标、钥匙孔或官方图标。
- “关于”和 First Configuration 的安全说明明确这是独立第三方工具，与 1Password / AgileBits 无隶属关系。
- 应用内常用图标在 macOS 使用 SF Symbols，在 Windows 使用系统原生符号；相同语义保持一致，无文字的图标按钮必须有 Tooltip 和无障碍名称。

## Design Principles

1. **Status first**: 首屏先回答“现在是否可以正常工作”和“下一步是什么”。
2. **Native, not cloned**: macOS 使用 AppKit 的 Liquid Glass；Windows 使用原生 Fluent glass interpretation，不把 Windows 仿制成 macOS。
3. **One clear action**: 概览至多突出一个上下文主操作，标签必须直接描述结果；没有安全下一步时允许不显示。
4. **Progressive disclosure**: 常见路径直接可见，诊断、文件路径和破坏性维护位于次级页面。
5. **Material has a job**: 玻璃只用于导航、工具和交互层，不把每个设置分区做成玻璃卡片。
6. **Behavior stays stable**: 保留显式“保存并应用”、现有设置语义、Manual Unlock Test 和所有恢复规则。
7. **Accessibility is a state**: Reduced Motion、Reduced Transparency、高对比度、增大文本和键盘操作都有正式设计结果。
8. **Brand, not borrowed**: 使用应用图标既有的青绿色品牌色；Apple Music 只提供结构与精致度参考，不复制其粉红色、媒体卡片或品牌资产。

## Functional Boundary

以下合同保持不变：

- Settings File、Last Result 和 Accessibility Authorization History 的位置与语义。
- Login Unlock 与 Resident Startup 相互独立。
- 清除密码会关闭 Login Unlock，但不会关闭 Resident Startup。
- “保存并应用”同时保存目标设置并同步系统启动项。
- Startup Drift 不会在打开窗口时静默修复。
- Manual Unlock Test 只使用已保存设置；存在未保存修改时要求先保存。
- Close Preference、Close Choice、Direct Quit 和未保存修改保护。
- 自动操作、取消、通知、设置损坏恢复和命令模式状态码。

本规格可以改变控件形式、布局、文案层级、验证位置、反馈载体和操作入口，但不能改变上述结果。

## Information Architecture

Management Window 使用持续可见、永不完全隐藏的 Navigation Sidebar，包含四个目的地：

| Destination | Responsibility |
| --- | --- |
| 概览 | 总体结论、Current State、启动状态、权限与凭据就绪、Last Result、上下文主操作 |
| 自动解锁 | 密码、Login Unlock、登录延迟、解锁超时、Manual Unlock Test |
| 驻留模式 | Resident Startup、Close Preference、托盘或菜单栏行为 |
| 诊断与维护 | 技术详情、设置文件、启动项修复、重新加载与重置 |

展开态顶部显示应用图标、产品名和收展命令；“概览”作为直接入口，“自动解锁”与“驻留模式”位于轻量“设置”分组下，“诊断与维护”通过弹性空白固定在底部。紧凑态保持相同顺序，只显示图标。不得增加内容稀薄的独立“主页”“安全”“高级”或“关于”目的地；关于信息和第三方声明进入平台应用菜单或关于窗口。

### Navigation behavior

- Manual Open 与 `gui` 默认打开“概览”。
- `setup` 打开“自动解锁”并聚焦密码输入。
- 同一驻留进程内重新打开窗口时可以保留最近目的地；新的进程仍从“概览”开始。
- 键盘导航立即切换，不等待页面动画。
- 顶部收展命令在 Expanded 与 Compact 两种形式间切换；Compact 是固定图标栏，不是完全隐藏。
- Expanded 形式可以拖动分隔边缘连续调宽。拖动只在 Expanded 范围内改变宽度；到达最小值时停止，不会自动进入 Compact，收起只由明确的收展命令触发。
- Sidebar Presentation Preference 保存用户选择的形式和最后一次 Expanded 宽度。收展命令在明确目标形式时保存一次；Divider 拖动过程只更新内存和布局，在完整手势结束时保存一次，不按帧写盘。
- 呈现偏好通过独立合并路径写入：只能改变已保存设置与 Settings Draft 中的窗口呈现字段，不得提交、清空或重置 Settings Draft，不得触发 `Saved` 反馈、启动项同步或“保存并应用”。
- 窄窗口可以临时强制 Compact；窗口重新变宽后恢复用户原来的形式和 Expanded 宽度，而不是把临时状态写回偏好。
- 切换目的地、保存设置、关闭后在同一 Resident Mode 进程内重开窗口，均不改变 Sidebar Presentation Preference。

## Adaptive Layout

窗口必须连续适配任意可用尺寸，而不是只在少数预设尺寸上成立。

| Width in logical units | Navigation | Content layout |
| --- | --- | --- |
| `>= 1120` | 用户可选 `64` Compact；Expanded 默认为约 `240`，可在约 `200-300` 内拖动 | 内容最大阅读宽度约 `880`；有自然关系时允许双列 |
| `800-1119` | 用户可选 `64` Compact；Expanded 默认为约 `216`，并保留可拖动范围 | 单列内容；标签与控件可保持水平映射 |
| `640-799` | 临时强制约 `64` 的 Compact 图标栏，保留用户偏好 | 单列；标签位于控件上方；操作按优先级换行 |

- 默认目标尺寸约 `960 x 680`，但不得超过当前显示器可用工作区约 85%。
- 最小尺寸约 `640 x 480`；每个目的地独立滚动，侧边栏和上下文工具区保持稳定。
- 2K/4K 屏幕不得无限拉宽表单；额外空间用于稳定边距或有意义的双列关系。
- 默认尺寸下“概览”不需要滚动。
- 所有固定格式元素使用明确约束，状态变化、Tooltip、进度和长文案不得引发布局跳动。
- 保存并恢复窗口位置；显示器移除、分辨率或缩放变化后把窗口约束回可见工作区。
- 保存并恢复 Sidebar Presentation Preference；无效、缺失或超出范围的 Expanded 宽度回退到当前宽度档位的默认值。
- 验证 100%、125%、150%、175% 与 200% DPI，以及增大文本和中英文长度压力。

## Material Architecture

### Three layers

1. **Content layer**: 稳定、清晰、近实色的阅读底面。分区使用间距、标题和对齐组织，不使用重复浮动卡片。
2. **Structural layer**: 侧边栏、统一标题栏、滚动边缘和必要工具区使用较厚的系统玻璃材质。
3. **Interactive layer**: 侧边栏选中态、上下文主按钮、分段控件、Popover 和短暂反馈使用更轻的玻璃表达。

不得在浅色玻璃上继续叠放浅色玻璃。正文、密码字段和长文本区域必须拥有稳定对比度，不依赖背景内容碰巧较暗或较亮。

### macOS

- macOS 26 及更新版本优先使用标准 AppKit split view、toolbar、sheet、popover、control 与 `NSGlassEffectView`，让系统处理 Liquid Glass、焦点、重叠和无障碍适配。
- macOS 15 保持相同信息架构，使用 `NSVisualEffectView`、vibrancy、系统色与近似层级渐进降级。
- 使用统一沉浸式窗口层级：交通灯位于全高 Sidebar 材质上，不保留独立标题条或重复窗口标题；原生拖动、缩放、全屏与窗口菜单行为保持不变。
- 不用自定义背景覆盖标准 Liquid Glass 控件，不在每个内容分区手工添加 visual effect view。
- Reduced Transparency 下使用近实色系统表面；Reduced Motion 下去除形变与位移动画。

### Windows

- Management Window 使用 WinUI 3、Windows App SDK 与 native C++/WinRT，以 XAML 和 code-behind 构建。XAML 层只投影 `ManagementSession` 的 intent/result，不把 WinRT 类型带入 Core 或 management 层。
- 使用 WinUI 3 内建 `NavigationView`、`TitleBar`、`PasswordBox`、`NumberBox`、`ToggleSwitch`、`InfoBar`、`ContentDialog`、`Expander` 等控件，以及 `Controls.Primitives`、`VisualState`、系统 theme resources、系统动画和 UI Automation。不得重建一套通用渲染器、控件库或命中测试系统。
- 主窗口使用 `Window.SystemBackdrop` 与 `MicaBackdrop`。Mica 延伸进入统一标题栏和 Navigation Sidebar；正文使用稳定的系统主题底色。Desktop Acrylic 只用于系统定义的短暂表面，不覆盖长期 Management Window。
- 保留系统最小化、最大化、还原和关闭命令，以及拖动、双击最大化、系统菜单、Snap Layout 和非客户区无障碍行为。`TitleBar` 与 `AppWindowTitleBar` 负责集成，应用不重画 caption buttons。
- Sidebar 用户偏好仍由共享 resolver 决定；`NavigationView` 的显示模式、WinUI 内建 `Slider` 或局部 `Thumb` 适配器只负责呈现。任何局部 adapter 必须薄、可键盘操作，并提供正确 UIA pattern。
- 设置页由标准 XAML controls 与 layout primitives 组合，使用 `VisualState` 处理断点与窄宽度。采用系统控件默认 Fluent 状态，不复制 Windows Community Toolkit 模板或源码。
- 当前 `CommunityToolkit.WinUI.Controls.Sizers` 与 `CommunityToolkit.WinUI.Controls.SettingsControls` 只发布托管 .NET 资产，纯 native C++/WinRT 不能直接消费；本架构不引入 CLR、不拆出 C# UI，也不采用或复制这些 Toolkit controls。只有未来出现受支持的 native projection 时才可另行评估。
- WIL 可用于 HANDLE/HWND/COM、AppWindow interop、注册表与错误边界的 RAII；它不是 UI framework，也不得包装成第二套状态机。
- Transparency Effects 或系统动画关闭、高对比度、节能、材质不可用、远程会话或图形设备异常时，使用 WinUI theme resources 和系统 fallback，保持完整功能、焦点和可读性。
- 不使用屏幕捕获、折射 shader、全局 DWM hook、DLL 注入、未公开 composition API、外部美化工具、WebView、WPF、Qt、Dear ImGui 或第三方 Liquid Glass runtime。
- Windows 成果在规格和发布说明中称为“平台原生玻璃诠释”或“Liquid Glass-inspired”，不宣称与 Apple Liquid Glass 光学行为相同。

### Windows build, entry, and delivery

- Windows production app 的官方构建入口是 MSBuild `.vcxproj`/solution 与锁定版本的 NuGet `PackageReference`。该工程拥有 XAML 编译、C++/WinRT 生成、MIDL/PRI、Windows App SDK self-contained copy 和 Hybrid CRT 集成；不得让 CMake 手工拼装这些步骤。
- CMake 继续拥有共享 Core、纯逻辑测试和 macOS 构建。根目录 `Build.ps1` 负责 restore、构建、测试和 staging，但不能复制 Core、Settings 或 `ManagementSession` 状态机。
- Windows 使用 unpackaged self-contained directory deployment：`WindowsPackageType=None`、`WindowsAppSDKSelfContained=true`，并按微软官方 Hybrid CRT 要求构建。发布物是 EXE、Windows App SDK DLL、资源和其他必需文件组成的完整目录，不是 single-file executable。
- 本 revision 采用 portable run-in-place delivery。staging、复制、启动、完整性检查和 disposable cleanup 都以完整目录为边界；正式 installer、upgrade、repair 和 uninstall lifecycle 留给后续独立任务。
- 仍只有一个 first-party GUI-subsystem EXE entry。自定义 `wWinMain` 先解析命令：`gui`、`setup`、`tray` 和 Resident Startup 初始化 STA 并启动 WinUI host；Management Window 可以在 Resident 启动时保持隐藏。`probe`、`test`、`autounlock`、Login Unlock-only startup 与其他 headless automation 路径不得创建 XAML `Application`、Window、页面或 UI dispatcher，并保留既有 exit code。
- self-contained auto-initializer 可能在 `wWinMain` 前加载 Windows App Runtime DLL；因此合同只承诺 headless 路径“不启动 XAML/UI”，不承诺进程模块列表中完全没有 Windows App SDK 文件。
- 继续保留 Win32 Settings store、Startup Registration、Last Result、受信任的 1Password UI Automation adapter、通知区图标、unsupported-OS TaskDialog、manifest/icon、`asInvoker`、Per-Monitor V2 DPI，以及窗口放置/托盘需要的最小 HWND/AppWindow interop。除 Windows App SDK 没有等价能力的外围边界外，不把旧 Management Window 包进 XAML。

## Visual System

### Typography

- 使用平台系统字体与系统字重，`font-optical-sizing` 或平台等价能力由系统管理。
- 正文和控件字距保持 `0`；不使用负字距或随窗口宽度缩放字号。
- 页面标题保持桌面工具尺度，不使用 Hero 字号。
- 大标题行距更紧，说明文字行距更松；布局随用户文本大小一起扩展。

### Spacing and shape

- 基础间距单位为 `4`，常用间距为 `8 / 12 / 16 / 24 / 32`。
- 常规交互行高约 `44-52`，图标按钮至少 `32 x 32`，且具有稳定点击区域。
- 内容分区保持无框或仅使用轻分隔；确需框定的单个工具或 Modal 圆角不超过 `8`，平台系统控件除外。
- 控件曲率服从所在容器，避免一组不相干的胶囊按钮。

### Content grouping

- 页面标题使用桌面工具尺度和一句任务说明，不保留当前基线中的 Hero 字号或大面积无信息空白。
- 普通设置使用分组设置行：左侧为名称与短说明，右侧为 Switch、Stepper、Menu 或状态值。
- 密码和字段验证使用专用纵向凭据区；Eye 命令位于字段内部，错误紧贴相关字段。
- 分组依靠标题、间距、轻微近实色底层和必要分隔表达，不把每个设置包进独立玻璃卡片。
- 宽度不足时，设置行先变为上下布局，再允许文字换行；不得通过压缩字号、隐藏说明或裁切控件维持横排。
- 页面内上下文操作保持次级样式；Dirty 时固定 Settings Draft 操作区的“保存并应用”继续独占主样式。

### Color

- 完全跟随系统浅色、深色与无障碍外观，不提供应用内主题选择。
- 正常外观使用应用图标既有的青绿色作为品牌强调色，用于 Navigation Sidebar 选中态、主按钮、焦点反馈和少量进度；不使用 Apple Music 粉红色。
- 选中态使用低饱和、低面积的半透明品牌色底层，不铺满高饱和系统高亮色块。深色外观提高品牌色亮度并适当降低饱和度，避免荧光感。
- Windows 高对比度和平台要求系统颜色的状态改用系统强调色与系统边界，不强制品牌色。
- 使用系统语义色表达文本、分隔、选择、成功、警告和错误。
- 成功、警告和错误不能只靠颜色区分，必须同时提供图标与文字。
- 品牌色不能覆盖玻璃前景层的文字，不制造单一蓝色或紫色界面。

## Motion Contract

| Interaction | Motion |
| --- | --- |
| Pointer press | `100-140ms`，即时轻微缩放，目标约 `0.97` |
| Sidebar expand / compact | 无弹跳、可中断的临界阻尼弹簧，response 约 `280-320ms`；从当前屏幕宽度继续 |
| Sidebar divider drag | 与指针 `1:1` 跟随，不添加惯性；松手只停在 Expanded 合法范围内 |
| Sidebar selection | 约 `160ms`，可中断的底层与颜色过渡，不缩放图标 |
| Page change | `120-160ms` 短交叉淡化，不做整页横向滑动 |
| Popover / transient surface | `160-220ms` ease-out，从触发控件方向出现，初始 scale 不低于 `0.95` |
| Status content update | `140-180ms` 交叉淡化，不移动整页 |
| Sheet / dialog | `200-280ms`，中心 Modal 保持中心来源；平台系统动画优先 |

- 不使用 `transition: all`、`scale(0)`、`ease-in`、循环背景、装饰性弹跳、Overshoot 或长距离页面滑动。
- 键盘触发的导航和高频命令立即响应，不等待动画完成。
- 动画期间不锁定输入；快速反向操作从当前屏幕状态继续。
- Reduced Motion 使用短淡化或静态切换，取消 Sidebar 宽度弹簧、位移和材质形变；拖动仍保持直接响应。
- Hover 只在精确指针设备上出现；Touch 不产生粘滞 Hover。

## Overview

### Structure

概览按以下稳定顺序呈现：

1. 紧凑总体结论：状态图标、短标题、一句说明，以及零或一个上下文主操作。
2. 三个独立状态行：1Password、登录行为、凭据与平台权限。
3. Last Result：时间语义与可读结果，不展示原始状态码。
4. 次级工具：刷新状态；只有存在相关问题时显示具体修复入口。

不显示健康分数、百分比、趋势图或仪表盘指标。总体结论只汇总已存在的产品事实，不替代下方具体状态。

### Summary priority

优先级从高到低：

1. Settings File 不可用或损坏。
2. 未保存密码但启用路径需要密码。
3. macOS Accessibility 权限缺失或需要 Permission Recovery。
4. Startup Drift 或启动项检查失败。
5. Manual Unlock Test 正在运行或取消中。
6. Current State 表明歧义、不受支持或无法确定。
7. 其他条件就绪，但 1Password 未运行或仍处于锁定状态。
8. 全部就绪，包括 1Password 已解锁。

不得把正常的“密码未受 Credential-at-Rest Protection”提升为阻塞故障。

### Contextual primary action

| Highest-priority condition | Primary label | Existing action |
| --- | --- | --- |
| Settings File 不可用或损坏 | 检查损坏设置 | 打开“诊断与维护”恢复区域 |
| 未保存密码 | 设置密码 | 打开“自动解锁”并聚焦密码 |
| 首次 Accessibility 缺失 | 授予辅助功能权限 | 现有 First Authorization Guidance |
| Permission Recovery | 修复辅助功能权限 | 现有 Permission Recovery |
| Startup Drift | 修复登录项 | 现有 repair action |
| 启动项检查失败 | 查看登录项详情 | 打开“诊断与维护”的启动项区域 |
| Manual Unlock Test 正在运行 | 取消解锁 | 现有 cancel action |
| Manual Unlock Test 正在取消 | 无 | 保留原位置进度；不提供重复取消 |
| Current State 不受支持 | 查看识别详情 | 打开“诊断与维护”的诊断区域 |
| Current State 歧义或无法确定 | 无 | 使用固定的次级刷新命令重新检查 |
| 1Password 未运行或已锁定 | 手动解锁测试 | 现有 Manual Unlock Test |
| 全部就绪 | 手动解锁测试 | 现有 Manual Unlock Test |

“无”是明确结果：没有安全、可执行的下一步时不虚构主按钮。标签不得退化为“修复”“继续”或“了解更多”。刷新状态是固定次级图标命令，不与主操作竞争。

主操作所有权作用于整个窗口，任一时刻为零或一个：

- Clean 时按上表选择 Overview 上下文主操作。
- Dirty 时，固定操作区的“保存并应用”独占主样式；Overview 上下文操作降为次级，依赖已保存设置的操作禁用并就近说明原因。
- Saving 或取消中不产生新的主操作，只显示原位置进度和适用的次级取消状态。
- macOS Sheet 或 WinUI `ContentDialog` 打开时由它临时拥有主操作，背景窗口命令不可用。

## First Configuration

首次运行不使用向导或欢迎页。侧边栏始终可见，窄宽度按 Adaptive Layout 收为图标侧栏；“概览”把总体结论替换为可恢复的就绪清单：

1. 设置并保存密码。
2. 在 macOS 上完成 Permission Guidance；Windows 不显示虚构权限步骤。
3. 选择 Login Unlock 和/或 Resident Startup。
4. 保存并应用。
5. 执行 Manual Unlock Test。

清单不保存独立的 onboarding 进度，也不新增“首次设置已完成”标记；每一行都从现有 Presentation Model、Settings File、权限、Settings Draft、Startup Drift 和 Last Result 即时派生：

| Row | Derived state |
| --- | --- |
| 设置并保存密码 | Settings File 中存在有效的已保存密码时就绪；否则指向“自动解锁”的密码字段 |
| 授予辅助功能权限 | 仅 macOS 显示；当前 Accessibility 已授权时就绪，否则进入对应 Permission Guidance |
| 选择登录行为 | 精确显示 Login Unlock、Resident Startup、两者或均未启用；两者均关闭是有效选择，使用中性状态而不是伪造未完成错误 |
| 保存并应用 | Settings Draft 为 Clean 且不存在 Startup Drift 时就绪；Dirty 时保存并应用，Drift 时进入现有修复操作 |
| 执行 Manual Unlock Test | 反映当前可用、运行中和本次会话的结果；它是建议验证，不是持久的完成门槛 |

用户可以离开并返回，也可以从任意可用行开始；Login Unlock 仍只能在密码已保存后启用。有效密码、macOS 所需权限以及已应用且无 Startup Drift 的设置全部就绪后，同一区域自然转为日常概览；登录行为选择和 Manual Unlock Test 继续作为非阻塞建议，不播放庆祝动画。

## Automatic Unlock

- 页面标题下直接说明本页影响 Automatic Unlock，不使用功能宣传文案。
- 密码与确认字段保持默认遮罩；显示操作使用字段内 Eye 图标按钮，并在窗口失焦或最小化时重新遮罩。
- 修改密码时显示确认字段；不把密码复制到通知、诊断、Last Result 或可访问名称。
- 清除密码是明确文字命令；结果在提交“保存并应用”前仍属于 Settings Draft。
- 持续显示中性安全说明：“已保存的密码位于本地 Settings File，当前没有 Credential-at-Rest Protection。”
- Login Unlock 使用 Switch；关闭时登录延迟控件禁用但保持数值可见。
- 登录延迟和解锁超时使用带单位的 Stepper / 数字输入，范围与默认值保持不变。
- Manual Unlock Test 位于本页次级操作区，也可从概览的就绪状态进入。

## Resident Mode

- Resident Startup 使用 Switch，并明确它不隐含 Automatic Unlock。
- Close Preference 使用平台原生 Menu / Pop-up Button，三个选项保持“每次询问、退出程序、驻留模式”。
- 使用简短状态行说明当前平台持久状态面：Windows 通知区域或 macOS 菜单栏。
- 不制作托盘或菜单栏的装饰性大预览；只展示与行为选择有关的事实。

## Save and Settings Draft Feedback

- 显式“保存并应用”合同保持不变。
- 页面内容为 Settings Draft 时，窗口保留固定高度的玻璃操作区，显示“有未保存修改”、主按钮“保存并应用”和次级按钮“放弃修改”。预留高度，出现时不得推动内容。
- Dirty 时该按钮是全窗口唯一主操作；字段无效时保持主样式但禁用，并由 Inline validation 说明原因。
- Clean 状态下操作区保持稳定但弱化或隐藏操作，不留下突兀空白。
- 字段验证就近显示，并在用户修正时立即清除；不得等到提交后只显示一个泛化 Modal。
- 保存成功使用短暂、可访问的轻量通知；启动项应用失败则保持持久错误并提供具体修复入口。

## Diagnostics and Maintenance

按风险从低到高排列：

1. 可读诊断摘要与“复制诊断”命令，复制内容必须排除密码。
2. Settings File 与 Last Result 的实际路径、打开目录和重新加载。
3. 启动项实际状态、Startup Drift 细节、修复或打开系统设置。
4. 原始计数与诊断字符串，默认折叠。
5. 重置损坏设置，位于页面末尾的独立危险区域。

重置在 macOS 使用平台原生 Sheet，在运行中的 WinUI Management Window 使用 `ContentDialog`，明确说明将清除密码和全部偏好，并使用具体破坏性按钮标签。不得用 Hold-to-delete、红色大卡片或连续确认框替代清晰说明。

## Feedback Hierarchy

| Feedback | Presentation |
| --- | --- |
| 字段无效 | 控件旁 Inline validation |
| 操作进行中 | 原位置进度与取消，不冻结窗口 |
| 操作完成 | 短暂玻璃通知，并同步 Last Result |
| 可恢复持续问题 | 概览状态行与相关页面 Inline callout |
| 不可逆或分叉决策 | macOS Sheet / WinUI `ContentDialog` |
| 原始技术信息 | “诊断与维护”渐进展开 |

Modal 仅用于重置、放弃未保存修改、Close Choice 和其他现有不可逆分支。普通探测失败、保存结果或权限状态不弹出通用 MessageBox / Alert。

## Peripheral Surfaces

### Resident menu

- 顺序保持：打开管理窗口、立即尝试解锁、最近结果、退出。
- 常用标准命令使用平台原生图标；同一组内不混用纯文字和图标按钮风格。
- Last Result 是不可点击的信息项，长文本截断时可通过管理窗口查看完整信息。
- Windows 与 macOS 使用各自平台术语和退出习惯，Direct Quit 不读取 Close Preference。

### Background Result Notification

- Login Unlock 成功继续静默。
- 后台失败和用户从 Resident Mode 触发的结果继续按现有 Background Result Notification 合同通知。
- 标题表达结果类型，正文给出可执行下一步，不显示密码、原始异常或长路径。

### Dialogs and sheets

- Close Choice、未保存修改、设置重置与权限指导使用具体按钮标签。
- macOS 使用附着到 Management Window 的 Sheet；运行中的 Windows Management Window 使用可访问的 WinUI `ContentDialog`。`TaskDialog` 只保留给 XAML 启动前的不支持系统或 bootstrap 失败。
- Popover 从触发控件出现；中心 Modal 保持中心来源。

### Unsupported platform

不支持平台提示保持启动前的原生阻塞对话框，使用独立应用图标、明确最低版本和退出结果；不初始化新 Management Window。

## Security and Responsibility

- 概览凭据状态显示“已保存，本地未受静态保护”，使用中性信息样式而不是永久黄色警告。
- “自动解锁”页提供完整明文存储说明和第三方身份说明。
- Password 不得出现在 UI Automation / Accessibility 名称、Tooltip、剪贴诊断、通知、日志或截图测试数据中。
- 材质或自绘失败不得覆盖安全说明、字段遮罩或错误文本。
- Windows 第一版不捕获桌面来生成折射材质；调研中的 Shader 项目不进入 production dependency graph。

## Accessibility

- 全功能键盘操作，焦点顺序与视觉顺序一致；Sidebar、Toolbar、Popover 和 Dialog 均可退出，不形成焦点陷阱。
- 图标按钮有可访问名称和 Tooltip；状态变化通过 UI Automation / NSAccessibility 公告，但避免重复播报轮询结果。
- 收展命令、可拖动分隔边缘、Expanded / Compact 状态和当前目的地分别暴露准确语义；拖动不是改变 Sidebar 形式的唯一方式。
- 系统高对比度下使用实色背景、明确边界和系统颜色，不依赖阴影或透明度分层。
- Reduced Transparency 使用实色层；Reduced Motion 使用淡化或即时切换。
- 系统浅色、深色、高对比度和透明度偏好在应用运行期间变化时立即重新解析令牌与材质，无需重启。
- 增大文本时允许标签和按钮换行，不截断最长单词，不让文本覆盖相邻控件。
- 错误、警告、完成和运行中状态同时使用文字与图标。

## Localization Readiness

- 本轮产品文案仍为简体中文，不增加运行时语言选择。
- 控件根据内容计算尺寸，不按中文字符数固定宽度。
- 侧边栏、按钮、状态行、通知和对话框使用较长英文字符串做布局压力测试。
- 文案键按语义命名，禁止把整句文本作为状态判断条件。

## App Icon Direction

- 表达“本地、自动、解锁”，避免与 1Password 官方钥匙孔视觉混淆。
- 使用少量实心、可分层的形状，不在源图层中烘焙系统应负责的 blur、mask、reflection 或 shadow。
- macOS 提供适合 Icon Composer 的分层源和系统外观变体；Windows 提供完整 ICO 尺寸与高对比度可辨识轮廓。
- 小尺寸下优先保持轮廓和负空间，不保留无法辨识的玻璃细节。

## Non-goals

- 改变 Core、CLI、Settings File 或 Automatic Unlock 状态机。
- 引入跨平台 UI toolkit、WebView、Win2D、WPF、Qt、Dear ImGui、第三方动画/玻璃 runtime，或为使用托管 Toolkit controls 而引入 CLR/C# UI。
- Windows 上的实时桌面折射、屏幕捕获或全局 DWM 修改。
- 像素级跨平台一致、主题选择器、完整日志浏览器或活动趋势仪表盘。
- 以独立原型替代 WinUI 3 或 AppKit 生产实现，或继续维护自绘 Windows Management Window。
- 把 unpackaged self-contained 目录伪装为单文件交付，或自行实现 Windows App SDK/XAML 的构建、激活与部署机制。

## Acceptance

### Information and behavior

- 四个目的地职责清晰，Manual Open、`gui` 与 `setup` 落点符合本规格。
- Expanded / Compact 切换、Expanded 拖动宽度、窄窗口临时 Compact 与偏好恢复符合 Navigation behavior；侧边栏交互不创建 Settings Draft。
- 每个总体状态都能追溯到具体状态行和现有产品事实。
- 任一时刻至多一个视觉主操作；允许明确无操作，存在操作时标签准确说明结果。
- 设置、保存、取消、Startup Drift、Permission Guidance、Close Choice 和损坏恢复保持既有行为合同。

### Visual and material

- macOS 26+ 使用标准 Liquid Glass 层，macOS 15 与 Windows 有完整渐进降级。
- macOS 交通灯位于全高 Sidebar 层；Windows 统一 Mica 标题栏保留原生 caption commands、Snap Layout 和窗口拖动。
- Windows 使用 WinUI 3 内建 controls、`Controls.Primitives`、`VisualState`、theme resources、系统动画、`MicaBackdrop` 和 UI Automation；不存在自绘 Management renderer、外部美化工具、全局 hook 或第三方玻璃 runtime。
- Windows native C++/WinRT UI 不加载 managed Community Toolkit controls，也不复制其源码或模板；局部适配只在系统控件确实缺少产品语义时存在。
- 正常外观使用青绿色品牌强调色，Windows 高对比度回退到系统强调色；任何状态都不复制 Apple Music 粉红色。
- 内容层在浅色、深色、忙碌背景和材质关闭时均可读，不出现玻璃叠玻璃。
- 页面使用紧凑标题、分组设置行和专用凭据区；不存在 GDI 时代的高饱和系统选中块、无边界大按钮、重复窗口标题或无信息 Hero 留白。
- 无重叠、裁切、动态内容导致的布局跳动或无法辨识的小尺寸图标。

### Responsive and accessibility

- 验证 `640 x 480` 到宽屏尺寸、100%-200% DPI、增大文本、多显示器和工作区变化。
- Expanded 与 Compact Sidebar 具有相同功能、顺序、Tooltip 与可访问名称；按钮切换、分隔边缘拖动和强制 Compact 恢复均通过键盘与辅助技术检查。
- 键盘、UI Automation / VoiceOver、高对比度、Reduced Motion 和 Reduced Transparency 路径全部可用。
- 简体中文与长英文压力文本均不遮挡、溢出或把按钮压到不可点击。

### Motion and performance

- 键盘导航即时；Pointer 动效符合时长、来源和可中断规则。
- Sidebar 动画可在任意中间宽度反向，Divider 拖动与指针 `1:1` 跟随且不产生自动收起或惯性。
- 常规 UI 动效只改变 transform、opacity 或平台合成器友好属性。
- 材质不可用、节能或图形设备异常时功能不受影响，并使用实色 fallback。
- 窗口缩放、滚动、状态刷新和 Manual Unlock Test 期间保持响应，不锁定输入。

### Windows build and deployment

- Windows app 从锁定版本的 NuGet restore 后，以官方 MSBuild `.vcxproj` 在 x64 Debug 与 Release 构建；CMake 仍完成共享 Core/测试，且不承担 WinUI/XAML 工程生成。
- 完整 staged directory 在当前 Windows 11 25H2 主机上启动；GUI、setup、Resident 和全部 CLI/automation 路径分别验证。按 ADR-0038 不要求干净虚拟机或 Windows Sandbox，host-only 证据记录已安装前提且不声称 clean-machine independence。
- 低于 Windows 11 25H2 的版本不因版本被阻止：Management Window 每进程显示一次非阻塞 `InfoBar`，显式 headless CLI 写 `stderr`，Login Unlock 与 Resident Startup 静默；提示不改变 Last Result、操作结果或退出码。
- staged directory 包含 Windows App SDK self-contained payload、Hybrid CRT、PRI/resources、manifest 和应用资源。portable copy、完整性检查、disposable cleanup 与证据都以整个目录为原子边界；本 revision 不提供 installer lifecycle。
- 所有 headless 路径不创建 XAML/UI，继续返回稳定状态码；同一 first-party GUI-subsystem EXE 覆盖 GUI、CLI、startup 和 automation，不把“一个入口”误写成“一个文件”。

## Implementation Checkpoint

截至 2026-07-31，共享 Sidebar preference、AppKit revision source 与 Windows
Issues 11-13 已实现，Windows production build/one-EXE routing 已在 25H2 通过；
Issues 14-18 与 macOS runtime acceptance 仍未完成。legacy Win32/Direct2D
View、截图和验证记录只构成历史 Windows 基线：

- 共享 Presentation contract、ManagementSession、四个目的地、Settings Draft、Sidebar resolver、偏好隔离与行为测试继续复用；本轮不重写 Core 或 Automatic Unlock。
- AppKit source 已包含修订后的 Sidebar、宽度持久化、统一标题栏、青绿色 token 与 pane transition。先前 macOS 截图位于当前不可访问的外部路径，因此相应视觉状态保持 Pending，不能据此声明 Pass。
- 旧 Windows 结果只证明 legacy Win32 路径曾可构建和运行，不能继承为 WinUI 3、Windows App SDK、MSBuild/NuGet 或 self-contained directory 的通过证据。
- 新 Windows 实现必须替换完整 Management Window，建立 MSBuild/NuGet/self-contained delivery、同 EXE 启动分流、`ManagementSession` dispatcher bridge、WinUI XAML shell、四页 workflow、Resident/Win32 外围集成，再删除旧 `WindowState`、Direct2D renderer、layout 和自定义 HWND UIA provider。不得把旧 View 包进 XAML。
- 修订实现顺序为 [07 shared preference](issues/07-sidebar-presentation-preference.md)、[08 macOS](issues/08-macos-apple-music-inspired-window.md)，然后 [11 architecture validation](issues/11-validate-windows-app-sdk-architecture.md) → [12 MSBuild delivery](issues/12-establish-windows-msbuild-delivery.md) → [13 one-EXE routing](issues/13-route-one-executable-between-cli-and-winui.md) → [14 session bridge](issues/14-bridge-management-session-into-winui.md) → [15 XAML shell](issues/15-build-winui-xaml-shell.md) → [16 pages and dialogs](issues/16-migrate-management-pages-and-dialogs.md) → [17 resident/peripherals](issues/17-integrate-resident-mode-and-peripherals.md) → [18 cut-over](issues/18-cut-over-and-remove-legacy-windows-ui.md)，最后执行 [10 cross-platform verification](issues/10-revision-cross-platform-verification.md)。旧 [09 Direct2D](issues/09-windows-fluent-direct2d-window.md) 已被取代。
- 原有验证矩阵中的 shared/macOS 行为证据可以按其边界保留；Windows revision-specific 行全部重新从 Pending 开始。旧 Windows 截图、UIA、TSV、二进制和构建结果只能作为 historical baseline。
- 每个平台任务只验证当前原生平台与共享 Core，不为验证另一平台启动虚拟机。

最新通过、源码已实现但未验收与待验收项以
[Adaptive UI Verification Matrix](verification-matrix.md) 为准；Windows 真机的构建、修正、交互与证据记录按
[Windows UI Handoff](windows-handoff.md) 执行。源码检查或未测状态不得记为 Pass。
