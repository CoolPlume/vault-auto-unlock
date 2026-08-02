# Privacy

Vault Auto Unlock is designed to operate locally on the user's computer.

## Current release

The current release does not include telemetry, analytics, advertising, crash
reporting, or an online update check. The application and its installers do not
send the saved password, settings, diagnostic state, or usage data to the
project maintainers or another service.

The application interacts locally with the installed 1Password desktop app by
using macOS Accessibility or Windows UI Automation. Opening a system Settings
page, a local data folder, or a help link happens only after an explicit user
action. A help link is handed to the system browser.

The 1Password desktop app is separate software and may use the network under
its own privacy policy.

## Local data

The saved 1Password account password is stored as plaintext. It is **not**
protected by macOS Keychain, Windows DPAPI, or Windows Credential Manager.
Anyone who can read the Settings File can read the password.

- macOS: `~/Library/Application Support/VaultAutoUnlock/`
- Windows: beside `VaultAutoUnlock.exe` in the current-user installation
  directory

The application does not include local data in logs, release evidence, SBOMs,
or crash reports. See the application diagnostics page for the exact active
path and the controls that clear local data.

## Future update checks

The architecture reserves an update-checking boundary, but the current release
does not enable it. Before a future release makes update requests, this policy
will describe the requested endpoint, data sent, frequency, user control, and
failure behavior. An update check will not silently download or execute an
installer.

---

## 简体中文摘要

当前版本不含遥测、广告、崩溃上报或联网更新检查，不会将密码、设置或
诊断数据发送给项目维护者。保存的 1Password 账户密码以明文存在本机设置
文件中，没有 Keychain、DPAPI 或 Credential Manager 保护。未来启用更新检查前，
必须先更新本隐私说明；更新检查不会静默下载或执行安装器。
