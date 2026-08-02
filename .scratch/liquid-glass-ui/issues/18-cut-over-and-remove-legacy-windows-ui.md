# Cut over to WinUI and remove the legacy Windows Management UI

Status: ready-for-agent

Depends on: 17

Spec: [../spec.md](../spec.md)

## Work

- 将所有 Windows GUI、setup、Resident reopen 和 peripheral activation 的默认路径
  切换到 13-17 的 WinUI application host。不存在运行时 flag、fallback 或错误路径
  会重新打开 legacy Win32 Management Window。
- 在功能与环境 gate 全部通过后删除 legacy `WindowState`、Direct2D/DirectWrite
  renderer、手工 layout/hit-testing、owner-drawn navigation、旧 HWND completion
  message、自定义 Management UIA providers 及只验证这些实现的测试/资源。不要删除
  17 明确保留的必要 Win32 seams。
- 将所有 UI-hosted exit 路径切换到 17 的 ADR-0035 bounded Application Lifecycle，
  删除 legacy blocking join、message-loop shutdown 和可能在 deadline 后进入阻塞
  worker destructor 的路径；headless commands 保留同步退出合同。
- 从 CMake、`Build.ps1`、solution、CI 和 source lists 移除旧 Windows app build
  路径；CMake 继续构建 Core/tests 和 macOS，Windows production app 只由 12 的
  MSBuild `.vcxproj`/NuGet 路径产生。
- 将 portable run-in-place 交付、复制验证、完整性检查和 disposable cleanup
  统一到完整 self-contained staging 目录，而不是只处理
  `OnePasswordAutoUnlock.exe`。正式 installer、upgrade、repair 和 uninstall
  lifecycle 留给后续独立任务。
- 重写 Windows UI verifier 和 evidence 流程以驱动 WinUI/UI Automation，核对完整
  目录、版本、launch matrix、adaptive UI、accessibility、tray/activation 与关闭。
  旧 Direct2D screenshots、TSV、UIA trees 和旧 verifier 结果只标记 Historical，
  不能计入本次验收。
- 更新用户/构建/架构文档，明确 Windows App SDK、WinUI 3、C++/WinRT、WIL、官方
  MSBuild/NuGet、unpackaged self-contained directory deployment，以及“一个第一方
  EXE 不等于单文件产物”。删除仍把 Direct2D 或 dependency-free single EXE 描述为
  当前方案的措辞。
- 执行全 launch-mode、Core/management/settings/startup/CLI、portable directory
  copy 和 UI 回归；最终 Windows 验收只在本机 Windows 11 25H2 x64
  build 26200.8973 host 上完成。仍须审计并复制完整 self-contained staging 目录；
  host-only evidence 必须记录已安装的 prerequisites，且不得描述为 clean-machine
  independence 证明。

## Acceptance

- repository search 和 binary/source audit 证明 legacy Management Window、
  `WindowState` visual path、Direct2D/DirectWrite renderer、custom HWND UIA provider
  及其专用测试不再进入 production build；必要 Win32 seams 有清晰边界和所有者。
- manual open、`gui`、`setup`、Login Unlock-only、Resident Startup、tray reopen、
  second activation、automation/CLI、close choice 和 direct quit 全部通过，且只有
  一个第一方 EXE，不产生第二套进程入口。
- source/runtime audit 证明 Close Choice Exit、Direct Quit、tray Exit、OS shutdown
  和 lifecycle-hosted Login Unlock exit 只经过 17 的幂等 bounded handshake；没有
  legacy blocking shutdown 路径，且两秒 deadline 与 `shutdown_timeout` fallback
  已由 issue 10 的当前 WinUI 证据覆盖。
- Debug/Release x64 可从 locked clean restore 构建；共享 CMake tests 与 Windows
  MSBuild tests 全通过，Windows app 的规范 CI/开发者入口不再调用旧 CMake app。
- staging、复制、启动、完整性检查和 disposable cleanup 始终管理完整
  self-contained 目录；本 revision 不声称提供 installer、upgrade、repair 或
  uninstall lifecycle。
- 在本机 Windows 11 25H2 x64 build 26200.8973 上，从复制后的完整
  self-contained staging 目录启动 WinUI GUI、运行 headless CLI、执行
  Resident/tray/reopen 和核心 Management workflow；验收记录须列出 host 上已安装
  的 prerequisites，且不得声称该结果证明 clean-machine independence。
- revision verification matrix 的 Windows 行均有本轮 WinUI 证据或明确 Pending；
  旧 Direct2D evidence 全部标记 Historical，不能静默升级为 Pass。
- Stop condition：25H2 host launch、任一 launch mode、portable directory copy、
  credential-bound workflow 或 accessibility gate 未通过时，本 issue 保持
  `ready-for-agent`，不得删除所需诊断能力或宣称迁移完成。

## Comments

- 2026-07-31: ADR-0038 supersedes the prior Windows 11 24H2 clean-VM/Windows
  Sandbox/no-preinstalled-runtime gate with host-only validation on the local
  Windows 11 25H2 x64 build 26200.8973 system. Complete self-contained staging
  directory audit/copy remains required; evidence must record installed
  prerequisites and must not claim clean-machine independence. Installer
  lifecycle remains deferred.
- 2026-07-31: The current WinUI production graph builds and stages through the
  canonical Debug and Release pipelines; each passed 11/11 non-visible CTest
  tests. Payload audit, Release PE dependency inspection, and the disposable
  Release headless production branch also passed.
  Current artifact and host details are recorded in
  [resident-lifecycle-25h2.md](../evidence/winui/windows/resident-lifecycle-25h2.md).
  The visible launch/Resident/close/accessibility matrix was not run while a
  foreground game had to retain focus. It remains explicitly Pending, so this
  issue stays `ready-for-agent` and the cut-over is not declared complete.
