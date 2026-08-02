# Build, Install, and Verify the Local macOS Application

Status: ready-for-human

Spec: [../spec.md](../spec.md)

## Work

- 配置可重复的 Debug、Release、测试、安装和 ad-hoc 签名流程。
- 安装到固定 `/Applications` 路径并验证 bundle、架构与签名。
- 完成 AppKit、菜单栏、设置迁移、命令模式与真实 1Password 解锁验证。
- 验证 `SMAppService` 注册状态；记录需要用户批准或注销的剩余步骤。

## Acceptance

- Core 与 macOS adapter 测试全部通过。
- 安装应用能获得 Accessibility 授权并完成真实 Manual Unlock。
- ad-hoc 签名下 `SMAppService` 注册与状态检查实际成功，否则明确阻塞于签名身份。
- 仅将真实注销后的四态启动保留给用户最终验证。

## Comments

- 2026-07-28：Debug 与 Release 均完成 clean build，Core/macOS settings 测试
  全通过且无新增警告；最终 app 已安装到 `/Applications`，验证为 arm64、
  macOS 15、固定 Bundle ID 及有效 ad-hoc 签名。
- Accessibility 旧条目已按用户要求删除，并从固定安装路径重新添加；应用自检为
  已授权，真实解锁成功。`SMAppService` 注册、状态读取、startup Resident Mode
  和注销恢复均已实测。
- 本机自动化范围已完成；只剩用户实际注销后按四种开关组合执行最终验收。
