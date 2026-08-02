# Windows Management Window

> **Architecture supersession (2026-07-30):** 本文保留最初 Windows Management
> Window 的行为合同与历史验收背景。其 Win32/Common Controls、单页布局和旧
> presentation 路线已由 [Adaptive Liquid Glass UI](../liquid-glass-ui/spec.md) 与
> [ADR-0037](../../docs/adr/0037-adopt-winui-3-for-windows-management.md) 取代；未来
> Windows UI 使用 WinUI 3 / Windows App SDK，且不得以本文的旧 UI 技术描述覆盖
> 新架构。
>
> Issues 01-05 are historical and `wontfix` for remaining work. Retained
> platform services and behavior flow into liquid-glass-ui issues 11-18; final
> cross-platform acceptance belongs to issue 10 there.

## Goal

为 Windows 版本加入一个以功能可用为第一目标的简体中文 **Management Window**，同时保留无控制台窗口的命令模式、**Automatic Unlock** 和 macOS 现有命令行行为。

## Scope

### Application shape

- Windows 仅交付一个 GUI 子系统 EXE。
- 无参数启动时打开 **Management Window**。
- `setup` 打开窗口并定位到密码区域。
- `autounlock`、`probe`、`test` 保持非交互命令模式，以退出码和 **Last Result** 报告结果。
- `startup` 根据设置执行 **Login Unlock**、**Resident Startup** 或两者。
- Management Window 与 Resident Mode 共用一个单实例；重复启动时恢复已有窗口。

### Management Window

- 原生 Win32/Common Controls，简体中文，单页分区。
- 窗口可缩放、支持高 DPI、垂直滚动和键盘 Tab 导航。
- 暂时使用 Windows 通用应用图标。
- 首次运行无向导；显示未配置状态并引导用户填写后“保存并应用”。
- 保存窗口尺寸和位置；显示器布局变化时确保窗口重新出现在可见区域。

### Status and actions

- 窗口可见时每 2 秒刷新 **Current State**，隐藏或最小化时暂停。
- 提供立即刷新和可展开的技术详情。
- 状态摘要区分未运行、已解锁、受支持锁屏、不支持的密码框和无法确定。
- **Manual Unlock Test** 在后台执行，不冻结窗口，支持取消。
- 手动解锁只使用已保存设置；存在未保存修改时要求先保存。
- 自动解锁成功保持静默，失败时显示 Windows 通知；托盘手动触发始终通知结果。

### Password and settings

- EXE 同目录下的明文 `settings.ini` 保存密码和偏好。
- 独立的 `last-status.txt` 保存 **Last Result**。
- 程序不修改或评估设置文件 ACL。
- 已保存密码加载到窗口，默认掩码；用户可主动显示。
- 窗口失焦或最小化时自动恢复掩码。
- 密码修改需要两次输入一致；支持清除。
- 清除密码会关闭 Login Unlock，但不关闭 Resident Startup。
- INI 损坏时不覆盖原文件；支持重新加载、打开所在目录和确认重置。

### Saved settings

- Login Unlock，默认关闭。
- Resident Startup，默认关闭。
- 登录后等待时间，默认 20 秒。
- 解锁最长等待时间，默认 90 秒，范围 10–180 秒。
- **Close Preference**：每次询问、退出、驻留托盘；默认每次询问。
- 关闭弹窗提供退出/驻留托盘以及“记住选择”。
- 关闭窗口时存在未保存修改，先提示保存、放弃或取消。

### Startup registration

- 两个登录行为共用当前用户的
  `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`
  值 `1PasswordAutoUnlock`。
- 启动命令指向当前 EXE 的绝对路径并使用 `startup` 参数。
- 设置记录目标状态，注册表记录实际状态。
- 状态不一致时显示警告和“修复启动项”；打开窗口不静默修复。
- 如果设置保存成功但启动项应用失败，保留目标设置并允许重试。
- 当前版本就地运行；复制到固定目录和正式安装程序不在本次范围。

### Resident Mode

- 托盘菜单包含打开管理窗口、立即尝试解锁、最近结果和退出。
- 双击托盘图标打开窗口。
- Login Unlock 与 Resident Startup 可独立或同时启用。

## Non-goals

- macOS GUI 或改变 macOS 命令行/`password.txt` 行为。
- 正式安装程序、自动更新。
- 自定义视觉系统、品牌图标、主题切换、多语言切换。
- 加密密码或改变 `settings.ini` ACL。
- 完整活动历史或日志浏览器。

## Error handling

- 设置文件使用临时文件和替换操作保存，避免部分写入。
- 不把密码写入状态、诊断、通知或日志。
- 后台任务异常转为明确的 Last Result 和用户可见错误。
- GUI 销毁前停止并收拢后台刷新/解锁任务。

## Acceptance

- MSVC `/W4` Debug 与 Release 构建成功且无新增警告。
- 无参数启动不显示控制台并打开单一 Management Window。
- 设置保存/重载、损坏保护、密码显示/重新掩码和清除行为通过测试。
- 两个登录开关能正确创建、校验、修复和删除同一个 Run 值。
- 托盘、关闭选择、记住偏好、状态刷新、异步解锁及取消可运行。
- 命令模式返回稳定退出码并更新 last-status.txt。
- macOS 源码路径和原有存储行为保持隔离。
