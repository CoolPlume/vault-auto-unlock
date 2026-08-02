# Verify the Apple Music-inspired revision across platforms

Status: ready-for-human

Depends on: 07, 08, 18

Spec: [../spec.md](../spec.md)

## Work

- 只在 07、08 与 18 完成后执行本任务。以
  [Adaptive UI Verification Matrix](../verification-matrix.md) 顶部的
  revision-reset rows 为新验收起点；旧 AppKit / Win32 截图、旧 Sidebar
  几何和旧 GDI 外观只能作为 before 证据，不能证明新合同。
- 先运行共享 Settings / Presentation 回归，证明 Sidebar Presentation
  Preference 的默认、容错、round-trip、缺失文件、写入失败、Clean / Dirty /
  Invalid Settings Draft 合并和“无 Saved 反馈”合同；再分别在原生 macOS 与 Windows
  环境验证各自 View。
- macOS 证据放在 `evidence/revision/macos/`，记录 OS、Mac 型号、backing
  scale、外观和 Accessibility 设置；Windows 证据放在
  `evidence/winui/windows/`，记录 edition/build、GPU、MSVC / SDK、DPI、
  外观与 fallback。文件名包含 logical frame、scale、appearance、destination
  和 state。
- 两端覆盖 `640 x 480`、`800 x 560`、`960 x 680`、`1120 x 720`、
  `1440 x 900` logical frames；Windows 额外覆盖 100%、125%、150%、175%、
  200% DPI，macOS 覆盖可用 backing scale。检查增大文本、长英文、简体中文、
  多显示器、工作区改变和显示器移除后的窗口恢复。
- 对 Expanded / Compact 命令、Expanded 最小/最大拖动、快速反向、重开、
  重启、无效存储值、窄窗口强制 Compact 与恢复逐项收集 pointer、keyboard
  和 AX / UIA 证据；证明 Compact 仍有四个目的地，Divider 不会自动收起，
  每个手势只写入一次且 Settings Draft 不受影响。
- macOS 检查交通灯、拖动、全屏、Window 菜单、macOS 26+ Glass 和 macOS 15
  fallback；Windows 检查 WinUI 3 / Windows App SDK、原生 caption commands、
  系统菜单、Snap Layout、Mica、XAML resource、adaptive states 和实色 fallback。
- 覆盖浅色、深色、Reduced Motion、Reduced Transparency / Transparency
  Effects 关闭、Increased Contrast / Windows 高对比度、节能和材质不可用。
  动效证据包含 Sidebar 快速反向、Divider 直接跟随、选择/page crossfade 和
  Reduced Motion 结果。
- 使用 VoiceOver 与 UI Automation 验证名称、角色、状态、焦点顺序、Tooltip、
  Toggle / Invoke / RangeValue、状态公告、对话框和无焦点陷阱；同时用键盘
  完成导航、编辑、保存/放弃、Manual Unlock Test、取消、修复、Close Choice
  和 Direct Quit。
- 覆盖 Settings File 损坏、Startup Drift、Permission Guidance、保存失败、
  Manual Unlock Test、取消和 Resident reopen。真实解锁只在用户控制的环境
  执行；截图、日志、文件名、AX / UIA 树、通知、Last Result 和 issue comments
  一律不得出现密码。
- 在 Windows 覆盖 ADR-0035 bounded shutdown：Close Choice Exit、Direct Quit、
  tray Exit 和 lifecycle-hosted Login Unlock exit 确认后立即移除 window/tray 并
  拒绝 reopen；idle 与 in-flight Probe/Unlock 在两秒加 scheduling margin 内结束；
  non-cooperative fixture 只记录 `shutdown_timeout` 并非阻塞退出。
- 更新验证矩阵每一行的 `Pass` / `Partial Pass` / `Source` / `Pending` 和
  证据链接。任一平台未实际运行的结果保持 Pending；源码存在、构建成功或另一
  平台通过都不能替代目标平台运行时证据。
- 本任务只更新验证脚本、证据、矩阵和 issue comments/status，不在验收阶段顺手
  修改生产实现。发现缺陷时记录可重复步骤并退回实际 owner：shared preference
  使用 07，macOS 使用 08，Windows 按 build/entry/session/shell/workflow/peripheral/
  cut-over 分别使用 11-18；修复后重新执行相关 gate。

## Acceptance

- 规格四个 Acceptance 分组中的每一条都有可重复步骤、环境记录、期望结果和
  对应证据；所有 revision-reset rows 都被明确判为 Pass、Partial Pass 或
  Pending，不存在“未测试即通过”。
- 07 的自动化测试和两端现有回归全部通过；CLI 状态码、Settings File、
  Startup Registration、Automatic Unlock、Close Flow 与敏感信息过滤无行为
  回归。
- 两端的四目的地、Sidebar 形式/宽度、偏好恢复、统一标题栏、青绿色令牌、
  分组内容、专用凭据区、主操作所有权和固定 Settings Draft 区达到 Functional Parity，
  同时保留各自原生窗口与控件惯例。
- 全部参考帧、缩放、外观、增大文本和长文案证据无重叠、裁切、scroll bleed、
  布局跳动、不可点击操作、丢失导航、不可读材质或无限拉宽表单。
- 仅键盘和辅助技术可以完成核心工作流；状态不只依赖颜色/材质/动效，Reduced
  Motion 与实色 fallback 完整可用，密码未进入任何证据或可访问表面。
- Windows process/deadline 证据证明所有 UI-hosted exit 使用同一幂等、非阻塞
  shutdown handshake，确认后 surfaces 立即消失且 reopen 被拒绝；两秒 deadline、
  sanitized `shutdown_timeout` fallback 和 headless 同步退出合同均通过。
- macOS 产物仍是现有原生 bundle；Windows 产物是一个第一方 EXE 加 Windows
  App SDK、WinUI 3、C++/WinRT、Hybrid CRT 和资源组成的 unpackaged、
  self-contained 完整目录。二进制和源码审计不存在第二个第一方 EXE、CLR、
  managed Toolkit、屏幕捕获、折射 Shader、全局 hook、DLL 注入或未公开 DWM API。
- 最终矩阵清楚分开“共享行为通过”“macOS 通过”“Windows 通过”和仍需用户
  执行的真实权限/凭据步骤；只有两端实际证据完备后才可宣称整项完成。
- 07、08、18 的 Comments 与 triage status 和实际证据一致；Partial Pass
  明确列出剩余项，不能把 `Source` 或 `Pending` 静默升级为 Pass。

## Comments

- 2026-07-29: Added from the approved Apple Music-inspired design interview.
  This issue remains `ready-for-human` because final acceptance requires
  controlled macOS and Windows appearance/accessibility changes plus
  credential-bound runtime interaction.
- 2026-07-30: Windows acceptance was reset to the WinUI 3 / Windows App SDK
  architecture. Legacy Direct2D evidence is historical and cannot satisfy this
  issue; Windows verification starts only after issue 18 completes.
