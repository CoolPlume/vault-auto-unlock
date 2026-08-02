# Layered Architecture Refactor

> **Windows architecture update (2026-07-30):** The shared layering contract
> remains active. ADR-0037 replaces the Win32 View, Win32 completion queue, and
> CMake Windows application target with WinUI 3, a DispatcherQueue adapter, and
> an MSBuild application project. CMake remains authoritative for shared
> Core/tests and macOS.

## Goal

在不改变产品行为的前提下，把现有共享 Core 与两个原生平台实现重构为由构建图强制的分层架构，并让 WinUI 3/AppKit Management Window 通过同一个深的 `ManagementSession` interface 复用产品行为。

## Compatibility Contract

- 保留现有 Management Window、Resident Mode、Automatic Unlock、Login Unlock 与 Resident Startup 行为。
- 保留 CLI 命令、退出码、Last Result 稳定码、Settings File 格式和存储位置。
- 保留原生 WinUI 3/AppKit 控件、布局、对话框、线程调度与系统集成。
- 共享 Core 与 macOS 不引入新的 production dependency；Windows 只使用 ADR-0037 批准并锁定的 Windows App SDK、C++/WinRT、WIL 与官方运行时依赖。跨平台 UI toolkit、协程 runtime 与 Credential-at-Rest Protection 仍不在本 refactor 范围内。

## Target Dependency Rule

```text
Native Presentation -> Management -> Application -> Domain
                              ^              ^
                              |              |
                    Operation Host     Platform Adapters

Composition Root is the only place that selects concrete adapters.
```

- `Domain` 只容纳产品值、规则与不变量。
- `Application` 拥有 use cases 及其 capability interfaces。
- `Management` 通过 typed intents、不可变 View State 与 typed effects 呈现管理流程。
- Platform Adapters 按 Settings、Startup、Unlock 等能力组织，不使用通用平台接口。
- Management Window、Resident Surface 与 Application Lifecycle 是独立的原生 modules。

## Shared Management Seam

- WinUI 3 与 AppKit Views 仅通过 `ManagementSession` 执行管理行为。
- Session 在 UI 线程访问，并处理 Settings Draft、保存、Startup Drift、Probe、Unlock、取消、Close Choice 与过期结果。
- `ManagementOperationHost` adapters 分别使用 WinUI `DispatcherQueue` 与 macOS main queue 完成后台任务的启动、取消、回送与销毁等待。
- View State、普通 effects、diagnostics、Last Result 和通知不得包含密码字节。

## Domain Outcomes

- Current State 只有 Not Running、Locked、Unlocked、Unsupported 与 Indeterminate。Ambiguous 是 Indeterminate 的原因，未评估与评估失败是操作状态。
- Unlock adapter 返回语义化 Current State、target readiness 和 indeterminate reason；原始进程、窗口与字段计数仅作 diagnostics。
- Last Result 是 management、launch、startup、detection 或 Automatic Unlock 最近的可报告结果，通过 Application 拥有的 `LastResultStore` 持久化。

## Source Layout

```text
domain/                 opa::domain
application/            opa::application
management/             opa::management
entrypoints/cli/         opa::cli
platform/windows/        opa::windows
platform/macos/          opa::macos
app/                     Composition Roots
```

capability interface 由调用它的 module 拥有并就近放置。最终删除宽泛的 `core/`、`opa::core` 和不受控的全局 I/O helpers。

## Migration

1. Settings 加载、Settings Draft 校验、保存与 Startup Drift。
2. Probe 与 Current State 语义化。
3. Manual Unlock Test、取消、Operation Host 与结果通知。
4. Close Choice、Resident Mode、Direct Quit 与 Resident Surface。
5. 共享 Launch planning 与平台 Application Lifecycle。
6. 收紧共享 Core/tests 与 macOS 的 CMake targets 以及 Windows app 的 MSBuild target，删除旧路径、重复文件与已被 interface tests 替代的浅层测试。

## Acceptance

- 每个分片从新 module interface 验证可观察行为，不测试内部调用顺序。
- macOS AppleClang Debug/Release 构建与测试通过，且无新警告。
- Windows MSVC shared tests 与 MSBuild WinUI Debug/Release 构建通过，且无新警告。
- WinUI 3 与 AppKit 分别通过 Management Window、CLI、startup 与 Resident Mode 冒烟验证。
- 没有 Native Presentation 直接协调 Settings Store、Startup Registration、Unlock Platform 或 Last Result 文件。
- 未获得 MSVC 与 Windows 实机验证的分片只能标记为待跨平台验证。

## Decisions

- [ADR-0034](../../docs/adr/0034-route-native-management-views-through-a-shared-session.md)
- [ADR-0037](../../docs/adr/0037-adopt-winui-3-for-windows-management.md)
- [Domain glossary](../../CONTEXT.md)
