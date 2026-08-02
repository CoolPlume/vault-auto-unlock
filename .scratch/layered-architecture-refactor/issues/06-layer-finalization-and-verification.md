# Finalize Layer Enforcement and Cross-platform Verification

Status: ready-for-human

Spec: [../spec.md](../spec.md)

## Work

- 完成 Domain、Application、Management、CLI、platform adapters、native
  presentation 以及共享 Core/tests 与 macOS 的 CMake targets；Windows app 的
  MSBuild boundary 和 legacy CMake app removal 由 liquid-glass-ui issues 12 和
  18 负责。
- 移除 `core/`、`opa::core`、兼容转发头、未引用的根目录文件与重复 platform implementation。
- 删除已被 module interface tests 替代的浅层测试，并完成共享与 macOS
  构建/冒烟验证；当前跨平台 runtime acceptance 由 liquid-glass-ui issue 10
  汇总。

## Acceptance

- CMake shared target graph 能阻止 Core/Application 反向依赖平台或
  Presentation；Windows MSBuild app boundary 的同一约束由 liquid-glass-ui
  issues 12 和 18 验收。
- 源码路径、namespace 和 target 拥有权一致。
- macOS Debug/Release 构建、测试及指定冒烟流程全部通过；Windows 结果由
  liquid-glass-ui issue 10 汇总。

## Comments

- 2026-07-29 second-batch scope: move the remaining `core/` paths and
  `opa::core` namespace, remove compatibility/global I/O entry points, make
  CMake targets authoritative for every module, and complete macOS plus
  Windows native/CLI/startup/Resident Mode verification. First-batch Windows
  Debug/Release and all three CTest cases pass; this issue remains
  `ready-for-agent`.
- 2026-07-30: CMake remains authoritative for shared Core/tests and macOS, not
  the Windows production application. Liquid-glass-ui issues 12 and 18 own the
  MSBuild app boundary and removal of the legacy CMake Windows app target;
  issue 10 owns current cross-platform runtime acceptance.
- 2026-07-30 macOS/shared finalization: removed `core/`, `opa::core`, obsolete
  forwarding/global macOS I/O entry points, the duplicate root process
  verifier, and broad `application_services_macos.*`. Sources now live in
  `domain`, `application`, `management`, `entrypoints/cli`, `platform/macos`,
  and `app/macos` with matching namespaces. Settings, Last Result, Startup
  Registration, Operation Gate, Accessibility Authorization, Unlock,
  Operation Host, layout, Resident Surface, command runtime, application
  runtime, Management Window, and native application each have explicit
  CMake ownership; every macOS production `.cpp`/`.mm` occurs exactly once.
- 2026-07-30 build evidence: macOS 26.5.2 arm64, AppleClang 21.0.0, CMake
  4.4.1, Ninja 1.13.2. Fresh configure plus clean Debug and Release builds
  completed without warnings. Both configurations passed `5/5`: `core`,
  `management-layout-macos`, `management-operation-host-macos`,
  `resident-surface-macos`, and `settings-macos`.
- 2026-07-30 release evidence: installed
  `/Applications/OnePasswordAutoUnlock.app` is bundle ID
  `com.ziruo.onepasswordautounlock`, one arm64 executable with deployment
  target 15.0, no nested app/XPC helper, ad-hoc signed and valid under
  `codesign --verify --deep --strict`. `otool -L` reports system-only
  `/System/Library` and `/usr/lib` dependencies. Invalid-command, headless
  Probe, Manual Open, setup focus, cold Resident Mode, same-process reopen,
  and Direct Quit smoke passed on macOS 26.
- 2026-07-30 human/cross-platform acceptance remains `Pending`: TCC and Login
  Item system changes, real logout, credential-bound Unlock/Cancel,
  notifications, VoiceOver, and macOS 15 runtime fallback require a person;
  Windows WinUI/MSBuild/runtime work is owned by liquid-glass-ui issues 10,
  12, 13, 17, and 18. This issue is therefore `ready-for-human` rather than a
  cross-platform Pass.
