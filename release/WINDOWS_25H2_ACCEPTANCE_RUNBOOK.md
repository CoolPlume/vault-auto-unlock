# Windows 11 25H2 验收运行手册

本手册用于在 Windows 11 25H2 x64（build `26200` 或更高）上验证当前
Windows 重定向修复和 Windows 发布生命周期。它不会创建 GitHub 仓库、Tag、
Draft 或 Stable Release，也不会修改 Windows 安全策略。

当前候选的 Publish Date 为 `20260804`。本手册先执行本地诊断和
验收准备，不是 Stable 发布授权。实际 Draft 产物准备好后，必须用同一套步骤
重新执行精确 Draft 验收。

## 0. 安全边界

- 推荐使用 Windows Sandbox、虚拟机快照或专用测试账户；不要在含真实密码的
  工作环境中运行。
- 不要读取、复制或删除仓库根目录的 `settings.ini`、`last-status.txt`，也不
  要把它们放进 staging 或证据目录。
- 仅使用应用界面创建一次性的测试设置；不要使用真实 1Password 密码。密码、
  设置文件内容、原始诊断、用户名、机器名和本机路径不得进入证据。
- 测试期间允许窗口抢占前台；先关闭游戏、编辑器和其他会被打断的工作。
- 不要关闭 Smart App Control、Defender 或企业策略。普通 SmartScreen 警告只
  能在核对来源和 SHA-256 后使用界面提供的继续选项；Smart App Control 或企业
  App Control 阻止时停止并记录，不要寻找单应用绕过。
- 安装器是当前用户安装器，固定目录为
  `%LOCALAPPDATA%\Programs\VaultAutoUnlock\`，没有“为所有用户安装”选项。
  不应出现管理员 UAC 请求；如果出现，停止并记录。

## 1. 准备主机和变量

要求：Windows 11 25H2 x64 build `26200+`、Windows PowerShell 5.1、Python、
Visual Studio 17/18 的 C++ 工具、Windows App SDK C++ 支持、NuGet、Windows 11
SDK `10.0.26100.0`、CMake/Ninja，以及 Inno Setup 6/7。`Build.ps1` 会检查
Visual Studio 和 SDK 组件；缺少组件时不要用其他版本替代。

在 PowerShell 中设置本次运行的变量。将第一行改为 Windows 上仓库的实际路径；
不要把个人路径写进最终证据。

```powershell
$repo = (Resolve-Path 'C:\path\to\1Password-AutoUnlock-CPP').Path
$runId = 'windows-25h2-' + (Get-Date -Format 'yyyyMMdd-HHmmss')
$devRoot = Join-Path $env:LOCALAPPDATA 'VaultAutoUnlockDev'
$staging = Join-Path $devRoot "staging\$runId"
$releaseOut = Join-Path $devRoot "release\$runId"
$evidence = Join-Path $devRoot "evidence\$runId"
$activationEvidence = Join-Path $evidence 'resident-activation'
$fullResidentEvidence = Join-Path $evidence 'resident-all'
$powershell = Join-Path $PSHOME 'powershell.exe'

New-Item -ItemType Directory -Force -Path `
  $releaseOut, $evidence, $activationEvidence, $fullResidentEvidence | Out-Null
Set-Location $repo
```

确认主机版本。以下检查必须通过；不要在 Windows 10 或 Windows 11 24H2 上把
结果写成 Windows 11 25H2 `Pass`。

```powershell
$windowsRelease = Get-ItemProperty `
  'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion'
[pscustomobject]@{
  Product = $windowsRelease.ProductName
  DisplayVersion = $windowsRelease.DisplayVersion
  Build = [int]$windowsRelease.CurrentBuild
  UBR = [int]$windowsRelease.UBR
}
if ($windowsRelease.DisplayVersion -ne '25H2' -or
    [int]$windowsRelease.CurrentBuild -lt 26200) {
  throw 'This runbook requires Windows 11 25H2 build 26200 or later.'
}
```

确认没有残留的被测进程和已安装副本。不要为了清理而递归删除其他目录。

```powershell
if (Get-Process -Name VaultAutoUnlock -ErrorAction SilentlyContinue) {
  throw 'Close every existing VaultAutoUnlock process before starting.'
}
$installedRoot = Join-Path $env:LOCALAPPDATA 'Programs\VaultAutoUnlock'
if (Test-Path -LiteralPath $installedRoot) {
  throw "Use a clean VM/profile or finish the prior run first: $installedRoot"
}
```

## 2. 本地 Release 构建

这一步验证当前源代码和依赖，尚不是官方 Draft 证据。`Build.ps1` 会执行锁定
NuGet restore、Release MSBuild、共享 CTest、Windows 合同检查、完整 payload
staging、unsigned 检查和 Windows release audit。

```powershell
& $powershell -NoLogo -NoProfile -NonInteractive `
  -ExecutionPolicy Bypass `
  -File (Join-Path $repo 'Build.ps1') `
  -Configuration Release `
  -StagingPath $staging `
  -ReleaseTrustEvidencePath (Join-Path $evidence 'release-trust-audit.json')
if ($LASTEXITCODE -ne 0) {
  throw "Build.ps1 failed with exit code $LASTEXITCODE."
}
```

检查 staging 和签名状态：

```powershell
$exe = Join-Path $staging 'VaultAutoUnlock.exe'
$payloadManifest = Join-Path $staging 'payload-manifest.json'
foreach ($required in @($exe, $payloadManifest)) {
  if (-not (Test-Path -LiteralPath $required -PathType Leaf)) {
    throw "Missing build output: $required"
  }
}
Get-AuthenticodeSignature -LiteralPath $exe |
  Format-List Status, StatusMessage, SignerCertificate
Get-FileHash -LiteralPath $exe -Algorithm SHA256
Get-FileHash -LiteralPath $payloadManifest -Algorithm SHA256
```

`VaultAutoUnlock.exe` 的签名状态必须为 `NotSigned`。如果 staging 中出现
`settings.ini`、`last-status.txt` 或 `plaintext-risk-acknowledged`，立即停止；
不要手工修补 staging 后继续。

## 3. 先验证重定向修复

先执行不涉及安装器的启动路由 smoke。它会复制完整 staging 到由脚本创建的临时
目录，并在结束时清理该目录。

```powershell
& $powershell -NoLogo -NoProfile -NonInteractive `
  -ExecutionPolicy Bypass `
  -File (Join-Path $repo 'tests\windows_launch_routing_smoke.ps1') `
  -StagingPath $staging `
  -ObservationMilliseconds 1200
if ($LASTEXITCODE -ne 0) {
  throw "Launch-routing smoke failed with exit code $LASTEXITCODE."
}
```

然后运行专门覆盖 Resident Startup 和第二实例重定向的最小场景。该脚本会把
一次性 `settings.ini` 写入临时运行副本，不会写入 staging 或仓库。

```powershell
& $powershell -NoLogo -NoProfile -NonInteractive `
  -ExecutionPolicy Bypass `
  -File (Join-Path $repo 'tests\windows_resident_lifecycle_smoke.ps1') `
  -StagingPath $staging `
  -Scenario ResidentActivation `
  -AllowFocusChange `
  -EvidenceDirectory $activationEvidence
if ($LASTEXITCODE -ne 0) {
  throw "Resident activation smoke failed with exit code $LASTEXITCODE."
}
```

最小场景的结果文件是：

- `$activationEvidence\windows-resident-lifecycle-smoke.txt`
- `$activationEvidence\windows-resident-lifecycle-smoke.tsv`

应直接观察到：Resident Startup 创建隐藏 WinUI host 和通知区图标；第二次启动
`gui` 的进程在超时内退出 `0`；原进程重新显示 Management Window；长期 UI 进程
只有一个；临时目录和所有测试进程均被清理。

最小场景通过后，再运行完整 Resident 生命周期：

```powershell
& $powershell -NoLogo -NoProfile -NonInteractive `
  -ExecutionPolicy Bypass `
  -File (Join-Path $repo 'tests\windows_resident_lifecycle_smoke.ps1') `
  -StagingPath $staging `
  -Scenario All `
  -AllowFocusChange `
  -EvidenceDirectory $fullResidentEvidence
if ($LASTEXITCODE -ne 0) {
  throw "Full Resident lifecycle smoke failed with exit code $LASTEXITCODE."
}
```

完整场景还覆盖 Resident Surface reopen、通知激活、Direct Quit、两秒关闭边界
和通知图标清理。Explorer 重启和操作系统关机不在这个脚本的声称范围内，结果中
标记为 `NOT_RUN` 是正常的，不能自行改成已测试。

如果第二实例再次超时：

1. 保留 `windows-resident-lifecycle-smoke.txt/.tsv` 的原始副本，但不要提交原始
   文件；其中可能含有本机路径或进程号。
2. 记录错误文本、Windows 版本、被测 EXE SHA-256 和 payload manifest SHA-256，
   不记录密码、设置内容或完整本机路径。
3. 不编辑或覆盖历史
   `release/evidence/windows-resident-lifecycle-20260731.md`；当前门禁继续为
   `Fail`。

## 4. 构建并核对 unsigned Setup

构建安装器时复用刚才的 Release staging，避免把未审计的其他目录打包。安装器
脚本会再次检查版本、payload、安装器合同和 unsigned 状态。

```powershell
$metadata = Get-Content -Raw -Encoding UTF8 `
  (Join-Path $repo 'release\release.json') | ConvertFrom-Json

& $powershell -NoLogo -NoProfile -NonInteractive `
  -ExecutionPolicy Bypass `
  -File (Join-Path $repo 'packaging\windows\build_installer.ps1') `
  -StagingPath $staging `
  -OutputPath $releaseOut `
  -ExpectedPublishDate ([string]$metadata.publishDate) `
  -SkipApplicationBuild
if ($LASTEXITCODE -ne 0) {
  throw "build_installer.ps1 failed with exit code $LASTEXITCODE."
}

$setupName = 'VaultAutoUnlock-Windows-x64-{0}-v{1}-Setup.exe' -f `
  $metadata.publishDate, $metadata.semanticVersion
$setup = Join-Path $releaseOut $setupName
if (-not (Test-Path -LiteralPath $setup -PathType Leaf)) {
  throw "Installer was not produced: $setupName"
}
Get-AuthenticodeSignature -LiteralPath $setup |
  Format-List Status, StatusMessage, SignerCertificate
Get-FileHash -LiteralPath $setup -Algorithm SHA256
```

安装器签名状态必须为 `NotSigned`。发布文件名、版本和日期必须来自
`release/release.json`；不要手工重命名文件来满足检查。

## 5. 安全软件边界

在执行 Setup 前先记录 SHA-256。然后按实际系统行为处理：

- 普通 SmartScreen/信誉警告若提供“更多信息/仍要运行”，只在核对 SHA-256 和
  GitHub 来源后由用户手动选择；不要修改全局安全选项。
- Defender 误报只记录 Windows Security > Protection history 的结果。只有系统
  自己提供明确的 Allow 操作时才可由用户决定是否使用；不要编写自动放行脚本。
- Smart App Control 若直接阻止，Setup 可能无法显示应用内提示。不要关闭它，也
  不要寻找单应用例外；记录为策略阻止并停止安装验收。
- 企业 App Control/WDAC 阻止时交给管理员处理，不改变策略。

无论哪一种安全软件允许或阻止，都不应被描述为“已签名”“可信发布者”或“所有
杀毒软件均放行”。

## 6. Fresh install 验收

在确认没有现有安装后，直接启动 unsigned Setup。不要使用管理员身份运行。

```powershell
$installerProcess = Start-Process -FilePath $setup -Wait -PassThru
if ($installerProcess.ExitCode -ne 0) {
  throw "Setup exited with code $($installerProcess.ExitCode)."
}
```

安装界面逐项记录：

- 安装目录固定为 `%LOCALAPPDATA%\Programs\VaultAutoUnlock\`，没有目录选择器和
  “为所有用户安装”。
- 不出现 UAC 提权请求。
- 开始菜单快捷方式始终创建。
- “创建桌面快捷方式”默认勾选；保持默认并完成安装。
- 完成页“打开 Vault Auto Unlock”默认不勾选；保持默认并完成安装，确认应用没有
  被自动打开。
- 安装不会隐式启用 Login Unlock 或 Resident Startup。
- Windows Installed apps 中存在 Vault Auto Unlock 卸载项。
- 安装目录包含完整 self-contained payload，并且没有测试数据文件。

安装完成后，使用已安装目录运行一次启动路由 smoke：

```powershell
$installedRoot = Join-Path $env:LOCALAPPDATA 'Programs\VaultAutoUnlock'
& $powershell -NoLogo -NoProfile -NonInteractive `
  -ExecutionPolicy Bypass `
  -File (Join-Path $repo 'tests\windows_launch_routing_smoke.ps1') `
  -StagingPath $installedRoot `
  -ObservationMilliseconds 1200
```

不要在 smoke 的 source staging 目录中留下 `settings.ini` 或 `last-status.txt`。
脚本生成的临时副本会自动清理。

## 7. Management Window 和真实 1Password 场景

使用一次性测试账户/测试 vault，所有密码只留在测试机上。每个场景记录
`Pass`/`Fail` 和非敏感观察，不复制设置文件或密码。

| 场景 | 预期 |
| --- | --- |
| 1Password 未运行 | Automatic Unlock 只发起一次受界定的 1Password Window Request；结果可解释，不循环拉起。 |
| 1Password 锁定 | 使用一次性测试密码执行 Manual Unlock Test/Automatic Unlock，成功后不把密码出现在 Last Result、通知、日志或 UI Automation 文本中。 |
| 1Password 已解锁 | 不重复提交密码，Current State 为 Unlocked。 |
| 手动打开 `gui` | 打开 Overview，不执行 Automatic Unlock。 |
| `setup` | 进入 Automatic Unlock，并将焦点放到密码输入。 |
| Login Unlock | 登录行为只执行一次 Automatic Unlock；仅 Login Unlock 时不创建可见 Management Window 或 Resident Surface。 |
| Resident Startup | 进入隐藏 Resident host，通知区图标出现；之后可从 Resident Surface 打开 Management Window。 |
| Close Choice | 退出和继续 Resident 两个分支都可取消/确认，状态不丢失。 |
| Direct Quit | 从 Resident Surface 退出，进程和图标在规定边界内消失。 |
| 第二次 `gui` | 复用原进程，第二进程在重定向完成后退出 `0`。 |

完成真实场景后关闭应用，确保没有 `VaultAutoUnlock` 进程残留，再继续升级和
卸载。真实 1Password 交互不能由本手册中的自动 smoke 代替。

## 8. 手动升级和降级拒绝

此项需要一个**低于当前候选 Semantic Version 的受控旧版 Setup**。不能用更新的
内部构建作为“旧版”，也不能把当前安装器改名冒充旧版。若没有合适旧版，记录为
`Pending`，不要跳过。

1. 安装旧版 Setup，确认其版本低于候选版本。
2. 用测试 UI 创建设置和一次测试 Last Result，关闭应用；只记录数据文件存在、
   大小和 SHA-256，不记录内容。
3. 运行当前候选 Setup，确认正常关闭旧进程并升级到新版本。
4. 确认设置、已保存测试数据和启动偏好按合同保留；完成页默认不打开应用。
5. 从 Windows Installed apps 或安装目录确认版本为候选版本。
6. 再次运行旧版 Setup，确认出现“当前已安装版本较新，不支持原位降级”的说明，
   程序文件和设置没有被改写。

## 9. Legacy Portable Settings Import

在独立于安装目录的临时目录创建一份仅含测试数据的旧版 portable
`settings.ini`。不要使用仓库根目录文件，也不要让应用扫描目录。

1. 打开 Management Window 的首次配置/设置区域，选择“选择并导入 settings.ini”。
2. 在文件选择器中只选定该临时文件。
3. 确认设置导入成功，源文件仍在原位置，源文件没有被删除或持续同步。
4. 确认 Last Result 没有从源文件导入；检查设置后再 Save and Apply。
5. 用非敏感的存在性、文件大小和 SHA-256 记录结果，不记录文件内容。

## 10. 卸载两个数据分支

卸载前先关闭应用，并确认没有后台进程。两个分支都要在独立快照或一次性
安装上执行。

### 默认删除

1. 在已安装目录生成测试 Settings File、测试 Last Result 和风险确认标记。
2. 运行 `%LOCALAPPDATA%\Programs\VaultAutoUnlock\unins000.exe`。
3. 保持卸载对话框中“删除已知应用数据”默认勾选，继续卸载。
4. 确认进程、程序文件、开始菜单/桌面快捷方式、启动注册和 Installed apps
   记录均消失。
5. 确认 `settings.ini`、`last-status.txt` 和
   `plaintext-risk-acknowledged` 均已删除；没有留下可执行文件。

### 保留数据

1. 重新安装候选 Setup，生成新的测试数据并关闭应用。
2. 运行同一个 `unins000.exe`，清除“删除已知应用数据”复选框后继续。
3. 确认程序文件、快捷方式、启动注册和 Installed apps 记录被移除。
4. 确认已知数据记录仍保留，但不应有任何 EXE/DLL 程序文件残留；未知文件不应
   被递归删除。

卸载器默认勾选删除数据；保留分支必须通过明确取消勾选选择。卸载器不会删除
   macOS TCC 或其他平台数据，本节只适用于 Windows。

## 11. 结果记录和脱敏

脚本生成的原始结果只保存在 Windows 测试机的 `$evidence` 目录。提交到仓库前：

- 删除或替换 `SourceStaging`、用户目录、主机名、PID、窗口句柄和原始命令输出；
- 保留 Windows 版本/build、测试场景、时间（UTC）、官方/本地 artifact 身份和
  SHA-256；
- 不写入密码、Settings File 内容、完整路径、个人身份或安全软件内部诊断；
- 本地构建的成功只能记为 `Source`/本地诊断，不能创建
  `release/evidence/<gate-id>-<publish-date>.md` 的 `Status: Pass` 记录；
- 只有下载的官方 GitHub Draft Setup、对应 source commit、workflow run、五项
  exact asset hash/provenance 和本机验收全部匹配时，才按
  [`pass-gate-evidence.md`](templates/pass-gate-evidence.md) 创建正式 Pass Evidence Record；
- 历史失败记录
  [`windows-resident-lifecycle-20260731.md`](evidence/windows-resident-lifecycle-20260731.md)
  永远保留，不能编辑成 Pass。

建议用下面的公共安全摘要格式反馈结果：

```text
Host: Windows 11 25H2 build 26200+ x64
Source/official artifact: <local source build | official Draft asset name>
VaultAutoUnlock.exe SHA-256: <hash>
Setup SHA-256: <hash or not built>
Build and CTest: PASS/FAIL
Windows shell contract: PASS/FAIL
Launch-routing smoke: PASS/FAIL
Second-instance redirection: PASS/FAIL
Resident lifecycle: PASS/FAIL
Fresh install: PASS/FAIL
Manual upgrade: PASS/FAIL/PENDING
Downgrade refusal: PASS/FAIL/PENDING
Legacy settings import: PASS/FAIL/PENDING
Uninstall remove-data: PASS/FAIL
Uninstall retain-data: PASS/FAIL
Security-policy observation: <allowed / SmartScreen warning / Smart App Control blocked / enterprise blocked>
Redactions applied: yes
```

也可以复制并填写
[`windows-25h2-run-result.md`](templates/windows-25h2-run-result.md)。它是本地
运行摘要模板，不是 Release Gate 的 `Pass` 记录。

## 12. 失败后的清理

优先恢复 VM/Windows Sandbox 快照。没有快照时，只清理本次明确创建的
`$staging`、`$releaseOut`、`$evidence`、`$devRoot\smoke` 子目录和已知安装目录；
不要对 `%LOCALAPPDATA%` 或仓库根目录执行广泛递归删除。若证据包含密码或设置
内容，立即销毁该证据并重置测试账户/快照。

## 13. 官方 Draft 的重新执行

本地 Release staging 和本地 Setup 只能诊断源代码，不能满足 Stable Release
门禁。公开仓库完成同一 source commit 的 Draft 构建后，必须：

1. 从 GitHub Draft 页面下载五项指定资产到仓库外的空目录，不下载自动生成的
   source ZIP/TAR 作为平台资产。
2. 用 Draft 页面显示的 `SHA256SUMS.txt` 核对 Windows Setup、macOS DMG 和两份
   SPDX SBOM；每个下载文件的 SHA-256 必须完全匹配。再单独记录
   `SHA256SUMS.txt` 自身的外部 SHA-256 和 Release Provenance/attestation；清单
   不包含自己的 digest。
3. 确认 Draft 仍是 Draft、不是 Stable；确认 Tag、source commit、workflow run
   和 GitHub artifact provenance 与 `release/VERIFICATION_MATRIX.json` 一致。
4. 用该 Draft 的 Windows Setup 重新执行第 5 至第 10 节。不要把本地
   `$releaseOut` 中的 Setup 复制或改名后当作官方资产。
5. 将本次精确 Draft 的 Setup SHA-256、主机版本、非敏感结果和公开证明链接写入
   对应的 [Pass Evidence Record](templates/pass-gate-evidence.md)。Raw smoke
   文件仍须先脱敏，且验证记录要在干净提交中与矩阵一起保存。
6. 只有正式门禁脚本在包含五项精确 Draft 资产的目录上报告可发布，且上海时区
   Publish Date 与 Release Metadata 一致时，才进入 Stable Publish 的最终确认；
   本手册本身不提供发布命令。

## 14. 在 Windows 端让 Codex 继续

### 当前交接状态

截至 2026-08-02，Windows 工作尚未完成：

- 修复后的 Windows 11 25H2 Release 构建、launch-routing smoke、
  `ResidentActivation` 和完整 Resident lifecycle 还没有从 Windows 测试机回传结果；
- unsigned Setup 的安装、升级、降级拒绝、Legacy Portable Settings Import 和
  两个卸载分支还没有验收；
- 尚无官方 GitHub Draft 及其五项精确资产，因此本轮在 Windows 上最多只能得到
  本地源码诊断结果；
- `windows-11-25h2-x64-lifecycle` 门禁继续为 `Fail`，历史失败证据必须保留。

在 Windows 11 25H2 x64 上等待同步完成，用 Codex 打开同一个仓库根目录，
新建任务并粘贴下面的整段提示词：

```text
Continue the Vault Auto Unlock Windows release validation from this repository.

Read AGENTS.md, CONTEXT.md, docs/agents/domain.md, the relevant release ADRs,
release/WINDOWS_25H2_ACCEPTANCE_RUNBOOK.md, release/READINESS.md,
release/VERIFICATION_MATRIX.json, and
.scratch/github-release-packaging/issues/11-accept-windows-release-lifecycle.md.

Do not read, copy, delete, or modify the repository-root settings.ini or
last-status.txt. Do not create or modify GitHub repositories, tags, Drafts,
Releases, workflow runs, or remote security settings. Do not change the candidate
Publish Date after the canonical tag or Draft exists; a date change requires the
documented abandonment and rebuild flow.

Run sections 1-3 of the Windows 11 25H2 acceptance runbook first: build Release,
run the launch-routing smoke, then run ResidentActivation and the full Resident
lifecycle smokes. If a source defect remains, diagnose it, make only the scoped
local fix needed, rerun the affected checks, and keep the historical failure
evidence unchanged.

If sections 1-3 pass, continue sections 4-10 for the unsigned Setup and its
install, real-product, upgrade, downgrade-refusal, explicit legacy import, and
both uninstall branches. Use only disposable test data. Never ask Codex to read
or type a password; pause and ask the user to perform any credential entry or
interactive security decision. Do not disable or bypass Smart App Control,
Defender, SmartScreen, enterprise policy, or UAC.

Copy release/templates/windows-25h2-run-result.md to a new public-safe local
result under release/evidence/ and fill the copy. Use a name beginning with
windows-25h2-local-source- followed by the UTC run date. Do not include
passwords, Settings File contents, usernames, hostnames, personal or local
paths, PIDs, handles, or raw diagnostics. Run the repository's applicable
Python and PowerShell contract tests after any source change.

Keep the release matrix Windows row at Fail for a local source run. It may move
to Pass only after all section 13 requirements have passed against the exact
downloaded official Draft Setup and complete five-asset identity. Finish by
reporting the commands run, public-safe results, files changed, and every
remaining release blocker.
```

执行中如果出现 Setup UI、SmartScreen 或真实 1Password 输入，由用户完成屏幕上的
人工操作后，在同一个 Codex 任务中回复“继续”。Windows Codex 完成后，先审查新的
脱敏结果文件；不应仅因本地测试通过就修改 Release Gate。
