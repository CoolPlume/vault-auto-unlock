# Verify the adaptive UI across platforms

Status: wontfix

Spec: [../spec.md](../spec.md)

Historical baseline: this ticket records pre-revision AppKit and Win32
verification only. Issue 10 supersedes the remaining cross-platform acceptance
and depends on the complete WinUI migration through issue 18.

## Work

- 建立可追溯矩阵，将规格中的 Information and behavior、Visual and material、Responsive and accessibility、Motion and performance 验收项映射到自动化测试、无障碍检查、截图或人工交互证据。
- 在 Windows 11 24H2、macOS 15 与可用的 macOS 26+ 环境验证同一 Presentation 合同和 Functional Parity，同时允许 Win32 与 AppKit 遵循各自原生交互与材质惯例。
- 覆盖 `640 x 480 @ 100%`、`800 x 560 @ 125%`、`960 x 680 @ 150%`、`1120 x 720 @ 100%`、`1440 x 900 @ 200%` 参考帧；按平台验证等价 logical size、backing scale、`100%-200%` DPI、增大文本、多显示器和工作区变化。
- 覆盖浅色、深色、Reduced Transparency、Reduced Motion、高对比度 / Increased Contrast、Transparency Effects 关闭、节能、材质不可用和图形设备异常等外观与 fallback 状态。
- 用键盘、精确指针、UI Automation 与 VoiceOver 验证侧边栏、Toolbar、Popover、Dialog、字段、保存操作区和 Resident Mode 菜单的焦点顺序、公告、Tooltip 与可退出性。
- 验证 Overview 优先级、首次配置、Draft 生命周期、保存失败、Startup Drift、Permission Guidance、Manual Unlock Test、取消、Close Choice、Direct Quit、设置损坏恢复、通知和不支持平台路径。
- 使用虚构凭据、长英文压力文本和简体中文文案执行安全与布局检查；审计构建图和二进制依赖，确认仍只使用标准库和原生平台框架。

## Acceptance

- 验收矩阵覆盖规格中的每一条顶层 Acceptance，且每项都有可重复的测试步骤、环境记录和通过证据；不存在以“未测试”视为通过的项目。
- 所有参考帧、缩放和长文本检查均无重叠、裁切、滚动区域失联、布局跳动、不可点击操作或无限拉宽表单；完整侧边栏与图标侧边栏功能和顺序一致。
- macOS 26+ Liquid Glass、macOS 15 visual-effect fallback、Windows Mica / Acrylic 和所有实面 fallback 均可读可用；任何材质失败都不遮挡密码遮罩、安全说明、焦点或错误文本。
- 仅键盘和辅助技术可完成所有核心配置、保存、测试、取消、修复与退出路径；状态不只依赖颜色、阴影、透明度或动效表达，且不会形成焦点陷阱或重复播报轮询结果。
- 动效时长、来源、可中断性和 Reduced Motion 结果符合规格；窗口缩放、滚动、刷新与 Manual Unlock Test 期间输入保持响应。
- 日志、通知、诊断复制、Accessibility / UI Automation 树、Tooltip、截图夹具和 Last Result 均不包含真实或虚构测试密码，且不存在新增 production dependency、屏幕捕获、自定义折射 Shader、全局 hook 或未公开 DWM API。
- 现有 Windows 与 macOS 构建、自动化测试、CLI 状态码以及 Settings File / Automatic Unlock 行为回归全部通过；平台差异只属于原生呈现，不构成功能缺口。

## Comments

- 2026-07-29: Added
  [Adaptive UI Verification Matrix](../verification-matrix.md), which separates
  Pass, Source, and Pending instead of treating source inspection as runtime
  evidence. It records the macOS build/tests and retained `960 x 680` and
  `640 x 480` evidence.
- 2026-07-29: Platform execution is intentionally scoped: macOS tasks validate
  macOS/shared Core only; Windows tasks validate Windows/shared Core only. The
  Windows continuation is fully specified in
  [Windows UI Handoff](../windows-handoff.md). The misleading file named
  `macos-960-dark-overview.png` remained visually light and is explicitly not
  accepted as dark-mode evidence.
- 2026-07-29 Windows run: recorded Windows 11 build 26200, MSVC/SDK, 225%
  scaling, clean Debug/Release builds and tests, an independent `Build.ps1`
  result, five retained logical frames in light and forced-solid modes, UIA
  navigation/sensitive-name exports, runtime entry smoke, and a PE
  dependency/resource audit in the
  [verification matrix](../verification-matrix.md).
- 2026-07-29 boundary: the Windows subset is `Partial Pass`. Exact requested
  scale values, dark and system fallback modes, high contrast, energy saving,
  multi-display/work-area and enlarged/long-text stress, complete
  keyboard/menu/dialog/announcement/notification workflows, and a real
  unlock/cancel run remain Pending. macOS pending rows are unchanged. Remaining
  acceptance needs human-controlled environment changes and credential-bound
  interaction, so status is `ready-for-human`.
- 2026-07-30: Superseded by issue 10. Retained results remain historical input,
  but no pending row in this ticket can qualify the Apple Music-inspired macOS
  revision or the WinUI 3 Windows revision.
