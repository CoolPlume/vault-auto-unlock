# Redesign the native Windows Management Window

Status: wontfix

Spec: [../spec.md](../spec.md)

Historical baseline: this ticket describes the retained pre-WinUI Windows
implementation and its partial evidence. ADR-0037 and issues 11-18 supersede
all remaining work and acceptance here; do not continue this Win32 route.

## Work

- 使用现有 Win32、Windows Common Controls 和 C++ 构建 Management Window，消费共享 Presentation 合同；不引入 Windows App SDK、Win2D、WebView、WPF、Dear ImGui 或第三方 UI 运行时。
- 实现持续可见的侧边栏与四个目的地，并完整呈现 Overview、首次配置就绪清单、Automatic Unlock、Resident Mode、Diagnostics and Maintenance 以及固定高度的保存操作区。
- 建立连续响应式布局：宽屏与常规宽度使用完整侧边栏，`640-799` logical units 使用约 `64` units 的可访问图标侧栏；内容按规格在双列、单列和标签置于控件上方之间适配。
- 使用公开 DWM API 为主窗口请求 `DWMSBT_MAINWINDOW` Mica；只在真正短暂的顶层表面使用 Desktop Acrylic，并为 Transparency Effects 关闭、高对比度、节能、材质不可用和图形设备异常提供系统色实面回退。
- 使用系统字体、语义色、原生控件和系统符号实现 Visual System；材质只承担结构层与交互层职责，正文、密码字段和长文本保持稳定近实色底面。
- 实现键盘与 UI Automation 语义、Tooltip、焦点管理、状态公告、可中断短动效以及 Reduced Motion / Reduced Transparency 行为；窗口失焦或最小化时重新遮罩密码。
- 保存并恢复窗口位置，在显示器移除、分辨率或 DPI 变化后将窗口约束回可见工作区；保持现有设置、命令和异步取消行为不变。

## Acceptance

- 四个目的地、进入落点、Overview 状态优先级、上下文主操作、Draft 操作区和诊断风险顺序均与规格及线框一致，且默认 `960 x 680` 窗口的 Overview 无需滚动。
- `640 x 480 @ 100%`、`800 x 560 @ 125%`、`960 x 680 @ 150%`、`1120 x 720 @ 100%` 与 `1440 x 900 @ 200%` 的截图和交互检查无重叠、裁切、不可点击控件或动态内容引起的布局跳动。
- `100%`、`125%`、`150%`、`175%`、`200%` DPI、增大文本、多显示器与工作区变化下，完整侧边栏和图标侧栏保留相同目的地、顺序、Tooltip、可访问名称和焦点顺序。
- Windows 11 24H2 上 Mica 正常启用；透明度关闭、高对比度、节能和强制材质失败检查均自动切换到可读实面，功能与安全说明不受影响。
- 仅键盘和 UI Automation 可完成导航、编辑、保存、放弃、Manual Unlock Test、取消和修复入口；颜色、透明度与阴影均不是状态的唯一表达。
- 构建产物仍为依赖原生系统框架的单一 Windows 可执行文件；代码中不存在屏幕捕获、自定义折射 Shader、全局 DWM hook、DLL 注入、未公开 `SetWindowCompositionAttribute` 或外部美化工具要求。

## Comments

- 2026-07-29: Source implementation now consumes the shared Presentation
  contract and includes four destinations, compact navigation, per-page scroll
  positions, fixed Draft actions, inline validation, DWM backdrop/fallback,
  Task Dialog decisions, Tooltip text, Fluent glyph navigation, readable Last
  Result copy, and password re-masking.
- 2026-07-29: No Windows VM result is accepted. A static review found a
  stop-the-line risk: scrolling controls remain sibling HWNDs of a transparent
  fixed Draft surface and may paint through the Draft boundary. Correct or
  disprove this on Windows before visual acceptance. Exact continuation steps,
  commands, states, and evidence requirements are in
  [Windows UI Handoff](../windows-handoff.md).
- 2026-07-29 Windows closure: replaced the sibling-control layout with a
  dedicated clipped page-host HWND between top-level navigation and the fixed
  Draft surface. Per-page scrolling is preserved, and the compact stacked
  numeric-field layout no longer overlaps.
- 2026-07-29 Windows evidence: clean Debug/Release builds and both CTest targets
  passed, as did the independent `Build.ps1` build. Five logical frames at the
  machine's actual 225% scale passed page-parent, Draft-boundary, scroll,
  scroll-retention, navigation UIA, light Mica, and forced-solid checks. See
  [light report](../evidence/windows/light-225-report.tsv),
  [forced-solid report](../evidence/windows/forced-solid-225-report.tsv), and
  [UIA export](../evidence/windows/uia-tree-225.tsv).
- 2026-07-29 boundary: status moves to `ready-for-human` because the exact
  100/125/150/175/200 DPI grid, dark/system fallback states, high contrast,
  energy saving, multi-display/work-area and enlarged-text stress, full
  keyboard/menu/Task Dialog/status-announcement workflow, and a real
  saved-credential unlock/cancel run remain Pending. The linked evidence is a
  `Partial Pass`, not full issue acceptance.
- 2026-07-30: Superseded by ADR-0037 and the Windows migration chain in issues
  11-18. Existing source and evidence remain a historical baseline until issue
  18 completes cutover; this ticket will not receive further implementation.
