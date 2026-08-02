# Build the native WinUI 3 XAML shell

Status: ready-for-agent

Depends on: 14

Spec: [../spec.md](../spec.md)

## Work

- 用 C++/WinRT XAML 和 code-behind 建立 Management Window shell，使用 WinUI 3
  内建 `NavigationView`、layout panels、scrolling、commands、focus 和 system
  resources。不得把旧 Win32/Direct2D Management Window 嵌入 XAML，也不得新写
  canvas renderer 或 owner-drawn 控件。
- 将四个固定目的地、Sidebar form/width 和 entry intent 接入共享 presentation
  合同。`NavigationView` 与内建 primitives/VisualState 负责 compact、expanded、
  selected state 和 responsive transition；若规格中的可调宽度超出控件原生能力，
  只用受支持的 XAML primitives 与 input APIs 组合，不复制完整控件实现。
- 使用 Windows App SDK 的 `SystemBackdrop`/Mica 能力和 system theme resources；
  Transparency Effects 关闭、高对比度、节能或 backdrop 不可用时自动使用可读实色
  表面。颜色、透明度和动效都不是状态的唯一表达。
- 使用 WinUI title-bar/AppWindow interop 保留原生 caption buttons、拖动、双击、
  system menu、`Alt+Space`、Snap Layout、DPI 与多显示器行为。只保留获取 HWND/
  AppWindow 所需的最小 interop，不手绘 caption buttons 或依赖未公开 DWM API。
- 通过 `VisualStateManager`、系统 easing/connected animation 能力和 system settings
  实现克制、可中断的页面/Sidebar 过渡；Reduced Motion 时立即或短淡化完成，input
  不能在动画期间被锁住。本任务不引入第三方 animation engine。
- 建立 shell 级 accessibility：NavigationView 选择语义、可访问名称、Tooltip、
  focus order、keyboard navigation、focus visual、增大文本和高对比度。优先使用
  WinUI 控件自带 UI Automation provider，不为标准控件重写 UIA。
- 明确不引用 `CommunityToolkit.WinUI.Controls.Sizers`、
  `CommunityToolkit.WinUI.Controls.SettingsControls` 或其他 managed Toolkit
  assembly；当前原生 C++/WinRT 架构只使用 WinUI 内建控件、
  `Controls.Primitives`、VisualState、系统动画/辅助功能与 WIL。
- 页面内容可先使用无业务副作用的 shell placeholders；真正字段、Settings Draft 与 dialogs
  由 16 完成。placeholder 不能被误标为功能完成或写入设置。

## Acceptance

- WinUI shell 从 12 的 self-contained staging 目录启动，四个目的地可通过 pointer、
  keyboard 和 UI Automation 导航，且 entry intent 落到正确 destination。
- `640 x 480`、`800 x 560`、`960 x 680`、`1120 x 720`、`1440 x 900`
  logical frames 下，NavigationView、titlebar、page host 和固定 Settings Draft 区的预留空间
  不重叠、不裁切、不产生横向无限扩张。
- 浅色、深色、Transparency Effects off、高对比度、Reduced Motion 和 Mica
  unavailable 状态均可读可用；100%-200% DPI、增大文本和多显示器移动无空白窗口。
- 原生 caption/system menu/Snap Layout 行为在 Windows 11 24H2 保持；交互控件不
  被 title-bar drag region 覆盖。
- dependency/PE 审计不存在 managed Toolkit、CLR、C# UI assembly、第二个第一方
  EXE、Direct2D custom renderer 或未公开 composition API。
- shell 自动测试只验证结构、导航、adaptive states、theme 与 accessibility；页面
  业务仍明确处于 Pending，不能以 placeholders 通过 16。

## Comments

- 2026-07-30: Native WinUI controls are the preferred advanced implementation
  path. The managed Community Toolkit packages are not consumable directly by
  this C++/WinRT application.
