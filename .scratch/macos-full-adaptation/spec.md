# macOS Full Adaptation

## Goal

为 macOS 提供与 Windows **Functional Parity** 的完整原生版本：共享同一 Application Core 和 Presentation Model，提供简体中文 **Management Window**、菜单栏 **Resident Mode**、独立的 **Login Unlock** 与 **Resident Startup**、命令模式、设置迁移以及可验证的本机应用交付。

## Scope

### Application shape

- 使用现有 CMake 工程构建一个 arm64 `.app`，最低支持 macOS 15。
- Bundle ID 固定为 `com.ziruo.onepasswordautounlock`。
- Finder 无参数启动执行 **Manual Open**，只显示 Management Window。
- `gui`、`setup` 和 `tray` 使用 AppKit 生命周期并唤醒已有应用实例。
- `probe`、`test` 和 `autounlock` 保持无界面命令模式与稳定退出码。
- `startup` 仅供 Login Item 启动流程使用。
- 不安装第二个 CLI 二进制或 shell `PATH` 链接。

### Native shell

- 使用 Objective-C++ 编写纯代码 AppKit View，不使用 SwiftUI、Storyboard、Nib 或独立 Xcode 工程。
- Management Window 可见时应用采用正常 Dock 激活策略。
- 进入 Resident Mode 后隐藏窗口和 Dock 图标，只保留菜单栏状态项。
- 从菜单栏或再次打开应用时恢复正常 Dock、菜单、窗口和激活行为。
- UI 首版只提供简体中文，但所有用户可见文案集中管理，为未来英文版本保留结构。

### Management Window

- 信息结构、功能、默认值和行为与 Windows Management Window 对齐，但采用原生 AppKit 控件和交互。
- 显示 **Current State**、**Last Result**、启动项实际状态和可展开的诊断详情。
- 提供密码输入、确认、显示、清除以及保存并应用。
- 密码默认掩码；窗口失焦、最小化或进入 Resident Mode 时恢复掩码。
- 提供 Login Unlock、Resident Startup、登录延迟、解锁超时和 Close Preference。
- 提供刷新状态、**Manual Unlock Test**、取消、修复登录项、打开设置目录和重置损坏设置。
- 后台探测与解锁不得阻塞 UI；窗口销毁会取消未完成任务并忽略迟到结果。

### Close behavior

- 红色关闭按钮与 `⌘W` 遵循 **Close Preference**，默认每次显示 **Close Choice**。
- Close Choice 可选择退出或进入 Resident Mode，并可记住选择。
- 存在未保存修改时先选择保存、放弃或取消。
- `⌘Q`、应用菜单“退出”和菜单栏状态项“退出”执行 **Direct Quit**，不读取 Close Preference。

### Permissions and notifications

- 本节的权限恢复规则只适用于 macOS Accessibility；通知权限和 Login Item 批准保持独立状态与引导。
- 程序每次实际观察到 Accessibility 授权有效时，都持久记录 **Accessibility Authorization History**，不以用户是否点击过授权按钮为依据。
- Accessibility Authorization History 独立于 Settings File，不随“重置设置”、应用升级或覆盖安装清除；只有删除应用数据才恢复为从未成功授权。
- 从未观察到成功授权时，Management Window 提供 **First Authorization Guidance**；用户明确点击后可调用 macOS 正常的首次授权请求并打开“辅助功能”设置。
- 曾观察到成功授权但当前未授权时，不论原因是旧代码身份、旧条目失效还是用户手动关闭，都统一进入 **Permission Recovery**。
- Permission Recovery 不调用首次授权弹窗，也不调用 `tccutil` 或其他命令修改授权记录；界面指引用户在“系统设置 → 隐私与安全性 → 辅助功能”中：
  1. 若列表中存在旧的 `OnePasswordAutoUnlock` 条目，先删除；
  2. 点击“+”，重新添加 `/Applications/OnePasswordAutoUnlock.app`。
- Permission Recovery 的按钮使用“修复辅助功能权限并打开系统设置…”，只打开设置页面。Management Window 重新获得焦点时自动复查授权，同时保留手动刷新，恢复后无需重启应用。
- Login Unlock 和其他后台操作检测到缺少 Accessibility 权限时，不弹窗、不打开系统设置，写入 `permission_required`。若通知已获授权，Permission Recovery 可发送失败通知并引导用户打开 Management Window；后台不主动请求通知权限。
- Accessibility Authorization History 写入失败时保留诊断，但当前系统授权仍是是否允许探测和 Automatic Unlock 的依据，不因历史记录失败而阻断解锁。
- Login Unlock 成功静默，失败发送 **Background Result Notification**。
- 从菜单栏发起的解锁无论成功或失败都通知；Management Window 内操作只更新窗口状态。
- 通知权限被拒绝时，Last Result 和界面状态仍完整可用。

### Settings and bootstrap

- macOS Settings File 位于：
  `~/Library/Application Support/OnePasswordAutoUnlock/settings.ini`。
- Last Result 位于同目录的 `last-status.txt`。
- 当前阶段密码继续以明文 UTF-8 保存，Settings File 权限保持 `0600`。
- **Credential-at-Rest Protection** 暂缓，但密码不得进入 Last Result、诊断、通知或日志。
- **Settings Bootstrap** 只在目标 Settings File 不存在时运行：
  1. 静默尝试仓库根目录 `settings.ini`；
  2. 若不存在，再尝试 Legacy Password File；
  3. 完整校验后才写入目标；
  4. 不修改或删除源文件；
  5. 目标创建后永不再次读取旧源。
- Bootstrap 只导入数据，不自动修改 Login Item。存在 **Startup Drift** 时由用户点击“保存并应用”或“修复登录项”。

### Startup behavior

- 使用 `SMAppService.mainApp` 注册主应用，不使用 LaunchAgent、helper、daemon 或特权进程。
- Login Unlock 与 Resident Startup 独立：
  - 都关闭：不注册 Login Item；
  - 仅 Login Unlock：静默解锁一次后退出；
  - 仅 Resident Startup：进入 Resident Mode，不解锁；
  - 两者开启：先尝试解锁，再进入 Resident Mode。
- 需要用户批准时显示实际状态并提供打开“登录项”设置的入口。
- 登录启动不显示 Management Window 或 Dock 图标。

### Automatic Unlock

- 仅处理 **Trusted 1Password Application**：
  - Bundle ID `com.1password.1password`；
  - Team ID `2BUA8C4S2C`。
- 仅向一个重新验证过的 **Supported Lock Window** 提交密码。
- 账号登录、首次设置、更新、Quick Access、浏览器授权、多个密码框或未知上下文均拒绝提交。
- 未发现目标时最多执行一次 **1Password Window Request**，自动启动或显示 1Password，并尽量不抢占或在结束后归还焦点。
- 唯一 Supported Lock Window 的密码框短暂禁用时，经连续确认后只允许一次严格限定的恢复动作；禁用期间绝不写入密码。
- 成功、失败、超时与取消都执行 **Unlock Attempt Cleanup**，保证 Window Request 获取的焦点被归还。
- 提交前重新验证进程身份、窗口上下文与目标唯一性。
- 保留取消、超时、轮询、确认解锁和操作互斥语义。

### Local delivery and future distribution

- 本机正式安装路径固定为：
  `/Applications/OnePasswordAutoUnlock.app`。
- 构建缓存中的 `.app` 不注册 Accessibility 或 Login Item。
- 首版使用 ad-hoc 签名；只有签名校验、`SMAppService` 注册和启动实测成功才算完成。
- ad-hoc 身份被拒绝时改用适当签名身份，不回退其他启动架构。
- 未来发行预留 Universal 2、Developer ID、Hardened Runtime、公证和直接分发。
- 不以 Mac App Store 为目标，不启用 App Sandbox。

## Non-goals

- 本轮不实现 Developer ID、公证、DMG/PKG、自动更新或公开发布。
- 本轮不支持 Intel 构建、Beta/Nightly/改签版 1Password 或 macOS 14 及更早版本。
- 本轮不实现英文 UI、自定义品牌视觉、完整日志浏览器或钥匙串存储。
- 不使用 LaunchAgent、额外登录 helper、daemon、特权服务或独立 Swift/Xcode 工程。
- 不自动注销当前用户来测试登录流程。

## Error handling

- 设置读取、迁移和保存失败不得覆盖任何原文件。
- UI 与命令模式把同一 typed Core outcomes 映射到一致的 Last Result 和退出码。
- Accessibility、通知与 Login Item 权限不足必须可诊断，但登录启动不得反复弹窗。
- 无法证明目标身份或窗口上下文时必须拒绝提交。
- 所有线程与系统回调都在对象销毁前取消、收拢或失效。

## Acceptance

- AppleClang Debug 与 Release 构建成功，Core 测试通过且无新增编译警告。
- `.app` 的 Bundle ID、最低系统版本、arm64 架构和签名均可验证。
- 安装后的 app 位于固定路径，Manual Open 只打开一个 Management Window。
- 简体中文窗口支持设置保存、密码遮罩、状态刷新、异步解锁、取消和关闭语义。
- Settings Bootstrap 从当前仓库 `settings.ini` 成功迁移一次，之后不再读取源文件。
- 菜单栏 Resident Mode、Dock 激活策略和单实例重开行为可运行。
- First Authorization Guidance 与 Permission Recovery 能依据 Accessibility Authorization History 稳定区分，且普通设置重置、升级和覆盖安装不会丢失历史。
- Permission Recovery 不请求首次授权，可明确引导“若存在则删除旧条目，再添加固定安装路径”；从系统设置返回后无需重启即可恢复正常状态。
- 后台缺少 Accessibility 权限时不弹窗或打开设置，已有通知权限时可通知，历史写入失败不阻断当前解锁。
- 对本机官方 1Password 8.12.28 完成锁定、已解锁、未运行、歧义和真实 Manual Unlock 验证。
- `SMAppService` 能检查、注册、取消注册并呈现需要批准状态。
- `probe`、`test`、`autounlock` 与无效命令返回稳定退出码。
- 实际注销后的四态行为作为唯一保留给用户执行的最终验收步骤。
