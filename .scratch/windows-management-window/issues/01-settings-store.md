# Implement the Windows Settings File

Status: wontfix

Spec: [../spec.md](../spec.md)

## Work

- 实现严格、可诊断的 `settings.ini` 读取和原子写入。
- 保存密码、两个登录行为、时间参数、Close Preference 和窗口位置。
- 将 Windows Last Result 移到 EXE 同目录，同时保持 macOS 现有行为。
- 添加解析、默认值、损坏保护和往返测试。

## Acceptance

- 密码 UTF-8 内容可无损往返且不会出现在错误文本中。
- 无效字段返回具体错误且不会覆盖原文件。
- 默认值和范围校验符合 spec。

## Comments

- 2026-07-29 first-batch update: Added a Windows `LastResultStore` adapter for
  the existing EXE-adjacent `last-status.txt`, with stable-code validation,
  regular-file/size checks, flush plus atomic replacement, and isolated path
  tests for missing, replacement, invalid, and non-regular files.
- 2026-07-30: Historical ticket. The Settings File behavior remains a retained
  platform service, but all remaining Windows migration and acceptance work is
  owned by liquid-glass-ui issues 11-18 and 10.
