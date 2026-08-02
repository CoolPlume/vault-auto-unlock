# Harden the macOS 1Password Unlock Target

Status: ready-for-human

Spec: [../spec.md](../spec.md)

## Work

- 保留并测试官方 Bundle ID 与 Team ID 签名验证。
- 识别主应用 Supported Lock Window，而非仅统计安全文本框。
- 排除登录、首次设置、更新、Quick Access、授权和歧义上下文。
- 提交前重新验证进程、窗口和元素，并保持一次性 Window Request。

## Acceptance

- 只有唯一、受信任且受支持的主锁定窗口会收到密码。
- 任一身份、窗口或元素变化都会拒绝提交。
- 中文和英文主锁定窗口的结构识别不依赖单一按钮文案。
- 锁定、已解锁、未运行、歧义和不支持状态均有稳定结果。

## Comments

- 2026-07-28：已限定官方稳定版 Bundle ID `com.1password.1password` 与 Team ID
  `2BUA8C4S2C`，并对唯一精确主锁定窗口、单一字段和元素身份执行提交前复核。
- 真实验证覆盖已解锁、锁定、窗口关闭后重新请求及焦点恢复。诊断发现窗口重开时
  可能出现 Temporarily Unavailable Lock Target；新增一次性严格恢复动作与所有
  终止路径的 Unlock Attempt Cleanup，秒级回归测试和两次原始场景复测均通过。
