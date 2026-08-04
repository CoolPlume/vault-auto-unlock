# Vault Auto Unlock 20260804 (1.0.0)

Status: prepared for publication; not yet published.

Vault Auto Unlock 1.0.0 is the first stable, Chinese-only release for Windows
x64 and Apple-silicon Macs. It is an independent third-party project, stores
the configured password as plaintext local data, and ships unsigned. Verify the
checksum and build provenance before running it.

## 简体中文发布说明

这是 Vault Auto Unlock 的首个稳定版。Windows 与 macOS 采用同一语义版本和
Publish 日期，通过本机 UI Automation/辅助功能操作官方稳定版 1Password 桌面
应用的锁定窗口。

### 主要内容

- Windows x64 当前用户安装器，包含安装、手动升级和标准卸载入口。
- macOS arm64 DMG，采用拖入 `/Applications` 的安装方式。
- Login Unlock、Resident Startup、手动解锁与原生管理窗口。
- Windows 默认创建桌面快捷方式；安装完成后默认不自动打开应用。
- 卸载时默认删除设置、明文密码、最近结果和风险确认，也可选择保留。
- 旧数据采用显式或一次性验证迁移，不扫描磁盘，也不删除迁移源。
- 每个平台一份 SPDX 2.3 SBOM、统一 SHA-256 清单和 GitHub 构建来源证明。

### 系统范围

- macOS：仅 arm64；macOS 15 Sequoia 可以继续但未经测试，macOS 26 Tahoe 是完整
  验收基线，macOS 15 以前不能运行。
- Windows：仅 x64；最低 Windows 10 22H2 build 19045，build 19045-26199 可以
  继续但未经测试，Windows 11 25H2 build 26200 及以上是完整验收基线。

### 安全与隐私

- DMG、Windows Setup、主程序和卸载器均未使用开发者身份签名；macOS 资产也未
  公证。系统可能显示 Gatekeeper、SmartScreen、Defender、Smart App Control 或
  企业策略警告。
- 保存的 1Password 账户密码是明文设置数据。首次保存或启用自动解锁前必须确认
  风险；没有确认就不能保存、启用或使用该密码。
- 1.0.0 没有遥测、分析、崩溃上报或联网更新检查，也不会自动修改系统安全设置。

### 已知限制

- 界面、安装器和卸载器仅提供简体中文。
- 除 macOS 26 Tahoe 与 Windows 11 25H2 build 26200 及以上这两个完整验收基线外，
  其他达到最低版本的系统（包括高于基线的未来版本）没有做运行兼容性测试，运行时
  会收到非阻塞的“未经测试”提示。
- Smart App Control 不提供单应用放行；如果它在进程启动前阻止文件，应用无法自行
  显示提示。
- 当前版本不提供自动更新、自动下载或原位降级。

本项目与 1Password 或 AgileBits 无隶属、认可或赞助关系。
