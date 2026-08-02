# Migrate all Management pages and dialogs to WinUI

Status: ready-for-agent

Depends on: 15

Spec: [../spec.md](../spec.md)

## Work

- 在 15 的 shell 中完整实现四个目的地：Overview、Automatic Unlock、Resident
  Mode、Diagnostics and Maintenance。信息架构、状态优先级、主操作所有权和初始
  destination 必须消费共享 presentation 合同，不在 code-behind 另建业务状态机。
- Overview 呈现一个明确结论、First Configuration 或运行状态、Last Result 和至多
  一个上下文主操作；Automatic Unlock 与 Resident Mode 使用 WinUI 内建设置行、ToggleSwitch、
  ComboBox/NumberBox 等适合语义的控件；Diagnostics 保持风险从低到高的操作顺序。
- 使用原生 `PasswordBox` 和标准 edit controls 实现密码、延迟、超时等表单。密码
  永不进入可访问名称、日志、异常或截图标签；窗口失焦、最小化、关闭或敏感操作
  完成后恢复遮罩。
- 实现固定 Settings Draft action area、Clean/Dirty/Invalid presentation、inline validation、
  Save and Apply、Discard 和保存失败恢复。所有 mutation 通过
  `ManagementSession`，不能从 View 直接保存设置或同步 startup。
- 迁移 Manual Unlock Test、probe/cancel、permission guidance、repair、direct quit、
  close choice、保存失败和 destructive confirmation 等完整 workflow。优先使用
  WinUI `ContentDialog`/标准控件；只有 XAML 启动前的不支持系统或 bootstrap
  失败提示保留 Win32 TaskDialog。
- busy、cancel、error、success 和 stale completion 都从 14 的 DispatcherQueue
  adapter 驱动；页面切换、dialog close 或 window close 不能丢失 Settings Draft，也不能让
  callback 访问已销毁控件。
- 每页拥有独立 scrolling/focus restore，固定 Settings Draft surface 不被内容穿透；在窄窗、
  增大文本和长中英文案下允许合理换行/纵向滚动，按钮文字和错误文本不重叠。
- 使用内建 UI Automation provider 与少量必要 AutomationProperties，覆盖字段、
  errors、busy/progress、dialog、Toggle、Invoke 和状态公告。密码 `IsPassword` 语义
  正确，automation 不得读取其 value。

## Acceptance

- 四页的全部字段、状态、命令和 dialogs 与共享 specification/presentation 一一对应；
  不存在 placeholder、不可达旧 dialog 或需要打开 legacy Management Window 的流程。
- Clean、Dirty、Invalid Settings Draft 的编辑、验证、保存、放弃、保存失败、关闭与重开均
  保持既有 `ManagementSession` 语义；Sidebar/placement 保存不提交 Settings Draft。
- Manual Unlock Test、probe、cancel、permission guidance、repair、startup sync、
  close choice 和 direct quit 的成功/失败/取消/过期完成路径都有自动化或可重复测试。
- 仅键盘和 UI Automation 能完成导航、编辑、保存、放弃、test、cancel、repair 和
  dialogs；focus 不陷入页面或 dialog，状态变化会被适度公告，密码不暴露。
- 15 的全部参考尺寸、100%-200% DPI、浅/深/高对比度、Reduced Motion、增大文本
  和中英文长文案下没有重叠、裁切、scroll bleed、不可点击控件或动态布局跳动。
- management、settings、startup、unlock 和 CLI 回归测试通过；新增 code-behind
  不直接读写持久化文件、不包含第二套 validation 或复制 Core 行为。

## Comments

- 2026-07-30: This issue owns feature parity. Issue 15 owns only the native
  shell and must not be treated as page/workflow completion.
