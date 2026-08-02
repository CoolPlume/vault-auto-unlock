# Integrate and verify the Windows GUI build

Status: wontfix

Spec: [../spec.md](../spec.md)

## Work

- 改为 Windows GUI 子系统并更新入口、CMake、Build.ps1、manifest 和 README。
- 保持 macOS 构建源和命令行为隔离。
- 增加可自动运行的设置/启动逻辑测试。
- 完成 Debug/Release 构建和非破坏性运行验证。

## Acceptance

- 两条 Windows 构建路径成功。
- 自动化测试成功。
- 不读取、输出或覆盖真实密码。

## Comments

- 2026-07-29 first-batch verification: `Build.ps1` `/W4`, CMake MSVC
  Debug/Release, and all three CTest cases pass. The CMake settings test now
  exercises the Windows Last Result adapter. Full Management Window,
  CLI/startup, Resident Mode, and real Unlock smoke remain in the second batch.
- 2026-07-30: Historical CMake/Win32 integration ticket. MSBuild delivery,
  cut-over, and current cross-platform verification are owned by
  liquid-glass-ui issues 12, 18, and 10.
