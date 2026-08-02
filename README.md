# Vault Auto Unlock

Vault Auto Unlock is an independent, open-source desktop helper for unlocking
the official 1Password desktop app on Windows and macOS. The first release is
Chinese-only, stores the configured password as plaintext local data, and ships
as unsigned binaries. Read the security notes before installing.

> Vault Auto Unlock is an unofficial third-party project. It is not affiliated
> with, endorsed by, or sponsored by 1Password or AgileBits, and it does not use
> their logo as its own product identity.

## 简体中文

Vault Auto Unlock 通过 macOS 辅助功能或 Windows UI Automation 操作官方稳定版
1Password 桌面应用的锁定窗口。首个稳定版的应用、安装器和卸载器界面仅提供简体
中文；代码已经为后续 String Catalog、`.resw` 和 Inno Setup 语言资源预留边界。

## 下载内容

每个稳定版 GitHub Release 只提供以下二进制资产：

- `VaultAutoUnlock-Windows-x64-YYYYMMDD-vX.Y.Z-Setup.exe`
- `VaultAutoUnlock-macOS-arm64-YYYYMMDD-vX.Y.Z.dmg`
- `SHA256SUMS.txt`
- Windows x64 与 macOS arm64 各一份 SPDX 2.3 SBOM

GitHub 自动生成的源代码归档仍会保留。项目不提供 portable ZIP、裸 EXE、裸
`.app`、PKG 或第三方安全绕过工具。两端版本号和 Publish 日期必须完全一致；
日期以 GitHub Release 实际点击 **Publish** 时的 Asia/Shanghai 日期为准。

当前发布准备状态见 [release/READINESS.md](release/READINESS.md)。任一必需项不是
`Pass` 时，只能保留 Draft，不能发布稳定版。

## 系统范围

| 平台 | 可以运行 | 未经测试警告 | 完整验收基线 |
| --- | --- | --- | --- |
| macOS arm64 | macOS 15 及以上 | macOS 15 Sequoia 以及高于 macOS 26 的版本 | macOS 26 Tahoe arm64 |
| Windows x64 | Windows build 19045 及以上 | build 19045-26199 以及非 Windows 11 25H2 的更高版本 | Windows 11 25H2 build 26200 及以上 |

macOS 15 以前的系统由 deployment target 拒绝运行。Windows 安装器和主程序都会
拒绝 build 19045 以前的系统；命令行模式返回退出码 `69`。警告版本只表示可以
继续，不表示项目做过兼容性验证；高于完整验收基线的版本同样会收到未测试提示。
完整验收基线之外的版本不阻止继续运行，但不构成兼容性承诺。

不支持 macOS x86_64、Windows ARM64 或 Windows x86。

## 安装 Windows 版

Windows 资产、主程序和卸载器均未签名，因此可能显示“未知发布者”，也可能被
Microsoft Defender SmartScreen、Microsoft Defender Antivirus、Smart App
Control 或企业应用控制策略分别警告或阻止。这些机制不是同一项功能。

建议按以下优先级处理：

1. 从本仓库的 GitHub Release 下载，先核对 `SHA256SUMS.txt` 和 GitHub 构建来源
   证明，再运行 Setup。
2. 如果只是 SmartScreen 声誉警告，而且窗口提供“更多信息 / 仍要运行”，确认
   哈希后再由你手动选择；程序不会代替你操作安全设置。
3. 如果 Microsoft Defender Antivirus 报告疑似误报，先核对来源、SHA-256 和
   provenance；只有“Windows 安全中心 → 病毒和威胁防护 → 保护历史记录”明确提供
   “操作 → 允许”时才考虑手动选择，并向 Microsoft
   [提交误报样本](https://www.microsoft.com/en-us/wdsi/filesubmission)。不要关闭实时
   保护，也不要放行来源或哈希不一致的文件。
4. 如果 Smart App Control 明确阻止，程序在启动前就已被拦截，无法自行弹窗。
   Microsoft 当前不提供单应用放行。优先改为从同一 Git tag 自行构建，或在不受
   该策略限制的设备上使用。
5. 若设备由组织管理，请联系管理员。不要尝试绕过企业策略。

关闭 Smart App Control、关闭 Defender 或使用第三方“白名单/绕过”工具都属于
降低整机防护的方式，本项目不推荐，也不提供自动操作。Microsoft 的说明见
[Smart App Control FAQ](https://support.microsoft.com/en-us/windows/security/threat-malware-protection/smart-app-control-frequently-asked-questions)。

安装器只做当前用户安装，不请求管理员权限：

- 安装目录：`%LOCALAPPDATA%\Programs\VaultAutoUnlock\`
- 创建开始菜单快捷方式
- “创建桌面快捷方式”默认勾选
- “打开 Vault Auto Unlock”默认不勾选
- 不固定到任务栏，不在安装时自动启用登录解锁或驻留启动

升级时手动下载并运行更高版本 Setup。升级会正常关闭现有进程并保留设置；如果
检测到已经安装了更高语义版本，Setup 会拒绝原位降级。需要降级时，先卸载并
选择删除数据，再安装旧版。

卸载入口位于“设置 → 应用 → 已安装的应用”。“删除设置、明文密码、最近结果和
风险确认”默认勾选，可以取消以保留数据；无论是否保留数据，卸载都会清除登录解锁、
驻留启动开关和系统注册，重装后不会静默恢复。卸载器只删除已知文件，不递归删除
未知内容。

## 安装 macOS 版

macOS 资产是未使用 Developer ID 签名、也未公证的 DMG。DMG 内的应用仍使用
ad-hoc 签名和 Hardened Runtime，但这不能建立开发者身份或替代 Apple 公证。

打开方式按以下优先级排列：

1. 首先从 GitHub Release 下载并校验 SHA-256。挂载 DMG，把
   `Vault Auto Unlock.app` 拖到 `/Applications`，尝试打开一次；随后进入
   “系统设置 → 隐私与安全性 → 安全性”，选择“仍要打开”。这是 Apple 提供的
   单应用例外流程，详见 [Apple 官方说明](https://support.apple.com/guide/mac-help/open-an-app-by-overriding-security-settings-mh40617/mac)。
2. 如果上述按钮没有出现，校验哈希后可以只移除这一个已下载 DMG 的 quarantine
   属性，再重新挂载并拖入应用。把命令中的路径替换为实际、完整的 DMG 路径：

   ```sh
   xattr -d com.apple.quarantine "/完整路径/VaultAutoUnlock-macOS-arm64-YYYYMMDD-vX.Y.Z.dmg"
   ```

3. 仍不愿对未签名二进制建立例外时，从同一个精确 Git tag 在本机自行构建。

直接移除已安装 `.app` 的 quarantine、递归运行 `xattr`、全局关闭 Gatekeeper 或
使用第三方绕过工具都会扩大影响范围；这里只说明这些方式存在，不提供可复制的
高风险命令。

首次使用需要在“系统设置 → 隐私与安全性 → 辅助功能”中允许
`/Applications/Vault Auto Unlock.app`。从旧的 OnePasswordAutoUnlock 身份迁移
后，由于 Bundle ID 和安装路径已改变，必须重新授权；旧条目需要用户手动清理。

升级时把较新的 `.app` 明确替换到 `/Applications`，应用数据位于 bundle 外并会
保留。文档不支持用旧 `.app` 覆盖新版本。应用内“诊断与维护 → 准备卸载”会先
关闭启动项和驻留状态，默认删除已知数据，然后退出并打开“应用程序”目录；用户
再把应用移到废纸篓，并在辅助功能列表中手动移除旧条目。

## 明文密码风险

保存的 1Password 账户密码是明文本地数据，没有使用 macOS Keychain、Windows
DPAPI 或 Credential Manager。任何能读取设置文件的用户或程序都能读取密码。

- macOS：`~/Library/Application Support/VaultAutoUnlock/settings.ini`
- Windows：安装目录中的 `settings.ini`

在第一次保存密码或启用 Login Unlock 前，应用必须显示阻塞式风险确认；没有确认
就不能保存、启用或执行手动/登录/驻留解锁。诊断、日志、SBOM 和发布证据不得包含
密码。完整说明见 [PRIVACY.md](PRIVACY.md) 和 [SECURITY.md](SECURITY.md)。

## 旧版数据迁移

macOS 只在新目录尚无数据时验证并复制旧 `OnePasswordAutoUnlock` 数据，不删除旧
目录。Windows 不扫描磁盘；用户必须明确选择旧 portable 版 `settings.ini`，应用
验证后导入密码、偏好和窗口状态，不导入旧的 `last-status.txt`，也不删除源文件。
迁移后的已有密码仍需重新确认明文存储风险才能使用。

设置文件包含格式版本。旧版程序遇到未来格式时必须保持原文件逐字节不变并拒绝
覆写；项目不支持原位降级，也不会为明文密码自动创建备份。

## 网络与更新

当前稳定版不包含遥测、分析、广告、崩溃上报或联网更新检查。只有用户主动打开帮助页
或系统设置页时才调用系统链接。代码中仅保留 disabled update provider 接口；未来
版本如启用，只允许检测稳定版并打开用户选择的 GitHub Release 页面，不得静默下载
或执行安装器，且必须先更新隐私说明。

## 校验下载

macOS：

```sh
shasum -a 256 VaultAutoUnlock-macOS-arm64-YYYYMMDD-vX.Y.Z.dmg
```

Windows PowerShell：

```powershell
Get-FileHash .\VaultAutoUnlock-Windows-x64-YYYYMMDD-vX.Y.Z-Setup.exe -Algorithm SHA256
```

把输出与同一 Release 的 `SHA256SUMS.txt` 比较。发布工作流还会生成 GitHub artifact
attestation；验证方法见 [GitHub 官方文档](https://docs.github.com/en/actions/how-tos/secure-your-work/use-artifact-attestations/use-artifact-attestations)。

## 从源码构建

仓库使用 C++23 共享 Domain/Application/Management 层、macOS SwiftUI/AppKit 前端和
Windows WinUI 3 前端。平台构建入口见：

- [docs/macos-local-release.md](docs/macos-local-release.md)
- [docs/windows-build.md](docs/windows-build.md)
- [release/README.md](release/README.md)

GitHub Actions 是正式 Release 二进制的唯一构建方。本地构建只用于开发和验证，
不能冒充 GitHub Release 资产。Windows 行为必须在真实 Windows 环境验收，macOS
证据不能替代 Windows Pass。

## 参与和许可证

普通问题与改进可以提交 Issue 或 Pull Request；安全问题请按
[SECURITY.md](SECURITY.md) 使用 GitHub Private Vulnerability Reporting。
贡献规则见 [CONTRIBUTING.md](CONTRIBUTING.md)。项目采用 [MIT License](LICENSE)。
