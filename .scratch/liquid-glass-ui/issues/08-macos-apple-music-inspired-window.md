# Rebuild the macOS Management Window around an Apple Music-inspired Sidebar

Status: ready-for-human

Depends on: 07

Spec: [../spec.md](../spec.md)

## Work

- 在现有 Objective-C++、programmatic AppKit 和单一原生 bundle 内重做完整
  Management Window。Apple Music 只作为窗口结构、持久 Sidebar、空间层级和
  克制精致度的参考；保留本应用青绿色品牌、工具型内容和独立身份，不复制粉红
  色、媒体卡片或 Apple Music 品牌资产。
- 保持 `platform/macos/management_window_macos.h` 的
  `RunManagementApplication(...)`、`ShowBackgroundNotification(...)` 与
  `ManagementWindowOptions` 外部合同不变；View 继续消费
  `ManagementSession::presentation()`，不得重新实现 Overview 优先级或业务
  sequencing。
- 将当前固定宽度 Sidebar 改成持续存在的 AppKit split-view 结构：
  `Compact` 约 `64` logical units，`Expanded` 可在约 `200-300` 之间拖动。
  顶部提供具有 Tooltip、无障碍名称和当前状态的明确收展按钮；Divider
  拖动到最小值时停止，绝不自动进入 Compact，也不能把导航完全隐藏。
- 接入 07 号任务的 Sidebar Presentation Preference。点击收展立即提交明确
  形式；Divider `1:1` 跟随指针且只在手势结束时提交宽度；`640-799` 的临时
  Compact 不改写偏好，窗口重新变宽后恢复原形式和最后 Expanded 宽度。
- 使用沉浸式统一标题栏：交通灯自然位于全高 Sidebar 材质之上，隐藏重复窗口
  标题和独立标题条，同时保留系统窗口拖动、缩放、双击、全屏、Window 菜单和
  原生交通灯行为。可拖动区域不得吞掉收展按钮、导航项或 Divider 事件。
- 按批准的信息架构重组完整窗口：Overview 是一个总体结论、三个状态区、
  Last Result 和至多一个主操作；Automatic Unlock 与 Resident Mode 使用紧凑
  分组设置行；密码使用专用纵向凭据区；Diagnostics 固定在 Sidebar 底部；
  About 保留在应用菜单和关于窗口，不新增第五个目的地。
- 保留固定 Settings Draft 操作区和显式“保存并应用”。普通设置按名称、短说明和原生
  控件组织，窄宽度改为上下布局；移除 Hero 尺度标题、无信息留白、重复玻璃
  卡片和旧式高饱和选择块。任何布局调整都不得改变现有设置、权限、Startup
  Drift、Manual Unlock Test、取消、Close Choice 或 Direct Quit 结果。
- 建立 macOS 视觉令牌：系统字体、SF Symbols、系统语义色与应用图标既有的
  青绿色强调色；自动跟随浅色、深色、Increased Contrast、Reduced
  Transparency 和系统外观的运行时变化，不增加应用内主题选择器。
- macOS 26+ 通过可用性检查使用标准 AppKit control 与
  `NSGlassEffectView`；macOS 15 使用 `NSVisualEffectView`、vibrancy 和
  近实色内容层。材质只用于 Sidebar、统一标题层和必要交互层，正文、密码、
  验证和长文本始终有稳定对比度。
- 将 macOS 26 内容放入 `NSGlassEffectView` 正式提供的 content container，
  不假设直接向玻璃 view 任意叠加 subview 就能得到正确层级；使用一个集中
  material wrapper 处理 macOS 26、macOS 15 与 Reduced Transparency，避免
  page builder 各自堆叠 visual-effect view。
- 实现无弹跳、可中断的 Sidebar 收展，目标 response 约
  `280-320ms`；选择约 `160ms`，页面只做 `120-160ms` 交叉淡化。动画从当前
  屏幕宽度反向，不锁输入；Reduced Motion 取消宽度弹簧、位移和材质形变，
  Divider 仍直接跟随。
- 保持完整键盘和 `NSAccessibility` 合同：Expanded / Compact 导航顺序一致，
  Compact 项有 Tooltip 与可访问名称，收展按钮公布当前状态，Divider 暴露
  可调整语义；VoiceOver、Full Keyboard Access 和增大文本可以完成导航、
  编辑、保存、取消、权限修复和退出。
- 监听 `NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification` 等
  正式系统通知，在运行期间重新解析 Reduced Motion、Reduced Transparency
  和 Increased Contrast；相同轮询状态不得重复播报。
- 在不扩大功能范围的前提下整理
  `platform/macos/management_window_macos.mm`；允许抽出仅供 macOS View 使用
  的小型布局/令牌 helper。优先把断点、`64 / 200-300` 约束、默认宽度与内容
  bounds 放入纯布局 helper 并增加单元测试，而不是继续扩大 App Delegate；
  不得引入 SwiftUI、storyboard、nib、独立 Xcode project、跨平台 UI toolkit
  或第三方运行时。

## Acceptance

- `Manual Open` / `gui` 打开 Overview，`setup` 打开 Automatic Unlock 并聚焦
  密码；同一 Resident Mode 进程重开可保留目的地。四个目的地的名称、顺序、
  分组和功能在 Expanded / Compact 间完全一致。
- 收展按钮、Divider 拖动、最小/最大宽度、快速反向、重开窗口、重启应用、
  窄窗口强制 Compact 与恢复均符合规格和 07 号持久化合同；导航从未完全消失，
  Sidebar 操作从未创建、清空或保存 Settings Draft。
- 默认约 `960 x 680` 的 Overview 无需滚动；`640 x 480`、`800 x 560`、
  `1120 x 720` 与 `1440 x 900` 下所有页面均无重叠、裁切、不可触达操作、
  Divider 丢失、表单无限拉宽或动态状态导致的布局跳动。
- 交通灯位于全高 Sidebar 层且行为仍由系统拥有；窗口拖动、缩放、双击、
  全屏和菜单均通过。不存在重复应用标题、伪造交通灯或覆盖交互控件的拖动区。
- 浅色、深色、Reduced Transparency、Increased Contrast、Reduced Motion、
  增大文本和长英文压力文案均可读可用；状态同时由文字和图标表达，青绿色不会
  退化为荧光或覆盖文本。
- macOS 26+ 与 macOS 15 的材质路径均通过运行时检查；任一 fallback 不出现
  玻璃叠玻璃、正文透底、密码对比度不足或焦点不可见。
- 仅用键盘与 VoiceOver 可完成四目的地导航、Sidebar 收展/调整、编辑、
  保存/放弃、Manual Unlock Test、取消和 Permission Guidance，焦点顺序稳定，
  无重复公告或焦点陷阱。
- `macos-clion-debug` 和 `macos-clion-release` 构建通过，`core` 与
  `settings-macos` 以及新增的纯布局测试通过，deployment target 仍为 macOS
  15.0；`codesign --verify --deep --strict` 通过，Core、CLI、Settings File
  与 Automatic Unlock 行为无回归，也没有新增 production dependency。
- 新截图和 Accessibility 证据写入修订专用路径并明确环境；旧截图只作为
  before 状态。构建缓存中的 `.app` 不得加入“辅助功能”或注册为登录项。
- 没有真实 macOS 15 环境时，fallback 只能标为 `Source` / `Pending` 并留给
  10 号任务；不得用 deployment target 或源码检查冒充运行时 Pass。

## Comments

- 2026-07-29: Added from the approved Apple Music-inspired design interview.
  Implementation has not started.
- 2026-07-29: The current fixed `_sidebarWidthConstraint`,
  `updateAdaptiveLayout`, page builders, `ensureWindow`, menu/About flow and
  `savePlacementOnly` are the main AppKit seams. Preserve the existing
  permission and close-flow behavior while replacing the shell.
- 2026-07-29 stop condition: if 07 does not provide a Settings-Draft-safe preference
  save API, do not make the AppKit View write the Settings File directly or
  fall back to `saveAndApply(...)`.
- 2026-07-30: The AppKit source now contains the pane command, draggable and
  persisted Expanded width, forced Compact recovery, unified titlebar, teal
  tokens, and interruptible pane transition. Runtime visual, accessibility,
  appearance, and OS-version acceptance remains with issue 10, so this ticket
  is `ready-for-human`.
- 2026-07-30: Fixed a runtime layout regression where `NSSplitView` kept the
  first arranged pane at zero width even though the active Sidebar width
  constraint still held the correct `64` or `216` target. Sidebar sizing now
  uses the split view divider-position API, with an AppKit regression test for
  `64`, `216`, `240`, and a user-selected width. The installed Release passed
  the original Accessibility-tree repro at `794` points, restored Expanded at
  `960` points, and preserved all four destinations through an animated
  Compact/Expanded round trip. Broader runtime acceptance remains with issue
  10.
- 2026-07-30: Fixed the remaining Sidebar transition regression. Sending
  `setPosition:ofDividerAtIndex:` to an AppKit animator proxy did not animate or
  apply the divider change because that selector is not an animatable
  KVC-backed property. A dedicated critically damped Sidebar animator now
  drives the divider position directly, preserves live width and velocity when
  rapidly reversed, and keeps Reduced Motion and Divider tracking immediate.
  The AppKit regression test now samples an intermediate width, final width,
  and rapid reversal. Fresh Debug and Release builds passed all `6/6` tests,
  strict code-sign verification, and the macOS `15.0` deployment-target check.
  Runtime visual and accessibility acceptance remains with issue 10.
