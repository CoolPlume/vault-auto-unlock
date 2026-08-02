# Move Settings and Startup Management behind the shared Session

Status: ready-for-human

Spec: [../spec.md](../spec.md)

## Work

- 建立 Domain settings values/invariants、Application-owned Settings Store/Startup Registration interfaces 与首个 `ManagementSession` interface。
- 把加载、Settings Draft 校验、保存、重置、修复启动项和 Startup Drift 状态转换收敛到共享 module。
- 让 AppKit View 通过 Session 执行设置流程，不直接持有具体 Settings/Startup
  adapters；WinUI View 的对应接线与验收由 liquid-glass-ui issues 14、16 和 10
  负责。
- 在 Session interface 上建立行为测试，覆盖 partial save/startup failure 与敏感数据过滤。

## Acceptance

- AppKit View 不再重复设置与 Startup Drift 决策树；WinUI View 的同一边界由
  liquid-glass-ui issues 14、16 和 10 验收。
- Settings File 格式、默认值、损坏保护和存储位置不变。
- 设置保存成功但启动注册失败时，Settings Draft 仍转为已保存并呈现 Startup Drift。
- 通用 View State、effects 和 diagnostics 不包含密码。
- macOS Debug/Release 通过；当前 Windows runtime acceptance 记录在
  liquid-glass-ui issue 10。

## Comments

- 2026-07-29: Added `opa_domain`, `opa_settings_codec`, `opa_application`,
  `opa_management`, and `opa_cli` targets. Settings values/validation are
  compiled separately from the shared INI codec; Settings Store and Startup
  Registration interfaces are owned by `opa::application`.
- 2026-07-29: Added `ManagementSession`, routed Win32/AppKit settings and
  startup flows through it, and moved Windows adapter construction to the
  Management Window Composition Root. Interface tests cover Startup apply and
  inspect failures plus credential-free `ManagementViewState` metadata.
- 2026-07-29: macOS Debug and Release builds complete without new warnings;
  both `core` and `settings-macos` tests pass in each configuration. Windows
  MSVC Debug/Release build, tests, and Management Window smoke verification
  remain required before cross-platform completion.
- 2026-07-29: Windows build, test, native smoke, security, and result-reporting
  steps are documented in
  [`docs/windows-layered-refactor-handoff.md`](../../../docs/windows-layered-refactor-handoff.md).
  This issue remains `ready-for-human` until those checks pass on Windows.
- 2026-07-29 Windows partial closure: clean MSVC Debug/Release builds completed
  without a new `/W4` warning, and `core` plus `settings-windows` passed in both
  configurations. The Management Window, isolated entry paths, page-host
  layout, and credential-free UIA-name check also passed.
- 2026-07-29 boundary: no disposable native Settings File save/reset/drift run
  was performed because the active user's startup registration is outside the
  isolated fixture, and no real password was introduced. Partial
  save/startup-failure behavior remains covered by interface tests, while the
  native persistence matrix stays `ready-for-human`.
- 2026-07-29 first-batch revalidation: `Build.ps1` and fresh MSVC CMake
  Debug/Release builds passed at `/W4`; all three CTest cases passed in both
  configurations. No additional native Settings/Startup smoke was performed,
  so the issue remains `ready-for-human`.
- 2026-07-30: The shared contract remains active. Legacy Win32 smoke is
  historical; current Windows runtime acceptance belongs to
  liquid-glass-ui issue 10 after the WinUI cut-over.
