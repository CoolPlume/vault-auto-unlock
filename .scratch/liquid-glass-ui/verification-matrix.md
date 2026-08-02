# Adaptive UI Verification Matrix

Date: 2026-07-31

Spec: [spec.md](spec.md)

Windows continuation: [windows-handoff.md](windows-handoff.md)

Revision implementation: [revision-handoff.md](revision-handoff.md)

## Revision reset

The active Windows architecture is now WinUI 3 + Windows App SDK with native
C++/WinRT XAML, an MSBuild/NuGet production build, and unpackaged
self-contained directory deployment. Issues 11-17 now provide the production
build, one-EXE routing, the `ManagementSession` DispatcherQueue bridge, the
Management Window source, Resident Surface/lifecycle source, and Windows 11
25H2 host evidence. Current visible Resident/close behavior and legacy cutover
acceptance remain pending in Issues 17-18.

The 2026-07-29 Win32/Direct2D build, screenshots, UI Automation trees, TSV reports, and binary audits are retained only in [Historical Windows baseline](#historical-windows-baseline). They cannot be promoted, relabeled, or cited as acceptance of the new architecture.

The current `scripts/verify_windows_ui.ps1` targets the legacy window and is superseded for this revision. It must not produce new acceptance until Issues 17-18 update or replace it for the WinUI process and full staged directory.

| Revised requirement | macOS | Windows | Required evidence |
| --- | --- | --- | --- |
| explicit Expanded / Compact command | Source | Pending | keyboard, pointer, AX/UIA state, before/during/after frames |
| draggable Expanded width and remembered preference | Source | Pending | min/max drag, relaunch/reopen, constrained-width restore, invalid stored width |
| Compact never fully hides navigation | Source | Pending | all four commands, Tooltip, focus, accessible name and selected state |
| integrated native titlebar | Source | Pending | traffic lights / caption commands, drag, resize, full screen / Snap Layout, high contrast |
| teal brand tokens and grouped content | Source | Pending | light, dark, solid fallback, long text and error states |
| WinUI 3 / Windows App SDK visual layer | N/A | Pending | new C++/WinRT XAML source, MSBuild output, built-in-control audit, runtime material/UIA evidence |
| interruptible no-bounce pane motion | Source | Pending | rapid reversal, mid-animation drag, Reduced Motion / Animations Off |

## Windows architecture and delivery

| Requirement | Windows | Required evidence |
| --- | --- | --- |
| supported native C++/WinRT XAML vertical slice | Pass | 25H2 workload detection, locked restore, official MSBuild targets, minimal GUI/headless run |
| official MSBuild `.vcxproj`/solution production build | Pass | pinned PackageReferences/lock and x64 Debug/Release `Build.ps1` run; no hand-built XAML/PRI pipeline |
| CMake remains shared Core/tests and macOS only | Pass | production source/target audit, MSBuild application link, and current Debug/Release shared CTest `11/11` in each configuration |
| unpackaged self-contained directory | Pass | `WindowsPackageType=None`, `WindowsAppSDKSelfContained=true`, staged-file inventory, Hybrid CRT import |
| current Windows 11 25H2 launch | Partial Pass | [current Resident/lifecycle evidence](evidence/winui/windows/resident-lifecycle-25h2.md): complete staged directory and strictly headless branch pass on build `26200.8973`; current visible/Resident launch remains Pending and no clean-machine claim is made |
| one first-party GUI-subsystem EXE entry | Pass | PE/subsystem audit and staged launch matrix for GUI, setup, Resident, startup, CLI and automation |
| headless paths do not initialize XAML/UI | Pass | Login Unlock-only/probe/test/autounlock create no top-level window; static route and exit-code contracts pass |
| Validated Windows Baseline advisory routing | Pass | build `26200` threshold; 25H2 runtime has no advisory; pure tests select Management Window `InfoBar`, explicit CLI `stderr`, and silent Startup below baseline |
| Resident Startup initializes WinUI host | Partial Pass | hidden-host routing evidence plus current Resident Surface, early activation router, and Login Unlock queue source/contracts; visible surface, reopen, single instance and Direct Quit runtime remain Issue 17 |
| `ManagementSession` DispatcherQueue bridge | Pass | [25H2 bridge evidence](evidence/winui/windows/management-session-bridge-25h2.md): owner-thread session/generation/XAML smoke, 12 host scenarios, queue rejection/cancel/reopen/nonblocking drain, and no WinRT type in Core/management API |
| ADR-0035 bounded application shutdown | Source | [current Resident/lifecycle evidence](evidence/winui/windows/resident-lifecycle-25h2.md): surface-first teardown, rejected activation, independent two-second watchdog, post-deadline best-effort `shutdown_timeout`, and nonblocking worker ownership compile and pass static contracts; runtime timing matrix remains Pending |
| built-in WinUI controls and system behavior | Pending | NavigationView/TitleBar/controls/Primitives/VisualState/theme/motion/UIA source and runtime audit |
| no managed Community Toolkit controls | Pending | NuGet/output/import audit shows no Sizers/SettingsControls, CLR host, copied Toolkit source or template |
| WIL limited to platform interop/error boundaries | Pending | source/dependency audit; no duplicate UI/application state model |
| portable directory lifecycle | Partial Pass | current 290-file audited staging directory, full-directory disposable copy, headless launch, integrity hashes, and cleanup pass; visible copied-directory launch remains Pending and installer/update/uninstall are deferred |
| legacy Management Window removed after parity | Pending | no production `WindowState`, Direct2D renderer/layout, custom HWND Management UIA provider or obsolete tests |

## Rules

- `Pass` requires repeatable evidence from the named platform and current architecture.
- `Partial Pass` means the named subset has repeatable evidence, while every remaining state is listed explicitly and stays Pending.
- `Source` means the implementation is present but runtime acceptance is not established.
- `Pending` means no acceptable evidence exists yet.
- `Historical` is context only. It never satisfies an active revision row.
- A task running on macOS validates only macOS and shared Core. A task running on Windows validates only Windows and shared Core. Neither task infers or starts the other platform through a VM.
- Windows evidence must come from the new WinUI binary and its complete staged self-contained directory. Running the legacy Win32 executable does not change an active cell.
- Screenshots, Accessibility/UI Automation exports, diagnostics, Tooltip text, Last Result, notifications, paths, filenames, and issue comments must never contain a test password.
- Tests use disposable settings fixtures and must not read or modify repository `settings.ini`.

## Retained macOS and shared baseline

These rows keep their previous scope, but visual claims whose only artifacts are
outside the repository are `Pending` until those artifacts are imported into an
accessible evidence location. Source and repeatable automated evidence remain
separate from visual acceptance.

| Area | Platform | State | Evidence |
| --- | --- | --- | --- |
| Shared Presentation contract | shared | Pass | macOS Debug build and `core` test passed on 2026-07-29; contract tests are in `tests/core_tests.cpp` |
| Settings regression | macOS | Pass | `settings-macos` test passed on 2026-07-29 |
| macOS default Overview | macOS | Pending | prior screenshot is outside the repository and unavailable for inspection |
| macOS compact Automatic Unlock | macOS | Pending | prior screenshot is outside the repository and unavailable for inspection |
| compact navigation accessibility name | macOS | Pending | prior AX session has no accessible retained artifact |
| macOS dark appearance | macOS | Pending | `macos-960-dark-overview.png` remained light and is not valid dark-mode evidence |
| Reduced Transparency / Increased Contrast | macOS | Pending | system semantic components are present, but no retained runtime evidence yet |
| app icon source and macOS bundle asset | shared/macOS | Pass | canonical SVG sources, generator, 1024 PNG, and `platform/macos/resources/AppIcon.icns` exist |

Previous macOS screenshot directory outside the repository:

```text
outside-repository-screenshot-directory/
019fabf5-69c2-7862-80b5-c34eedb8adbf/
```

These paths are provenance only and do not satisfy `Pass` while the files are
unavailable. The file named `macos-960-dark-overview.png` must not be cited as
dark-mode evidence; the prior session recorded it as visually light.

## Information and behavior

| Requirement | macOS | Windows | Repeatable check |
| --- | --- | --- | --- |
| four destinations and responsibilities | Source | Pending | new WinUI visual order, selection, keyboard and UIA workflow across all pages |
| `gui` / Manual Open enters Overview | Source | Partial Pass | WinUI source routes the staged EXE's Overview launch intent; visible page/session runtime acceptance remains Pending |
| `setup` enters Automatic Unlock and focuses password | Source | Partial Pass | WinUI source routes the staged EXE's setup intent to Automatic Unlock and password focus; visible runtime acceptance remains Pending |
| Resident reopen retains destination | Source | Pending | hidden WinUI host, change destination, close/reopen, then Direct Quit |
| Overview priority and zero-or-one contextual action | Pass | Pending | shared model plus new WinUI clean/dirty frames and UIA state |
| First Configuration derives from existing facts | Pass | Pending | missing Settings File, saved password, permissions, Drift, Last Result |
| Login Unlock and Resident Startup remain independent | Pass | Partial Pass | all four saved combinations select distinct headless/Resident hosts; full Resident lifecycle remains Issue 17 |
| explicit Save and Apply / Settings Draft lifecycle | Pass | Pending | Clean, Dirty, Invalid, Saving, Saved, Discard and real disposable persistence |
| Startup Drift is visible and not silently repaired | Source | Pending | alter disposable platform registration, open window, inspect before repair |
| Manual Unlock Test uses saved settings | Source | Pending | make the Settings Draft dirty and confirm test is unavailable |
| cancellation remains responsive | Source | Pending | start test, cancel, scroll/navigate during cleanup |
| Close Preference, Close Choice, Direct Quit | Source | Pending | Ask/Exit/Resident/remember/cancel and tray Direct Quit |
| damaged Settings File recovery | Source | Pending | disposable invalid file, reload/reset/cancel |

## Visual and material

| Requirement | macOS | Windows | Repeatable check |
| --- | --- | --- | --- |
| stable content / structural / interactive layers | Source | Pending | new XAML page clipping, fixed Settings Draft surface and readable theme-resource content |
| macOS 26+ `NSGlassEffectView` | Source | N/A | run on macOS 26+ and inspect material |
| macOS 15 visual-effect fallback | Source | N/A | run on macOS 15 and inspect material |
| Windows WinUI `MicaBackdrop` | N/A | Pending | inspect `Window.SystemBackdrop`, active/inactive behavior and runtime fallback |
| built-in controls, Primitives and VisualState | N/A | Pending | source audit and runtime states; no custom Direct2D Management renderer |
| solid fallback | Pending | Pending | Transparency Off, High Contrast, energy saving, remote session and material failure |
| light and dark readability | Pending | Pending | password masks, errors, security copy, selection, focus and Settings Draft separation |
| icon legibility and no stale platform icons | Source | Pending | titlebar, taskbar, tray, notification, high contrast and unsupported dialog |
| no glass-on-glass content cards | Source | Pending | Overview and Automatic Unlock on stable content surfaces |

## Responsive and accessibility

| Requirement | macOS | Windows | Repeatable check |
| --- | --- | --- | --- |
| `640 x 480` | Pending | Pending | forced Compact, clipped page viewport, reachable Settings Draft commands |
| `800 x 560` | Pending | Pending | breakpoint, stacked fields, no text/button collision |
| `960 x 680` | Pending | Pending | default Overview without scrolling |
| `1120 x 720` | Pending | Pending | bounded content, Expanded sidebar and divider range |
| `1440 x 900` / high density | Pending | Pending | bounded form width, DPI-correct icons and no clipping |
| full and compact nav parity | Source | Pending | same names/order, selection, Tooltip, focus and UIA patterns |
| keyboard-only core workflow | Pending | Pending | configure, save, test, cancel, repair, close and exit |
| VoiceOver / UI Automation workflow | Pending | Pending | Accessibility Insights/UIA/Narrator across page, menu, dialog and status changes |
| enlarged text and long English stress | Pending | Pending | no overlap, clipping, inaccessible commands or font-size viewport scaling |
| focus restoration and no focus trap | Pending | Pending | ContentDialogs, flyouts, tray/menu, navigation and cancel paths |
| password absent from accessibility surfaces | Source | Pending | UIA Names, HelpText, Tooltip, notification, diagnostic copy and clipboard |

## Motion and performance

| Requirement | macOS | Windows | Repeatable check |
| --- | --- | --- | --- |
| keyboard navigation is immediate | Source | Pending | rapid navigation with keyboard |
| no decorative or long-distance page motion | Source | Pending | inspect XAML/VisualState and runtime |
| Reduced Motion / Animations Off result | Source; no custom movement | Pending | toggle system setting during runtime and repeat workflows |
| modal/transient motion remains system-owned | Source | Pending | ContentDialogs, flyouts and tray menu |
| resize, scroll, refresh, and unlock remain responsive | Source | Pending | resize/scroll/probe, Resident reopen and saved-credential cancel |
| rapid cancellation does not duplicate primary actions | Source | Pending | cancel twice, reverse navigation, inspect state |

## Security and dependency audit

| Requirement | macOS/shared | Windows | Evidence/check |
| --- | --- | --- | --- |
| approved Windows platform dependency graph is bounded | N/A | Partial Pass | pinned Windows App SDK/C++/WinRT/WIL graph, official Hybrid CRT, current staged inventory and PE dependency audit pass; license audit remains Pending |
| no managed Toolkit/CLR dependency or copied Toolkit source | N/A | Partial Pass | production PackageReference/source contract and current native PE dependency audit pass; final staged-file/license audit remains Pending |
| no screen capture/refraction shader/global hook/injection | Source on macOS | Pending | production source, staged-file and PE import audit |
| no undocumented composition API | Source on macOS | Pending | use documented WinUI/SystemBackdrop/AppWindow APIs only |
| notification and Last Result are sanitized | Source | Pending | runtime tray/notification/clipboard inspection |
| copied diagnostics exclude password | Source | Pending | runtime clipboard and UIA inspection with fictional fixture |
| CLI codes and Automatic Unlock unchanged | Pass in shared/macOS tests | Partial Pass | staged missing-credential and probe codes plus dispatch passthrough pass; real disposable saved-credential outcome matrix remains pending |
| headless commands do not initialize XAML/UI | N/A | Pass | staged process/window smoke plus pure factory dispatch contract; runtime DLL loading alone is allowed |

## Windows completion evidence template

Store new WinUI artifacts under `evidence/winui/windows/` and append one block
per run:

```text
Date:
Windows edition/build:
Machine/GPU:
Visual Studio/MSVC/Windows SDK:
Windows App SDK and NuGet versions:
Architecture/configuration:
MSBuild project and command:
CMake shared-test preset and command:
Staged directory:
Host prerequisites / clean-machine claim:
Display scaling and resolution:
Appearance/accessibility setting:
Disposable settings fixture state:
Launch mode/commands:
Test results:
Screenshot paths:
UI Automation/Narrator evidence path:
Staged-file/dependency audit path:
Result: Pass / Fail
Notes:
```

Do not change a Windows cell from Pending or Source to Pass until that block and its linked evidence exist for the WinUI build. The complete staged directory, not an isolated EXE, is the evidence subject.

## Historical Windows baseline

The following record is preserved solely to explain what the legacy Win32 implementation previously exercised. Its state is `Historical`, not `Pass` or `Partial Pass` for this revision.

```text
Date: 2026-07-29
Architecture: legacy Win32 Management Window with Direct2D/DirectWrite and DWM backdrop
Windows edition/build: Windows 11 Pro 10.0.26200, x64
Machine/GPU: NVIDIA GeForce RTX 5080 Laptop GPU plus Intel Graphics
Visual Studio/MSVC: Visual Studio 18.8.1, MSVC 19.51.36252 x64, Windows SDK 10.0.28000.0
Legacy build: CMake clion-msvc-debug/release and former Build.ps1 single-EXE path
Display scaling and resolution: 225% (DPI 216), 3840 x 2160
Recorded result at the time: Partial Pass for the legacy architecture
Current revision value: Historical only; satisfies no active Windows row
```

Historical evidence indexes:

- [legacy light material report](evidence/windows/light-225-report.tsv)
- [legacy forced-solid report](evidence/windows/forced-solid-225-report.tsv)
- [legacy runtime entry smoke](evidence/windows/runtime-entry-smoke.tsv)
- [legacy UI Automation export](evidence/windows/uia-tree-225.tsv)
- [legacy binary audit](evidence/windows/binary-audit.json)
- [legacy Debug CTest](evidence/windows/clion-msvc-debug-ctest.log)
- [legacy Release CTest](evidence/windows/clion-msvc-release-ctest.log)
- [legacy single-EXE build log](evidence/windows/build-ps1.log)
- [legacy revision-directory notice](evidence/revision/windows/README.md)

Do not rewrite or delete these files while migrating. They remain provenance for the old implementation and a behavioral comparison aid only.
