# Modernize the Windows Management Window with Fluent Direct2D

Status: wontfix

Depends on: 07

Spec: [../spec.md](../spec.md)

## Work

- 保留现有单 EXE、Win32 host、原生 HWND 输入边界和共享 Management
  Presentation 合同，重做完整 Windows Management Window；共享 Apple
  Music-inspired 信息架构，但视觉使用 Windows 11 Fluent、Mica、系统 caption
  commands 和青绿色品牌令牌，不把 Windows 仿制成 macOS。
- 保持 `platform/windows/management_window_windows.h` 的运行、启动与后台
  通知外部 seam 不变。将窗口内部至少分为可单测的纯布局计算与封装
  Direct2D / DirectWrite 资源的 renderer；`WindowState` 继续拥有 HWND
  生命周期、消息、`ManagementSession`、Task Dialog、Resident Mode、Probe、
  Unlock 和 Close Flow，renderer 不获得业务状态机所有权。
- 为视觉层建立明确的 Direct2D / DirectWrite 资源生命周期：创建工厂、文字
  格式、画刷和窗口渲染目标，按 DPI / 尺寸 / 外观重建依赖资源，处理
  `D2DERR_RECREATE_TARGET` 与安全的实色 fallback。只在动画或无效区域重绘，
  不保留永久高频计时器，不让设备丢失导致空白窗口或输入失效。
- 用 Direct2D / DirectWrite 和 Windows theme API 替换当前 Navigation、
  页面标题、分组表面、选择态与 owner-drawn GDI 外观；保留对 IME、密码输入、
  键盘、焦点和 UI Automation 有价值的原生 HWND 控件。自定义视觉不能把编辑
  框、按钮或可调 Divider 降级为不可访问的位图命中区。
- 纯布局 seam 以 logical window size、destination 和 07 的 Sidebar state
  为输入，输出标题层、Sidebar、Pane command、Divider、page host、固定 Draft
  区、阅读宽度、控件 bounds 与 scroll extent；覆盖 `799/800/1119/1120`、
  `64/216/240`、`200-300` clamp 和 page-host / Draft 不相交测试。
- 在 `CMakeLists.txt` 与独立 `Build.ps1` 中显式加入所需 inbox SDK
  libraries（至少 Direct2D 与 DirectWrite），并保持 `/MT`、GUI subsystem、
  嵌入 manifest / icon 和单一 `OnePasswordAutoUnlock.exe`。不得加入 Windows
  App SDK、WinUI 3、Win2D、WPF、Qt、WebView、Dear ImGui 或第三方运行时。
- 将 Mica 与标题栏、Sidebar 组合为统一结构层，移除重复应用标题和独立旧式
  header。最小化、最大化、关闭按钮必须由 Windows 原生非客户区拥有；保留
  拖动、双击最大化、系统菜单、`Alt+Space`、Snap Layout、DPI 和高对比度
  行为。若调整 hit testing，必须证明它不会覆盖收展按钮、导航项、Divider
  或 caption commands，且不得手绘仿制系统按钮。
- 实现持续存在的 Navigation Sidebar：Compact 约 `64`，Expanded 在约
  `200-300` logical units 之间可拖动，顶部有明确收展按钮。Divider 捕获期间
  `1:1` 跟随指针、显示正确 resize cursor、到最小值停止且不自动收起；通过
  键盘与 UI Automation 暴露可调整语义。
- Pane command 暴露 Toggle 语义；四个 Navigation command 暴露互斥选择与
  Invoke 语义；Divider 是可聚焦的可调 HWND，支持 Left / Right、Home / End
  并通过 UIA RangeValue 暴露 `200-300`。密码 Edit 保持 `IsPassword=true`，
  自动化导出不得读取 Edit Value。
- 接入 07 号持久化：点击收展保存一次明确形式，Divider 只在正常手势结束时
  保存一次宽度；`640-799` 临时 Compact 不写回偏好，窗口重新变宽后恢复。
  快速反向和写入失败都不能清空 Draft、触发保存成功、同步启动项或隐藏导航。
- 按批准结构重排四页：Overview 是一个结论、三个状态区、Last Result 与至多
  一个主操作；Automatic Unlock / Resident Mode 使用 Fluent 分组设置行；
  密码使用专用纵向凭据区；Diagnostics 固定在 Sidebar 底部；固定 Draft
  操作区继续由“保存并应用”拥有 Dirty 状态下的唯一主样式。
- 建立系统浅色/深色与品牌令牌，响应 `WM_THEMECHANGED`、
  `WM_SETTINGCHANGE`、DPI、Transparency Effects、高对比度和系统颜色变化。
  正常模式使用克制青绿色选择/焦点，不使用 Apple Music 粉红色；高对比度和
  材质不可用时完全交还系统颜色、清晰边界和实色背景。
- 实现无弹跳、可中断的 Sidebar 收展，目标 response 约
  `280-320ms`；选择约 `160ms`，页面 `120-160ms` 交叉淡化。反向操作从当前
  屏幕宽度继续，拖动无惯性；Reduced Motion、节能或设备异常时即时/短淡化，
  功能和输入持续可用。
- 仅在存在活动动画时运行计时器；处理 `WM_PAINT`、`WM_PRINTCLIENT`、
  `WM_SIZE`、`WM_DPICHANGED`、`WM_DISPLAYCHANGE`、
  `WM_DWMCOMPOSITIONCHANGED`、`WM_THEMECHANGED`、
  `WM_SETTINGCHANGE`、`WM_SYSCOLORCHANGE` 与电源变化。设备资源重建不能
  触碰 HWND 控件值、Draft 或滚动位置。
- 保留现有 page-host clipping、各页独立滚动、窗口位置恢复、密码重新遮罩、
  Task Dialog、通知区域、Close Choice、Direct Quit 和异步取消边界。视觉
  重构不得改变 Settings File、CLI 状态码、Startup Registration 或 Automatic
  Unlock。

## Acceptance

- Debug / Release 的 CMake preset 与独立 `Build.ps1` 均无新增 `/W4`
  warning；`core`、`settings-windows` 测试通过。PE / import 审计确认 x64、
  GUI subsystem、静态 runtime、嵌入资源、Direct2D / DirectWrite 和其他 inbox
  libraries，仍只有一个可分发 EXE。
- 新增纯布局测试并更新 `tests/windows_uia_probe.cpp` 与
  `scripts/verify_windows_ui.ps1`，覆盖 Pane Toggle、Divider RangeValue、
  selected destination、forced-Compact restore、titlebar bounds 与 renderer
  fallback；不得覆盖旧 baseline evidence。
- 运行时证明 Direct2D / DirectWrite 正在承担新视觉和文字层；resize、DPI
  变化、主题切换及模拟/真实设备资源重建后不空白、不泄漏、不崩溃。强制实色
  fallback 仍保留完整内容、焦点、错误和密码遮罩。
- `Manual Open` / `gui`、`setup`、Resident reopen 与四目的地符合共享合同。
  Expanded / Compact、Divider、最小/最大宽度、快速反向、窗口重开/重启及
  临时 Compact 恢复均通过，Sidebar 从未完全隐藏，偏好保存不改变功能 Draft。
- 统一标题栏在 Windows 11 24H2 上保留原生最小化、最大化、关闭、拖动、双击、
  系统菜单、`Alt+Space` 与 Snap Layout；100%-200% DPI 和多显示器切换后
  caption hit testing、Sidebar 顶部内容和工作区约束均正确。
- `640 x 480`、`800 x 560`、`960 x 680`、`1120 x 720` 与
  `1440 x 900` logical frames 下四页无重叠、裁切、scroll bleed、固定 Draft
  区穿透、不可点击操作、无限拉宽或动态布局跳动；默认 Overview 无需滚动。
- 浅色、深色、Transparency Effects 关闭、高对比度、节能、Mica 不可用、
  Direct2D 资源重建、增大文本和中英文长文案均可读可用；任何状态均不只依赖
  颜色、透明度、阴影或动画。
- 仅用键盘和 UI Automation 可完成导航、Sidebar 收展/调整、编辑、保存/放弃、
  Manual Unlock Test、取消、修复和退出；原生编辑控件保留 IME，UIA Name、
  ControlType、Invoke / Toggle / RangeValue、Selected 与焦点顺序准确，密码
  不进入可访问名称。
- 新证据写入修订专用路径并记录 Windows build、GPU、SDK、DPI、外观与命令；
  旧 225% 截图只作为 before 状态。没有屏幕捕获、折射 Shader、全局 DWM
  hook、DLL 注入、未公开 composition API 或外部美化工具。

## Comments

- 2026-07-29: Added from the approved Apple Music-inspired design interview.
  Implementation has not started.
- 2026-07-29: Primary source seams are `WindowState`,
  `ApplyWindowMaterial`, `DrawNavigation`, `CreateControls`, `Layout`,
  `UpdatePagePresentation`, `CaptureWindowPlacement` and
  `SavePlacementOnly` in
  `platform/windows/management_window_windows.cpp`. Preserve the existing
  clipped page host and native control semantics.
- 2026-07-29 stop condition: establish native caption / Snap Layout / system
  menu / non-client UIA behavior before completing the custom frame. If public
  DWM APIs cannot preserve them, stop that path; do not draw replacement
  caption buttons or use undocumented composition APIs.
- 2026-07-30 superseded: the approved Windows architecture now uses native
  WinUI 3, Windows App SDK and C++/WinRT through issues 11-18. This Direct2D /
  DirectWrite plan and its evidence remain historical only and must not be used
  as active revision acceptance. Issue 18 removes the legacy implementation
  after WinUI feature parity and clean-machine gates pass.
