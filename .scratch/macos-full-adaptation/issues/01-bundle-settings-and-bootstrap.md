# Build the macOS Bundle, Settings Store, and Bootstrap

Status: ready-for-human

Spec: [../spec.md](../spec.md)

## Work

- 完成 arm64/macOS 15 AppKit bundle 元数据和稳定 Bundle ID。
- 实现仓库 `settings.ini` 优先、Legacy Password File 回退的一次性 Settings Bootstrap。
- 保持原子写入、`0600` 权限、损坏保护和 Last Result 路径。
- 添加 macOS 设置存储与 Bootstrap 合同测试。

## Acceptance

- 首次迁移完整设置且不修改源文件。
- 目标文件存在后永不再次读取迁移源。
- 无效源不会创建或覆盖目标 Settings File。
- Bundle 元数据可通过系统工具验证。

## Comments

- 2026-07-28：已实现 arm64/macOS 15 bundle、固定 Bundle ID、完整
  `settings.ini` 优先的一次性 Bootstrap、原子写入与 `0600` 权限。
- Debug/Release 的 Core 与 macOS settings 合同测试均通过；最终安装包元数据
  已由 `codesign`、`file` 和 Info.plist 工具验证，待人工复核。
