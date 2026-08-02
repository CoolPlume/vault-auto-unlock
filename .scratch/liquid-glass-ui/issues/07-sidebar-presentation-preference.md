# Persist Sidebar Presentation without touching the Settings Draft

Status: ready-for-human

Spec: [../spec.md](../spec.md)

## Work

- 在共享设置模型中增加 `Sidebar Presentation Preference`，只表达用户选择的
  `Expanded` / `Compact` 形式和最后一次有效的 Expanded 宽度。宽度使用
  logical units，合法持久化范围为 `200-300`；“因窗口过窄而临时 Compact”
  只属于运行时布局状态，不进入这个模型。
- 使用平台无关的值类型与纯解析函数统一两端行为：`SidebarForm`、
  `SidebarPresentationPreference`、`SidebarPresentationState` 与
  `ResolveSidebarPresentation(preference, logicalWindowWidth)`。解析结果
  同时给出用户偏好、effective form、`forcedCompact` 和 effective Expanded
  width；`ManagementPresentation` 暴露这个状态，原生 View 不再各自发明断点
  或默认值。
- 在 Settings File 的 `[Window]` 分区使用规范键
  `SidebarForm=expanded|compact` 与
  `SidebarExpandedWidth=<logical units>`。旧文件缺少这两个键时保持向后兼容；
  无法识别的形式回退为 Expanded，非整数或越界宽度回退为“无有效宽度覆盖”，
  再由共享 resolver 按当前宽度档位选择默认值，而不能让密码、启动行为等整个
  Settings File 变为 unusable。序列化只写规范小写形式和合法宽度。
- 明确区分“可由保存并应用提交的功能设置”和“可即时保存的窗口呈现设置”。
  Settings Draft 的相等性与 dirty 判定必须忽略 Window Placement 和 Sidebar
  Presentation Preference；`Close Preference` 仍是功能设置，继续由
  “保存并应用”管理。
- 在 `ManagementPresentationModel` / `ManagementSession` 增加窄接口，用
  已保存设置为写入基底，只合并 Window Placement 与 Sidebar Presentation
  Preference。写入成功后只把这些呈现字段合并进
  `savedSettings` 与 `draftSettings`，保留 Settings Draft 中尚未保存的密码、Login Unlock、
  Resident Startup、延迟、超时和 Close Preference，以及原有
  `dirty`、`draftValid`、`DraftPhase`、Startup、运行中操作和错误状态。
  该路径不得调用会整体替换 Settings Draft 的 `settingsSaved(...)`。
- Settings File 尚不存在但可安全创建时，呈现偏好写入以当前
  `savedSettings` 的功能默认值为基底，不得把控件中的 Settings Draft 一并写入，也不
  调用启动项同步。该写入本身不能让 First Configuration 变为完成。Settings
  File 已损坏或不可安全写入时不得覆盖它；保留本次会话中的视觉状态并把不含
  敏感数据的失败结果交给原生 View。
- 明确写入时机：点击收展命令后，在目标形式确定时保存一次；Expanded
  Divider 拖动过程只更新内存和布局，在正常松手时保存一次，不按帧写盘；
  取消拖动恢复手势前宽度且不写盘。窄窗口的强制 Compact、动画中间宽度和
  页面切换都不写回用户偏好。
- 让 macOS 的 `savePlacementOnly` 与 Windows 的 `SavePlacementOnly`
  复用同一呈现偏好保存语义，避免窗口位置与 Sidebar 偏好各自绕过 Settings Draft
  保护。写入失败不得丢弃当前 Settings Draft、改变当前可见 Sidebar、触发
  “设置已保存”反馈或同步启动项。
- 在共享测试中覆盖解析、序列化、合并与失败语义；macOS View 的具体布局和
  手势由 08 号任务实现，WinUI shell 与外围交互由 15、17 号任务实现。
- 纯解析测试固定共同断点：`640-799` 强制 Compact，`800-1119` 的无覆盖
  Expanded 默认约 `216`，`>=1120` 默认约 `240`；合法用户宽度在临时 Compact
  前后保持，Divider 更新宽度不得顺带改变 form。

## Acceptance

- 旧 Settings File 可无迁移读取；两个新键在 Expanded / Compact、最小值、
  中间值和最大值下均可稳定 round-trip，序列化结果无重复键。
- 缺失、未知形式、非整数和越界宽度均得到安全默认结果，且密码、启动行为、
  Close Preference、Window Placement 与 Last Result 的既有解析合同不变。
- 存在有效 Dirty Settings Draft 时切换形式、结束拖动或保存窗口位置，只改变已保存
  文件中的窗口呈现字段；重新读取后，文件中仍是之前已保存的功能设置，内存
  中仍是用户当前 Settings Draft。
- 存在 Invalid Settings Draft 时执行同样操作，`DraftPhase::Invalid`、原生字段内容和
  字段错误保持不变；呈现偏好保存不会把 Invalid 误报为 Clean 或 Saved。
- Clean、Dirty、Invalid 三种状态下的呈现偏好写入都不调用 Startup
  Registration，不产生 `Saved` 阶段或“保存并应用”成功反馈，不改变正在进行
  的 Probe / Manual Unlock Test / Cancellation。
- Settings File 尚不存在时，只能写出不含未提交 Settings Draft 的有效默认功能设置；
  First Configuration 仍要求真实密码、权限和保存并应用条件。Settings File
  不可用或写入失败时不覆盖文件、不丢 Settings Draft、不泄露密码，当前会话仍可继续
  收展和拖动。
- 快速 `Expanded → Compact → Expanded` 最终只保存最后明确形式；Divider
  拖动在每次完整手势最多写盘一次，临时强制 Compact 从不覆盖用户的形式或
  最后 Expanded 宽度。
- 两端从相同 resolver 得到 `64 / 216 / 240` 默认几何和 `200-300` 用户范围；
  destination、entry intent、Save and Apply、关闭与 Resident reopen 均不
  改变 Sidebar Presentation Preference。
- Windows 与 macOS 现有 Settings、Presentation、CLI 和 Automatic Unlock
  回归测试通过，无新增 production dependency。

## Comments

- 2026-07-29: Added from the approved Apple Music-inspired design interview.
  Implementation has not started.
- 2026-07-29: The critical seam is
  `ManagementPresentationModel::settingsSaved(...)`: it replaces both saved
  and draft settings and can announce `Saved`, so it must not be reused for an
  independent Sidebar or Window Placement write.
- 2026-07-30: Shared settings, resolver, isolated presentation merge, and
  contract tests are implemented. The AppKit View consumes this path. Native
  runtime evidence remains with issues 08 and 10, so this ticket is now
  `ready-for-human`.
