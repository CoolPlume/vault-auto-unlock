# Windows XAML startup validation

## 17:49 Asia/Shanghai

### Objective

Continue Windows 11 25H2 local-source acceptance by diagnosing the Management
Window startup failure that blocks runbook sections 1-3.

### Confirmed decisions

- Keep the Windows release matrix row at `Fail`; this is a local source run and
  no exact Official Draft Setup exists.
- Do not change the intentionally stale Publish Date.
- The first startup defect was a WinUI localization failure: applying
  `x:Uid="MainWindow"` made PRI attempt to assign `Window.Title`, which WinUI
  rejected. The window title remains resource-bound through the existing
  `AppWindow().Title(ResourceText(L"Window.Title"))` call.
- Historical failure evidence remains unchanged.

### Changed files

- `windows/app/MainWindow.xaml`: removed the root Window `x:Uid` and XAML title.
- `windows/app/Strings/zh-Hans/Resources.resw`: removed the obsolete
  `MainWindow.Title` entry.
- `tests/windows_localization_contract_tests.py`: added a regression contract
  for the programmatic resource-bound window title and accepted the equivalent
  numeric Chinese resource-language constants already used by `app.rc`.

### Verification

- A targeted Release build succeeded after the scoped XAML fix. That
  diagnostic build contained the temporary exception probe; rebuild current
  cleaned source before treating the build as acceptance input.
- `headless-smoke` and `dispatcher-smoke` returned their success markers.
- All nine Windows localization contract tests passed.
- The exact original XAML assignment failure no longer occurs.
- A second startup failure remains: the no-argument process reaches WinUI but
  terminates through a Fail Fast exception before a visible Management Window
  appears. No public evidence contains raw diagnostics.
- Temporary diagnostic instrumentation was removed after use.

### Remaining work

- Diagnose the second Fail Fast startup defect without widening the release
  scope.
- Rerun the full Release build, launch-routing smoke, ResidentActivation, and
  full Resident lifecycle smoke after the startup path is green.
- Continue setup sections 4-10 only after sections 1-3 pass.

### Next entry point

Reproduce no-argument startup from a disposable copy of the current complete
Release payload, then place narrowly scoped observations after
`InitializeComponent`, `ConfigureWindowShell`, `WireShellEvents`, and
`WireManagementEvents` to identify the first failing boundary.

## 19:36 Asia/Shanghai

### Objective

Finish diagnosis of the second Management Window Fail Fast and leave a clean,
contract-covered source fix for runbook sections 1-3.

### Confirmed decisions

- The second startup defect was the programmatic resource boundary, not
  `AppWindow.Title`: unpackaged WinUI must use the Windows App SDK MRT Core
  loader, and dotted `.resw` names must be converted to PRI slash paths before
  lookup.
- Apply the same resource boundary to both Management Window text and
  resident/notification text so later resident lifecycle paths cannot hit the
  same defect.
- Keep the Windows release matrix row at `Fail`, the stale Publish Date
  unchanged, and historical failure evidence untouched.

### Changed files

- `windows/app/MainWindow.xaml.cpp`: load programmatic resources through MRT
  Core after converting dotted names to PRI paths; remove all temporary probes.
- `windows/app/App.xaml.cpp`: apply the same boundary to resident and
  notification resources.
- `windows/app/pch.h`: remove the unused system resource-loader header.
- `tests/windows_localization_contract_tests.py`: cover both MRT Core resource
  helpers, PRI path conversion, and the required header boundary.
- `tests/windows_installer_contract_tests.ps1`: replace the legacy system
  ResourceLoader assertion with MRT Core and PRI-path contracts.

### Verification

- The new focused localization contract failed against the legacy system
  loader before the final fix and passed afterward.
- Eleven Windows localization contract tests passed.
- Windows installer/release identity and WinUI shell contracts passed.
- A clean targeted x64 Release build completed with zero warnings and errors.
- A disposable full-payload no-argument launch remained alive, displayed the
  canonical Management Window, and wrote nothing to standard output or error.
- All uniquely tagged diagnostic instrumentation and disposable boundary-test
  directories were removed.

### Remaining work

- Rerun the repository launch-routing smoke, ResidentActivation smoke, and the
  full Resident lifecycle smoke against a clean acceptance payload.
- Continue runbook sections 4-10 only if sections 1-3 all pass.
- Keep the local-source result public-safe and keep the release matrix Windows
  row at `Fail` until exact official Draft Setup section 13 validation exists.

### Next entry point

Build the clean Release acceptance payload through the repository workflow,
then resume runbook section 2 with launch routing followed by both section 3
resident lifecycle smokes.

## 21:12 Asia/Shanghai

### Objective

Complete runbook sections 1-3 from current local source, repair only confirmed
lifecycle defects, and continue into installer validation without crossing
credential, security-policy, UAC, or remote-release boundaries.

### Confirmed decisions

- The Resident close path must hide and retain the last WinUI Window. Closing
  it ended the XAML message loop even though the Resident Surface was active.
- Application shutdown must also hide and retain that Window until operation
  drain completes and `Application::Exit` runs. Synchronously closing it made
  the later application exit call fail inside the WinUI ABI boundary.
- The full Resident smoke must inspect the real Win32 popup `HMENU` for Direct
  Quit. This host's UI Automation provider exposed the popup window but no menu
  children; native text, command ID, bounds, and a real mouse click preserve the
  product path without that provider dependency.
- Windows checksum fixtures must write the exact UTF-8 bytes they hash; text
  mode converted LF to CRLF and caused Windows-only hash mismatches.
- Keep the Windows verification row at `Fail`, keep the stale Publish Date
  unchanged, and preserve all historical failure evidence.

### Changed files

- `windows/app/MainWindow.xaml.cpp`: retain the WinUI Window host during
  Resident close and application shutdown.
- `tests/windows_winui_shell_contract_tests.ps1`: cover both host-retention
  lifecycle boundaries.
- `tests/windows_resident_lifecycle_smoke.ps1`: locate and click Direct Quit
  through the owning native popup menu.
- `tests/release_gate_tests.py`: write checksum fixture bytes deterministically
  on Windows.
- `release/evidence/windows-25h2-local-source-20260802.md`: add the public-safe
  local-source run result.

### Verification

- The complete Release build passed locked restore, x64 MSBuild, 9/9 CTest,
  staging, and release-trust audit. The local executable remained unsigned.
- Launch routing, `ResidentActivation`, and the full Resident lifecycle passed.
  Full lifecycle covered same-process reopen, Resident Close, second-instance
  redirection, notification activation, bounded Direct Quit, and icon cleanup.
- Python contracts passed 46/46. Windows MSBuild, WinUI shell, installer, and
  release-trust PowerShell contracts all passed.
- Installer construction stopped before artifact creation because Inno Setup
  6/7 (`ISCC.exe`) is unavailable.
- No temporary tagged diagnostics remain.

### Remaining work

- Provide Inno Setup 6/7, build the unsigned Setup, and then complete runbook
  sections 5-10 with the required user decisions and credential entry.
- Obtain a controlled Setup with a semantic version below 1.0.0; without it,
  manual upgrade and downgrade-refusal validation remain `Pending`.
- Repeat all section 13 identity and lifecycle checks against the exact five
  assets downloaded from an official Draft before the Windows matrix row can
  become `Pass`.

### Next entry point

Resume at runbook section 4 after `ISCC.exe` is available. Reuse the audited
local source only for diagnosis; build a new candidate Setup, pause for every
interactive security decision or credential entry, and do not update the
Publish Date unless official Draft preparation is separately authorized.

## 22:11 Asia/Shanghai

### Objective

Commit and push the confirmed Mac-side source, test, evidence, and session
record changes so the Windows checkout can clone the complete repository state.

### Confirmed decisions

- Push only the six reviewed paths; do not include unrelated workspace files.
- Keep the local-source evidence honest: it was produced from a working tree,
  not an exact committed source revision, and it is not release-pass evidence.
- Keep `main` synchronized with `origin/main` after the push.

### Changed files

- `docs/agent-sessions/2026-08-02-windows-xaml-startup.md`: record the
  commit/push entry point.
- The previously reviewed five source/test/evidence paths were committed in
  `e825c50` (`fix: stabilize Windows resident lifecycle validation`).

### Verification

- Source-tree audit passed for 373 tracked paths.
- Python contract suite passed 46/46 tests.
- `git diff --check` and the staged diff check passed.
- `e825c50` was pushed from `main` to `origin/main`; remote SHA matched.

### Remaining work

- Windows can clone `https://github.com/CoolPlume/vault-auto-unlock.git` and
  continue from `main`.
- Release validation remains blocked by the documented missing Inno Setup
  prerequisite and the existing Windows matrix `Fail` state.

### Next entry point

On Windows, clone the repository, enter the checkout, and run the documented
validation workflow from the current `main` commit before making new changes.

## 23:05 Asia/Shanghai

### Objective

Continue the local-source Windows acceptance run at runbook section 4, repair
only confirmed Inno Setup build and artifact-contract defects, and stop before
the user-controlled security and Setup interaction boundary.

### Confirmed decisions

- Inno Setup changed `CreateCustomForm` in version 6.6.0, not version 7. The
  installer keeps compatibility with both older Inno 6 compilers and Inno
  6.6/7 through an ISPP compiler-version branch.
- The installer contract independently derives the expected Windows asset name
  from the canonical metadata fields, just as it derives Windows file version;
  the raw `release.json` is not expected to contain generated fields.
- Keep the intentionally stale Publish Date unchanged, retain the Windows
  release matrix row at `Fail`, and do not alter historical failure evidence.
- Security-policy and Setup decisions remain user-only. A read-only host query
  did not report active Microsoft Defender or a Smart App Control state; no
  setting was changed and the user must review the visible Windows Security
  state before running Setup.

### Changed files

- `packaging/windows/VaultAutoUnlock.iss`: use `GetWindowsVersionEx` as a
  procedure and support both pre-6.6 and 6.6-or-newer `CreateCustomForm`
  signatures.
- `tests/windows_installer_contract_tests.ps1`: cover both Inno form signatures
  and derive the expected Setup name from canonical metadata fields.
- `release/evidence/windows-25h2-local-source-20260802.md`: record the unsigned
  local Setup identity and current incomplete lifecycle status.
- `docs/agent-sessions/2026-08-02-windows-xaml-startup.md`: append this handoff.

### Verification

- The targeted installer contract first failed on the missing Inno 6.6
  compatibility branch and passed after the scoped fix.
- Inno Setup 7.0.2 compiled
  `VaultAutoUnlock-Windows-x64-20260801-v1.0.0-Setup.exe` successfully.
- The Setup is `NotSigned`, has file version `1.0.0.0`, product version `1.0.0`,
  and SHA-256
  `6a0aa8252fa8b97aecec22dd606d82104aff4549b2ed81760f05fe8afbadf0ad`.
- The complete Python contract suite passed 46/46. All four applicable Windows
  PowerShell contracts passed, including staging and compiled-Setup checks.
- No Vault Auto Unlock process, installation directory, or uninstall entry was
  present immediately before the user-interaction pause.

### Remaining work

- The user must review Windows Security, start the unsigned Setup without
  elevation, make any SmartScreen or Defender decision, and complete the Fresh
  install wizard while preserving the documented defaults.
- After installation, validate installed launch routing, real 1Password states,
  explicit Legacy Portable Settings Import, and both uninstall data choices.
- Manual upgrade and downgrade refusal remain `Pending` until a controlled
  Setup below semantic version 1.0.0 exists.
- Section 13 still requires the exact downloaded Official Draft Setup and all
  five assets with complete identity, hashes, provenance, source commit, and
  workflow run before the Windows matrix row can become `Pass`.

### Next entry point

Resume after the user reports the visible security-policy outcome and completes
the Fresh install wizard. Verify the installed current-user layout and defaults
before starting any credential-bound real-product scenario.
