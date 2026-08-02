# Share Launch Planning and Isolate Application Lifecycle

Status: ready-for-human

Spec: [../spec.md](../spec.md)

## Work

- 建立共享 `LaunchRequest` parser 与 `LaunchPlan`。
- 保留一个第一方应用 EXE，将参数转换与 AppKit 宿主执行留在平台 Application
  Lifecycle；Windows 的同 EXE 路由、Resident lifecycle 与最终切换分别由
  liquid-glass-ui issues 13、17 和 18 负责。
- 通过 Application-owned `LastResultStore` 替换全局状态文件 helpers。

## Acceptance

- `gui`、`setup`、`tray`、`startup`、`probe`、`test` 与 `autounlock` 的语义和退出码不变。
- Login Unlock/Resident Startup 四种组合只由共享 Launch planning 决定。
- UI、CLI 和 startup 路径不直接读写 `last-status.txt`。

## Comments

- 2026-07-29: Added Application-owned `LaunchCommand` parsing and
  `StartupPlan`. Both platforms use the shared command vocabulary, and Login
  Unlock/Resident Startup combinations now use one shared planner.
- 2026-07-29: Contract tests cover all seven supported commands, invalid
  commands, and the startup behavior combinations. Windows retains its prior
  case-insensitive command handling before invoking the shared parser.
- 2026-07-29 first-batch update: Added the Application-owned
  `LastResultStore`, injected it through `ApplicationCore` and
  `ManagementSession`, and added Windows/macOS adapters that preserve the
  existing storage locations and use atomic replacement. Probe, Unlock,
  settings save, and startup repair now publish credential-free stable codes;
  Native Management Views consume Session state instead of reading status
  files directly. Interface and platform tests cover validation, result flow,
  and Windows file behavior.
- 2026-07-29 second-batch boundary: Full Application Lifecycle isolation,
  headless/composition capability injection, bounded shutdown ownership, and
  removal of the legacy `WriteStatus` compatibility entry remain pending, so
  this issue stays `ready-for-agent`.
- 2026-07-29: macOS Debug and Release builds and both core/settings tests pass
  after the shared LaunchPlan migration; Windows validation remains required.
- 2026-07-29 verification: `Build.ps1`, MSVC Debug/Release, and all three
  Windows CTest cases pass. The newly added macOS Last Result adapter test has
  not been run in the current Windows environment.
- 2026-07-30: Shared planning and macOS lifecycle work remain here. Windows
  one-EXE dispatch and Resident lifecycle are owned by liquid-glass-ui issues
  13 and 17; issue 18 owns final cut-over.
- 2026-07-30 macOS command boundary: Added the shared `LaunchRequest` parser
  for implicit versus explicit launches and switched the macOS composition
  root to it. Headless Probe and Automatic Unlock now run through an
  Application-owned `ApplicationCore`, and invalid, authorization, Probe, and
  Unlock outcomes are recorded through its injected `MacLastResultStore`.
  The macOS command entry point no longer depends on root `secure_storage.h`
  or global Last Result helpers. Debug build and all five macOS CTest suites
  pass. The Management Window shutdown deadline still uses the compatibility
  `WriteStatus` path and must move to its runtime-owned result capability
  before this issue's Last Result acceptance is complete.
- 2026-07-30 macOS completion: the stale shutdown note above is resolved.
  `MacApplicationRuntime::makeShutdownTimeoutRecorder()` retains only the
  Application-owned Last Result capability for the deadline callback. The
  headless `MacCommandRuntime` now lives under `app/macos`, owns concrete
  Settings, Startup Registration, Unlock, Operation Gate, clock, and Last
  Result adapters, and exposes typed operations to the native command host.
  No macOS launch, CLI, startup, or shutdown path calls `WriteStatus`,
  `EnsureStorageDirectory`, or the root `secure_storage.h` interface.
- 2026-07-30 automated verification: contract tests cover implicit and all
  seven explicit launch commands, invalid input, stable exit/result mapping,
  and all four Login Unlock/Resident Startup plans. On macOS 26.5.2 arm64,
  unknown input returned `64` with `invalid_command`; `probe` ran headlessly
  and returned a credential-free diagnostic; Manual Open, `gui`, `setup`,
  `tray`, and Direct Quit completed their non-destructive smoke paths. Debug
  and Release both passed all five CTest suites without compiler warnings.
- 2026-07-30 human acceptance remains `Pending`: installed-app TCC recovery,
  real `SMAppService.mainApp` registration/approval, all four behaviors after
  a real logout/login, credential-bound `test`/`autounlock` and cancellation,
  notifications, and macOS 15 fallback. The issue is `ready-for-human`;
  Windows lifecycle work remains with liquid-glass-ui issues 13, 17, and 18.
