# Integrate Resident Mode and Windows peripheral surfaces

Status: ready-for-agent

Depends on: 16

Spec: [../spec.md](../spec.md)

## Work

- 将 Resident Mode 生命周期接入同一个 WinUI application host：Resident Startup
  可在不显示 Management Window 的情况下初始化 host、tray 和后台 session；tray
  open、notification action 或后续 manual open 复用该进程和 window，不启动第二个
  第一方 EXE。
- 优先使用 Windows App SDK `AppInstance`/AppLifecycle 的受支持 single-instance
  registration 与 activation redirection，将命令/activation 转成 13 的 entry intent
  并投递到 UI dispatcher。只有该 API 无法覆盖的最小窗口/消息需求才保留 Win32。
- 继续使用成熟系统能力实现外设：`Shell_NotifyIcon` 隔离在 message-only HWND seam，
  并保留现有经过验证的、已净化的后台通知路径。只有 Windows App SDK App
  Notifications 在 unpackaged self-contained 部署中不要求 package identity 或额外
  MSIX 依赖且能完整替代既有合同时才另行采用；不得自绘 tray 或通知 UI。
- 保留现有 Startup Registration、Last Result store 和 trusted 1Password UI
  Automation/unlock adapter。Login Unlock-only startup 继续走 headless 路径；
  Resident Startup 才初始化 UI host，二者不能因迁移合并成相同可见行为。
- 使用 AppWindow/最小 HWND interop 保存与恢复 placement，处理 DPI、工作区、显示器
  移除和多显示器；所有 placement/sidebar preference 写入继续遵守 07 的 Settings Draft 隔离。
- 完成 close flow：关闭按钮按保存的 Close Preference 决定退出或留在 Resident；
  dirty/invalid Settings Draft、运行中操作、dialog、direct quit、OS shutdown 和 tray Exit 都有
  唯一所有者并遵守取消/保存选择，不出现隐藏但无法退出的进程。
- 实现 ADR-0035 的 WinUI Application Lifecycle：exit 一经确认就立即移除
  Management Window、tray 和 notification surfaces 并拒绝 reopen/activation，
  然后通过 issue 14 的异步 drain seam 发起一次幂等 shutdown。正常清理最多等待
  两秒；超时后 best-effort 只记录不含敏感信息的 `shutdown_timeout`，并在不进入
  blocking worker destructor 的情况下结束进程。Headless commands 保持同步退出。
- 保留 unsupported-OS 的 pre-XAML TaskDialog、manifest/icon、`asInvoker` 和
  Per-Monitor V2 DPI。Win32 seam 应集中封装，不允许 legacy `WindowState` 或
  Direct2D Management renderer 通过外设整合重新进入新 View。

## Acceptance

- manual open、`gui`、`setup`、Resident Startup、tray reopen、第二次 activation、
  Login Unlock-only 和 automation commands 的进程数、窗口可见性、destination 与
  exit behavior 都符合命令矩阵；所有模式使用同一个第一方 EXE binary，UI-hosted
  activation 最多保留一个长期 UI process，同时不禁止独立 headless 命令短暂运行。
- AppInstance redirection 在窗口显示、隐藏、最小化和 dialog 打开时均能可靠激活或
  排队，不丢 entry intent、不创建第二个 `ManagementSession`、不在后台线程访问 UI。
- tray add/update/remove、Explorer restart、后台通知投递（以及所选 API 支持时的
  activation）、startup drift、close choice、direct quit 与 OS shutdown 均有可重复
  测试；退出后不残留 icon 或后台进程。
- Close Choice Exit、Direct Quit 和 Login Unlock 后由 lifecycle 托管的 exit 在确认
  后立即移除 surfaces 并拒绝 reopen；idle 与 in-flight Probe/Unlock 都在两秒加少量
  test scheduling margin 内结束。non-cooperative worker 命中 deadline 时只留下
  `shutdown_timeout`，进程仍非阻塞退出；重复 quit/shutdown 不启动第二套流程。
- Resident Startup 关闭时，Login Unlock-only 不初始化 XAML/UI；Resident Startup
  启用时，`startup` 可隐藏启动 UI host，并由 tray 打开完整 WinUI Management
  Window。两条路径的组合仍只执行一次请求的 Automatic Unlock。
- placement 在 100%-200% DPI、多显示器和工作区变化后恢复到可见区域；保存失败
  不丢 Settings Draft，也不改变 startup/close preference。
- Windows-specific dependency audit 只保留有记录的必要 seams：settings/startup/
  Last Result、trusted 1Password adapter、tray message-only HWND、pre-XAML
  TaskDialog、manifest/icon/DPI 与最小 HWND/AppWindow interop。

## Comments

- 2026-07-30: Prefer supported Windows App SDK lifecycle and notification APIs
  where they satisfy unpackaged self-contained deployment; retain Win32 only
  for capabilities without a supported equivalent.
- 2026-07-31: Production wiring now includes the Resident Surface, early
  `AppInstance` activation routing, one-shot Login Unlock queue, transactional
  Resident reopen, placement/DPI persistence, close/direct-quit ownership,
  confirmed OS-shutdown handling, and a two-second bounded shutdown watchdog.
  Debug/Release MSBuild, all 11 non-visible CTest tests in each configuration,
  artifact audit, and a disposable Release `headless-smoke` passed on Windows
  11 25H2 build 26200.8973. See
  [resident-lifecycle-25h2.md](../evidence/winui/windows/resident-lifecycle-25h2.md).
  Visible WinUI, notification-area, notification, reopen, UIA, Close Choice,
  Direct Quit, and OS-shutdown runtime exercises remain Pending under the active
  foreground-focus constraint, so this issue remains `ready-for-agent`.
