# Windows UI Handoff

Date: 2026-07-31

Status: WinUI 3 Issues 11-14 implemented and validated on Windows 11 25H2; Issues 15-18 pending

Spec: [spec.md](spec.md)

Architecture: [ADR-0037](../../docs/adr/0037-adopt-winui-3-for-windows-management.md)

Research: [Windows App SDK / WinUI 3](research/windows-app-sdk-winui3.md)

Full execution order: [Apple Music-inspired UI Revision Handoff](revision-handoff.md)

## Read this first

The active Windows target is an unpackaged, self-contained Windows App SDK application using WinUI 3, native C++/WinRT, XAML, and code-behind. The production app is built by MSBuild with pinned NuGet packages and delivered as a complete directory. CMake continues to build shared Core/tests and macOS.

Issues 11-14 have now established the WinUI project, locked restore,
self-contained production staging, custom one-EXE entry point, launch routing,
the `ManagementSession` DispatcherQueue bridge, and Windows 11 25H2 host
evidence. Issues 15-18 remain responsible for the full Management Window,
Resident Surface integration, and legacy cutover.

The existing `platform/windows/management_window_windows.cpp`,
Direct2D/DirectWrite renderer, custom HWND layout/UIA code, CMake Windows app
build, screenshots, TSV reports, and binary audits are **historical only**.
They prove that the old Win32 implementation once built and ran; they do not
satisfy any current WinUI 3, Windows App SDK, MSBuild/NuGet, self-contained
directory, or XAML requirement.

The current `scripts/verify_windows_ui.ps1` targets that legacy UI and is superseded as a revision verifier. Do not modify or use it for new acceptance in the documentation-only turn; Issues 17-18 must replace or update verification around the WinUI process, UIA tree, launch modes, and complete staged directory.

[09: Windows Fluent Direct2D window](issues/09-windows-fluent-direct2d-window.md) is superseded and `wontfix`. Do not continue it, wrap it in XAML, or use its old evidence to mark a new matrix cell Pass.

## Migration sequence

Run the Windows issues in this strict order after Issues 07 and 08:

1. [11: validate Windows App SDK architecture](issues/11-validate-windows-app-sdk-architecture.md)
2. [12: establish Windows MSBuild delivery](issues/12-establish-windows-msbuild-delivery.md)
3. [13: route one executable between CLI and WinUI](issues/13-route-one-executable-between-cli-and-winui.md)
4. [14: bridge ManagementSession into WinUI](issues/14-bridge-management-session-into-winui.md)
5. [15: build WinUI XAML shell](issues/15-build-winui-xaml-shell.md)
6. [16: migrate Management pages and dialogs](issues/16-migrate-management-pages-and-dialogs.md)
7. [17: integrate Resident Mode and peripherals](issues/17-integrate-resident-mode-and-peripherals.md)
8. [18: cut over and remove legacy Windows UI](issues/18-cut-over-and-remove-legacy-windows-ui.md)
9. [10: revision cross-platform verification](issues/10-revision-cross-platform-verification.md)

Do not delete the legacy implementation before Issue 18. It remains a working behavioral reference until the new path reaches parity, but it is not a supported long-term alternate UI.

## Architecture contract

### UI and controls

- Use WinUI 3 and Windows App SDK with native C++/WinRT, XAML, and code-behind.
- Prefer built-in `NavigationView`, `TitleBar`, `MicaBackdrop`, `PasswordBox`, `NumberBox`, `ToggleSwitch`, `InfoBar`, `ContentDialog`, `Expander`, `Slider`, `Grid`, and other standard controls.
- Use `Controls.Primitives`, `VisualState`, theme resources, system transitions, and platform accessibility before adding any local adapter.
- A local adapter may exist only for a product-specific gap, such as mapping the shared sidebar-width contract onto `Slider` or `Thumb`. Keep it thin, keyboard-operable, and expose the matching UI Automation pattern.
- Do not create a new rendering engine, generic control library, custom caption-button implementation, manual navigation hit-testing system, or app-wide animation framework.
- Use WIL for HANDLE/HWND/COM/AppWindow interop, registry/startup helpers, and HRESULT/error boundaries. Do not use WIL as a UI state model.

### Managed Toolkit decision

Current `CommunityToolkit.WinUI.Controls.Sizers` and `CommunityToolkit.WinUI.Controls.SettingsControls` packages publish managed .NET 8/9 assemblies without native/WinMD assets usable by pure C++/WinRT. Therefore:

- do not reference those packages from the native UI;
- do not introduce CLR hosting or a C# window only to consume them;
- do not copy their `GridSplitter`, `SettingsCard`, or `SettingsExpander` source, XAML, or templates;
- compose settings rows from built-in WinUI controls and layout primitives;
- reevaluate only if a supported native projection is released and a new decision explicitly adopts it.

### Layer boundary

`ManagementSession`, Core, Settings, Presentation Model, and Automatic Unlock retain behavior ownership. XAML code-behind maps user intent to existing session calls and projects results back to UI state. No WinRT, XAML, `DispatcherQueue`, Window, or control type enters shared Core or management public contracts.

Issue 14 replaced the legacy HWND completion-message path with a small
DispatcherQueue adapter. The shared scheduled host preserves generation
filtering, cancellation, shutdown ordering, asynchronous drain fallback, and
nonblocking teardown. The Management Window disconnects its UI sink on the
owner thread and retains only an XAML-free Runtime until workers drain, so
closing/reopening cannot target a destroyed XAML tree or retain an old session.
The production no-window `dispatcher-smoke` traverses a real
`ManagementSession` generation and updates a XAML element on the owner thread.
See [Issue 14 25H2 evidence](evidence/winui/windows/management-session-bridge-25h2.md).

## Build and delivery contract

The Windows production app uses an official MSBuild `.vcxproj`/solution with pinned NuGet `PackageReference` versions. The project owns XAML compilation, C++/WinRT generation, MIDL/PRI, manifest/resources, Windows App SDK targets, and self-contained file copy.

Required deployment properties:

```xml
<WindowsPackageType>None</WindowsPackageType>
<WindowsAppSDKSelfContained>true</WindowsAppSDKSelfContained>
```

Native C++ self-contained output must also import Microsoft's official Hybrid CRT props. The staged artifact is an application directory containing the EXE, Windows App SDK DLLs, PRI/resources, CRT/runtime content, manifest, icon, and every other required file. It is not a true single-file publish and must never be documented, copied, launched, verified, or cleaned up as one.

This revision remains portable and runs in place from the complete staged
directory. Formal installer, upgrade, repair, and uninstall lifecycles are
deferred to a separate effort; their unresolved policy is not a cut-over gate.

CMake remains canonical for shared Core/tests and macOS. It must not manually call the XAML compiler or reconstruct Windows App SDK targets. `Build.ps1` orchestrates locked NuGet restore, CMake shared tests, MSBuild Debug/Release builds, and complete-directory staging.

Package versions must be stable and pinned. Restore must work from an empty
package cache. Windows App SDK upgrades require a complete deployment,
launch-mode, accessibility, material, and current-25H2-host regression because
self-contained apps service their own runtime files. ADR-0038 does not require
a clean VM and host-only results must not claim clean-machine independence.

## Environment gate

The current development machine has the required WinUI C++ Visual Studio
component and restored packages. Workload detection, locked restore, and
Debug/Release builds and the Issue 14 session bridge passed on Windows 11 25H2;
the latest host-only bridge run used build `26200.8973`.

Issue 11 detects and reports the exact missing workload/components before a
build, performs locked restore after prerequisites are installed, and uses the
official XAML/C++/WinRT/PRI targets rather than hand-authored generated output.

The feasibility gate must prove all of the following before broader migration:

- native C++/WinRT XAML compiles through official MSBuild targets;
- unpackaged self-contained staging includes Windows App SDK and Hybrid CRT content;
- the same GUI-subsystem EXE can dispatch a headless command without creating XAML/UI and can also start a WinUI window;
- the complete directory launches on the current Windows 11 25H2 host and the evidence records installed prerequisites without a clean-machine claim;
- managed Community Toolkit packages are absent from the native dependency graph.

Per ADR-0038, a clean VM or Windows Sandbox launch is not required. Failure to
launch the complete staged directory on the current 25H2 host remains the stop
condition.

## One executable, multiple launch modes

Define `DISABLE_XAML_GENERATED_MAIN` and provide the application's custom `wWinMain`. It parses command intent before any application-owned XAML/WinRT UI object is constructed.

| Launch mode | XAML/UI contract |
| --- | --- |
| Manual Open / `gui` | initialize STA, call `Application::Start`, show Overview |
| `setup` | initialize STA, call `Application::Start`, show Automatic Unlock and focus password |
| Resident Startup / tray host | initialize the WinUI application host; Management Window may remain hidden until requested |
| Login Unlock-only startup | headless; do not create XAML Application, Window, page, or UI DispatcherQueue |
| `probe` / `test` / `autounlock` / other headless automation | preserve existing output and exit codes, and do not create XAML/UI |
| pre-XAML bootstrap failure | show the existing TaskDialog when appropriate and exit without constructing Management Window services |

Windows App SDK self-contained auto-initialization may load `Microsoft.WindowsAppRuntime.dll` before `wWinMain`. The testable promise is “headless paths do not initialize XAML/UI,” not “headless processes load no Windows App SDK modules.” Do not disable the supported auto-initializer merely to make a module-list assertion pass.

Command parsing, Settings File path selection, and Core dependency construction must not move into XAML class static initialization. Login Unlock and Resident Startup remain independent settings even though their startup routes initialize different hosts.

## Management Window target

### Shell

- `NavigationView` represents the persistent four-destination sidebar. The shared resolver, not `PaneDisplayMode=Auto`, owns saved Expanded/Compact preference and forced Compact policy.
- `TitleBar` and `AppWindowTitleBar` integrate Mica, app identity, pane command, drag regions, system caption buttons, system menu, and Snap Layout. Never redraw minimize/maximize/close.
- `Window.SystemBackdrop` with `MicaBackdrop` provides the long-lived structural material. Content remains on readable theme-resource surfaces; transient controls use their system material.
- `VisualState` handles width breakpoints and control reflow. Do not scale font size with viewport width or hide required descriptions to preserve a row.
- System controls and transitions are the default motion implementation. Observe `UISettings.AnimationsEnabled`; disabled animation presents final state immediately.

### Pages and dialogs

Migrate the complete Overview, Automatic Unlock, Resident Mode, and Diagnostics workflows. Preserve saved-versus-Settings Draft behavior, field-local validation, password masking/remasking, startup drift, Manual Unlock Test, cancellation, save/discard, reload/reset, close decisions, and readable Last Result semantics.

Use `InfoBar` for persistent nonblocking status and `ContentDialog` only for decisions that require confirmation. Set `XamlRoot`, serialize dialogs per window, make Esc/Close choose the safe action, and restore focus to the invoking control.

Built-in controls provide accessibility primitives, not product semantics. Explicitly verify labels, accessible names, tab/focus order, Navigation selection, pane state, Toggle/RangeValue patterns, password exclusion, Settings Draft/error announcements, deduplication, and no focus traps.

## Retained Win32 seams

Keep these seams unless a later issue proves a supported Windows App SDK replacement with equal behavior:

- `WindowsSettingsStore`;
- Startup Registration;
- Last Result storage;
- trusted 1Password UI Automation/unlock adapter;
- `Shell_NotifyIcon`, preferably behind a message-only HWND;
- unsupported-OS TaskDialog before XAML;
- application manifest, independent icon, `asInvoker`, and Per-Monitor V2 DPI awareness;
- minimal HWND/AppWindow interop for tray ownership, window placement, activation, and native platform calls.

Issue 17 must verify tray reopen, single-instance behavior, Direct Quit, notification sanitization, placement restore, work-area clamping, close preference, and nonblocking shutdown. Do not migrate notifications to a Windows App SDK API that adds MSIX/singleton requirements without a separate deployment decision.

## Evidence plan

All Windows revision cells in [verification-matrix.md](verification-matrix.md) begin at `Pending`. New evidence must use `evidence/winui/windows/`; `evidence/revision/windows/` already contains quarantined legacy Direct2D artifacts. Record exact OS build, GPU, Visual Studio/MSVC/SDK, Windows App SDK/NuGet versions, architecture, display settings, staged directory, commands, and fixture.

Required evidence includes:

- clean restore plus x64 Debug/Release MSBuild logs and shared CMake/CTest results;
- staged directory manifest/hash inventory and current-25H2-host launch, with installed prerequisites and no clean-machine claim;
- launch-mode matrix proving one EXE, correct XAML/UI isolation, GUI setup focus, Resident host behavior, and stable CLI exit codes;
- all four pages at `640 x 480`, `800 x 560`, `960 x 680`, `1120 x 720`, and `1440 x 900`, with actual DPI recorded;
- Light/Dark, Transparency Off, High Contrast, Animations Off, energy saving, remote session, material failure, multi-display/work-area and long-text states;
- keyboard-only, Accessibility Insights, UIA tree/pattern, Narrator announcement and focus-restoration evidence;
- Settings Draft lifecycle, save/discard, startup drift, Manual Unlock Test/cancel, dialogs, tray, notification, single-instance, close and shutdown workflows;
- dependency audit proving no managed Community Toolkit, CLR, global hook, injection, screen capture, undocumented composition API, or obsolete Direct2D Management renderer in the final production graph.

Only evidence from the new WinUI binary and its complete staged directory can change a Windows revision cell from Pending. Source review alone remains `Source`; old Win32 evidence remains historical even when the same behavior is expected.

## Cut-over rule

Issue 18 may switch the default GUI only after:

- Issues 11-17 satisfy their acceptance contracts;
- current Windows 11 25H2 self-contained staged-directory launch passes;
- every launch mode reaches the correct UI/headless path;
- four-page behavior, Resident/peripherals, accessibility and shutdown parity pass;
- portable staging, copy, launch, integrity verification, disposable cleanup,
  documentation and evidence all operate on the full application directory.

After cut-over, delete the legacy `WindowState`, Direct2D/DirectWrite renderer, custom layout/hit testing, custom HWND Management UIA providers, obsolete tests, and old build assumptions. Retain only the minimal Win32 seams listed above. The old evidence files themselves remain immutable historical records and must not be rewritten as WinUI results.
