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
