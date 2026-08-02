# Establish the official MSBuild delivery for the Windows application

Status: ready-for-human

Depends on: 11

Spec: [../spec.md](../spec.md)

## Work

- 为 Windows production application 建立受版本控制的 Visual Studio solution
  与 C++ `.vcxproj`。项目使用官方 Windows App SDK NuGet 包、C++/WinRT XAML
  工具和 WIL；它取代 CMake 作为 Windows app 的规范构建入口。
- CMake 继续负责共享 Core、共享测试以及 macOS，不删除或复制这些目标。Windows
  `.vcxproj` 应直接消费现有 Core/management 源码或一个明确的共享库边界，禁止
  创建第二套业务逻辑、设置模型或命令分派实现。
- 将所有 Windows NuGet 版本固定在一个仓库级版本来源，并提交 NuGet lock file；
  restore 使用 locked mode，依赖变化必须形成可审查 diff。不得使用浮动版本或依赖
  开发机 package cache 才能成功。
- 配置 unpackaged self-contained C++ 交付，包括
  `WindowsPackageType=None`、`WindowsAppSDKSelfContained=true`、官方 Hybrid
  CRT props、x64 Debug/Release、GUI subsystem、现有 manifest、icon、`asInvoker`
  与 Per-Monitor V2 DPI。
- 更新 `Build.ps1`，使其按明确阶段定位 MSBuild、验证 C++ WinUI component、执行
  NuGet restore、构建 solution、运行相关测试并 staging 完整目录。脚本不得只复制
  EXE，也不得从用户 NuGet cache 拼出不可追踪的最终产物。
- staging 阶段使用 MSBuild/NuGet 产物清单或结构化复制规则，包含 EXE、DLL、PRI、
  XAML/resources、CRT 与 Windows App SDK 文件；先清理本次专用 staging 目标，再
  验证没有旧构建残留。本任务不增加 installer，只建立可复制、验证和运行的
  portable 完整目录。
- 明确开发者入口和 CI 入口：Windows app 使用 solution/`Build.ps1`；Core tests
  可继续使用 CMake。迁移完成前旧 CMake app target 可暂时保留，但不得被文档或
  CI 误称为新的规范 WinUI 构建。

## Acceptance

- 空 NuGet cache 或全新 clone 状态下，单一文档化命令可 restore 并构建 x64
  Debug/Release；第二次 locked restore 不修改 lock file。
- Windows App SDK、C++/WinRT、WIL 和 Hybrid CRT 的版本只有一个规范来源，所有
  PackageReference 均被锁定；审计不存在浮动版本、手工下载 DLL 或未记录二进制。
- `Build.ps1` 在 MSBuild、所需 Windows SDK、C++ WinUI component 或 NuGet
  restore 不可用时快速失败并给出修复提示；成功时输出可直接复制的完整目录。
- staging 目录在移除开发机环境变量和全局 runtime 假设后仍包含 11 验证出的全部
  文件；只有一个第一方 GUI-subsystem EXE，但不声称整个产物只有一个文件。
- 共享 Core/tests 的 CMake 路径继续通过，macOS 构建合同不变；Windows production
  app 的规范入口、输出目录和 package restore 方式在构建文档中唯一且无歧义。

## Comments

- 2026-07-30: This is a build-system migration, not the WinUI feature
  implementation. Keep the old app target only until issue 18 cuts over.
- 2026-07-31: The production solution/project, centrally pinned locked NuGet
  restore, unpackaged self-contained staging, payload audit, and documented
  `Build.ps1` entry are implemented. On Windows 11 25H2 build `26200.8894`,
  Debug and Release x64 passed the production MSBuild restore/build/stage path
  with `-SkipSharedTests`; the staged Release headless and UI smokes passed,
  and the existing Debug/Release CMake caches passed `8/8` tests. The default
  complete `Build.ps1` command is not claimed as passing because a fresh CMake
  generate is blocked by the cloud-backed workspace leaving
  `domain/settings.h` unhydrated. See
  [msbuild-delivery-25h2.md](../evidence/revision/windows/msbuild-delivery-25h2.md).
  The agent-owned implementation is complete, so this ticket is now
  `ready-for-human` for the remaining environment-bound confirmation.
- 2026-07-31 follow-up: Restarting DriveFS restored hydration, so the earlier
  fresh-CMake blocker no longer applies. The canonical
  `Build.ps1 -Configuration Both` command completed without
  `-SkipSharedTests`: locked restore, Debug and Release x64 production builds,
  fresh CMake configure/build, `7/7` CTest tests in each configuration, Release
  staging, and payload audit all passed on build `26200.8894`. Smart App
  Control briefly rejected unsigned test/application processes with Win32
  `4551`, then allowed the unchanged artifact without any security-policy
  modification; final tests and staged runtime smoke passed. The initial
  blocker remains historical context in the evidence rather than being erased.
