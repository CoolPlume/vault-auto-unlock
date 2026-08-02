# Redesign the native macOS Management Window

Status: wontfix

Spec: [../spec.md](../spec.md)

Historical scope: this ticket records the pre-revision AppKit baseline. Issue
08 owns the current macOS revision and issue 10 owns its runtime acceptance.

## Work

- 使用 Objective-C++ 与 programmatic AppKit 在现有 CMake 构建中实现 Management Window，消费共享 Presentation 合同；不增加 SwiftUI、storyboard、nib、独立 Xcode project 或第三方 UI runtime。
- 使用标准 split view、sidebar、toolbar、sheet、popover 与原生 control 实现四个目的地、Overview、首次配置就绪清单、Automatic Unlock、Resident Mode、Diagnostics and Maintenance 和保存操作区。
- 在 macOS 26 及以上通过可用性检查采用 AppKit 原生 Liquid Glass 与 `NSGlassEffectView`；在 macOS 15 保持同一信息架构，使用 `NSVisualEffectView`、vibrancy、系统色和近似层级渐进降级。
- 建立与规格一致的连续响应式布局：完整侧边栏在窄窗口收为可访问图标侧栏，内容在最小约 `640 x 480` logical units 时改为单列并让标签、操作和长文案自然换行。
- 使用系统字体、SF Symbols、语义色和 AppKit 状态，保持稳定内容层与结构/交互玻璃层的职责；不在每个内容分区叠加 visual effect view，也不自绘覆盖标准 Liquid Glass control。
- 实现完整键盘、VoiceOver / NSAccessibility、焦点与公告语义，并响应 Increased Contrast、Reduced Transparency、Reduced Motion、增大文本和系统浅色/深色外观。
- 保留现有 Permission Guidance、Accessibility Authorization History、窗口恢复、Settings File、保存、取消与 Manual Unlock Test 行为；窗口失焦或最小化时重新遮罩密码。

## Acceptance

- macOS 15 与 macOS 26+ 上四个目的地、进入落点、Overview 主操作、首次配置、Draft 操作区和诊断风险顺序均与规格及线框一致，并保持 Functional Parity。
- macOS 26+ 由标准 AppKit 组件提供 Liquid Glass；macOS 15 使用原生 visual-effect fallback，两个版本都不出现玻璃叠玻璃、不可读正文或依赖背景巧合的对比度。
- `640 x 480`、`800 x 560`、`960 x 680`、`1120 x 720` 与 `1440 x 900` logical-unit 参考窗口在可用 backing scale、增大文本和长英文压力文案下无重叠、裁切或无法触达的操作。
- 完整侧边栏和图标侧栏具有相同目的地、顺序、Tooltip、可访问名称和焦点顺序；仅使用键盘与 VoiceOver 可完成导航、编辑、保存、放弃、Manual Unlock Test、取消与权限修复入口。
- Reduced Transparency 使用可读实面，Reduced Motion 取消位移、弹簧与材质形变，Increased Contrast 和浅色/深色模式下状态均同时由文字和图标表达。
- macOS deployment target 仍为 15.0，应用继续由现有 CMake 构建为原生 bundle，且未新增 production dependency 或改变 Core、CLI 与 Automatic Unlock 行为。

## Comments

- 2026-07-29: Implemented the programmatic AppKit redesign with adaptive
  sidebar/icon rail, four destinations, page scrolling, shared Overview action,
  First Configuration, fixed Draft area, field validation, sheets, SF Symbols,
  `NSGlassEffectView` availability use, and `NSVisualEffectView` fallback.
- 2026-07-29: macOS Debug build plus `core` and `settings-macos` tests pass.
  Retained evidence covers `960 x 680` Overview and `640 x 480` Automatic
  Unlock; the compact destination was also invoked through its AX name. Dark,
  Reduced Transparency, Increased Contrast, and the remaining reference frames
  are still Pending in [the verification matrix](../verification-matrix.md).
- 2026-07-30: Superseded by issues 08 and 10. The implementation notes remain
  historical input, but no new work should be claimed from this ticket.
