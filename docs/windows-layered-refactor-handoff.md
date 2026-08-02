# Windows Layered Refactor Handoff

> **Historical Windows verification path (2026-07-30):** 本文保留 legacy
> Win32/CMake 基线的命令与结果，不再是当前 Windows UI/build 交接。ADR-0037
> 已将 Windows app 转向 WinUI 3、MSBuild/NuGet 和 portable self-contained
> directory；当前交接见
> [Windows UI Handoff](../.scratch/liquid-glass-ui/windows-handoff.md)。不要把下文
> 的 Win32、CMake app target 或 `Build.ps1` 单 EXE 验收用于新的 WinUI `Pass`。

共享分层合同仍然有效；CMake 只继续拥有 shared modules/tests 与
macOS。本文其余内容用于解释 legacy 基线和尚未迁移的 Windows
行为，不应作为新的 Windows 实施入口。

## 2026-07-30 当前边界

- 共享源码已迁入 `domain/`、`application/`、`management/` 和
  `entrypoints/cli/`；`core/`、`opa::core` 与兼容转发头已清理。
- macOS 已完成独立 Resident Surface、Application Lifecycle、有界
  shutdown、Application-owned Last Result、capability-specific adapters
  以及 Debug/Release `5/5` tests。macOS 命令、UI 和 shutdown 路径已
  无全局 `WriteStatus`/`EnsureStorageDirectory` 依赖。
- Windows 生产程序仍保留 legacy 全局 I/O、Win32 lifecycle 和
  notification-area 实现。它们由 liquid-glass-ui issues 10、12、13、17
  和 18 在 WinUI/MSBuild 切换中处理，不应在 macOS 收口中机械删除。

## 分批状态

### 第一批：Last Result capability（实现已完成，Windows 已验证）

- Application 拥有窄接口 `LastResultStore` 和稳定码映射
  `LastResultCode`；空值明确表示尚无 Last Result，非空值只接受不超过
  256 bytes 的单行可打印 ASCII 稳定码。
- `ApplicationCore` 与 `ManagementSession` 统一执行 Last Result 读写；
  Probe、Unlock、设置保存和 Startup 修复会记录 credential-free 稳定码。
- Windows/macOS adapters 保留既有存储位置，校验普通文件与大小，并在
  同目录关闭已写入的临时文件后原子替换目标。两者支持显式测试路径。
- Win32/AppKit Management Views 从 Session state 呈现 Last Result；已移除
  会绕过或覆盖 Session 结果的重复写入，并在操作完成后刷新可见结果。
- 该批次当时保留了 `WriteStatus` 兼容入口。当前 macOS 已完成最终
  capability 注入；Windows legacy 路径仍保留它，等待 WinUI 切换。
- Interface tests 覆盖稳定码校验、Probe 映射、Core/Session 结果流和错误
  呈现；Windows adapter tests 覆盖缺失、替换、非法内容、额外换行和
  非普通文件。对应 macOS adapter tests 现已在 Debug/Release 通过。

本轮 Windows `/W4` `Build.ps1`、CMake Debug/Release 构建以及两个配置的
3 个 CTest 用例均通过。这是历史 Windows 基线；macOS 的当前复验已
在 macOS 26.5.2 arm64 完成。

### 第二批：macOS 已完成，Windows 待接续

1. macOS menu bar 已拆为独立 Resident Surface，runtime 持有
   Session/OperationHost/Lifecycle。Windows notification area 由 issue 17 接续。
2. macOS launch/CLI/startup/composition 与 ADR-0035 shutdown 已隔离；
   Windows 同 EXE 路由、Resident lifecycle 与最终切换由 issues 13、17、18 接续。
3. 共享路径/namespace 与 macOS CMake target graph 已收口。Windows
   MSBuild boundary 与 legacy CMake app removal 由 issues 12 和 18 接续。
4. macOS 自动化 Debug/Release、bundle 和非凭据 smoke 已通过；Windows
   实机以及两平台的凭据/TCC/Login Item 验收仍待人工完成。

## 验证范围

本次需要关闭以下三个待 Windows 验证分片：

- `01-settings-and-startup-management`：Settings File 加载、草稿验证、
  保存、Startup Drift 检查与修复已通过 `ManagementSession`
  执行。
- `02-probe-and-current-state`：Probe 返回语义化观察，Current State
  只有 Not Running、Locked、Unlocked、Unsupported 和 Indeterminate。
- `03-unlock-and-operation-host`：Manual Unlock Test、取消、过期结果
  和 UI 线程回送已经收口到 `ManagementSession` 与
  `WindowsManagementOperationHost`。

下列内容不应在历史 Windows 验证后标记为整体完成：

- Windows notification area 尚未从 legacy Management Window 拆成独立
  Resident Surface。
- Windows Application Lifecycle 与旧全局 I/O 兼容入口尚未完成切换。
- Windows 生产 app 的权威边界将是 ADR-0037 的 MSBuild/WinUI target，
  而不是历史 CMake application target。

当前依赖方向必须保持为：

```text
Native Presentation -> Management -> Application -> Domain
                              ^              ^
                              |              |
                    Operation Host     Platform Adapters
```

Composition Root 是选择具体 platform adapters 的唯一位置。

## 环境要求

- Windows 11 24H2，OS build 26100 或更新版本。
- Visual Studio 18，已安装 Desktop development with C++ 和 MSVC x64
  toolchain。
- CMake 3.30 或更新版本，Ninja 可用。
- x64 Developer PowerShell，或已正确选择 Visual Studio toolchain 的
  CLion terminal。
- 需要验证真实解锁流程时，安装官方稳定版 1Password，并在交互式
  用户会话中运行。

验证会修改当前用户的启动注册。Windows 的 Settings File 和 Last Result
位于可执行文件旁边；建议直接使用 CMake 的 LocalAppData 构建输出进行
验证，不要用仓库根目录中的旧 `OnePasswordAutoUnlock.exe`。

## 构建与测试

在仓库根目录执行：

```powershell
cmake --preset clion-msvc-debug
cmake --build --preset clion-msvc-debug
ctest `
  --test-dir "$env:LOCALAPPDATA/OnePasswordAutoUnlockDev/build/clion-msvc-debug" `
  --output-on-failure

cmake --preset clion-msvc-release
cmake --build --preset clion-msvc-release
ctest `
  --test-dir "$env:LOCALAPPDATA/OnePasswordAutoUnlockDev/build/clion-msvc-release" `
  --output-on-failure
```

验收条件：

- Debug 和 Release 都能以 MSVC x64 完整编译。
- 没有新的 `/W4` 警告。
- 两个配置中 `core`、`management-operation-host-windows` 与
  `settings-windows` tests 全部通过。
- Release 产物存在于：

```text
%LOCALAPPDATA%\OnePasswordAutoUnlockDev\build\clion-msvc-release\bin\OnePasswordAutoUnlock.exe
```

### `Build.ps1` 状态

`Build.ps1` 的 source list 已追平当前 Windows production sources，本轮
`/W4` 构建也已通过。它仍是手工维护的兼容入口，不表达 module ownership
或 target 依赖；CMake target graph 才是权威分层边界。后续新增、移动或
删除 production source 时，仍需同步该脚本，直到第二批决定保留或移除它。

## 命令模式冒烟

先指向 Release 产物：

```powershell
$Bin = Join-Path `
  $env:LOCALAPPDATA `
  'OnePasswordAutoUnlockDev\build\clion-msvc-release\bin\OnePasswordAutoUnlock.exe'

Test-Path -LiteralPath $Bin -PathType Leaf
```

逐项验证下表。`probe`、`test` 和 `autounlock` 完成后记录
`$LASTEXITCODE` 以及可执行文件旁边 `last-status.txt` 的稳定状态码。

| 命令 | 执行 | 预期结果 |
| --- | --- | --- |
| `gui` | `& $Bin gui` | 打开或唤醒 Management Window，不自动提交密码。 |
| `setup` | `& $Bin setup` | 打开窗口并定位到密码输入。 |
| `tray` | `& $Bin tray` | 进入 Resident Mode，通知区图标可唤醒窗口。 |
| `startup` | `& $Bin startup` | 按 Login Unlock 与 Resident Startup 设置执行共享 `LaunchPlan`。 |
| `probe` | `& $Bin probe` | 不打开窗口，写入当前检测结果和稳定退出码。 |
| `test` | `& $Bin test --timeout 30` | 执行 Manual Unlock Test 命令路径。 |
| `autounlock` | `& $Bin autounlock --timeout 90` | 执行一次 Automatic Unlock，不打开管理窗口。 |

Windows 历史上支持命令大小写不敏感；再用 `& $Bin GUI` 和
`& $Bin PROBE` 各验证一次。未知命令应写入 `invalid_command` 并以
`64` 退出。

## Management Window 冒烟

| 场景 | 操作 | 通过条件 |
| --- | --- | --- |
| Settings load | 用正常、缺失和损坏的 Settings File 分别启动。 | 正常值正确呈现；缺失/损坏不被静默覆盖，恢复入口可用。 |
| Settings save | 修改密码、两个启动开关、延迟、超时和 Close Preference 后保存。 | 重启后持久值一致；草稿只在保存成功后成为已保存状态。 |
| Startup Drift | 分别创建“设置要求启动但注册缺失”与“设置不要求启动但注册残留”。 | 检查会呈现 Startup Drift；“修复启动项”后再检查恢复一致。 |
| Current State | 分别观察 1Password 未运行、已锁定、已解锁、不支持目标和多义目标。 | 只呈现五个语义值；多义是 Indeterminate 的原因，不是第六个状态。 |
| Manual Unlock Test | 在已保存设置下手动执行解锁。 | 运行期按钮状态正确；成功、已解锁或错误结果通过 Session effect 更新 UI。 |
| Cancel | 在解锁等待期间取消，随后立即再执行一次 Probe 或 Unlock。 | 第一次操作返回 cancelled；过期 completion 不覆盖后一次结果，UI 不卡死。 |
| Resident reopen | 关闭窗口时选择继续驻留，再通过通知区图标打开。 | Management Window 被重新显示，草稿和当前运行状态正确。 |
| Direct Quit | 分别从窗口命令和通知区退出。 | 直接终止应用，不读取 Close Preference，不再弹 Close Choice。 |

Startup 还需要实测四种组合：

| Login Unlock | Resident Startup | 预期登录行为 |
| --- | --- | --- |
| 关 | 关 | 不注册当前用户启动项。 |
| 开 | 关 | 延迟后 Automatic Unlock 一次，然后退出。 |
| 关 | 开 | 只进入 Resident Mode。 |
| 开 | 开 | 延迟后 Automatic Unlock，然后保持 Resident Mode。 |

## Windows 专项检查

1. 确认 `WindowsManagementOperationHost` 通过 `WM_APP + 6` 把 completion
   回送到创建 Management Window 的 UI 线程。Probe/Unlock 期间移动窗口、
   切换页面和重绘不应出现跨线程 UI 异常。
2. 连续执行 Probe，在 Probe 期间关闭 Management Window，并在 Unlock
   期间取消/关闭。销毁应请求停止、等待 worker 结束并忽略已失效的
   completion。
3. 确认 Manual Unlock Test 每次在 operation worker 上创建并销毁
   COM apartment 与 `IUIAutomation`，不复用 UI 线程上的 UI Automation 对象。
4. 验证 Windows 命令仍大小写不敏感，且七个受支持命令的语义与退出码
   保持不变。
5. 检查 UI、Last Result、`last-status.txt`、通知与 diagnostics；任何
   View State、effect 或诊断文本都不得包含保存密码的字节。
6. 确认只有官方稳定版 1Password 的唯一受支持主锁定窗口才能接收密码；
   多进程、多窗口、多密码字段或目标变更必须拒绝提交。

## 结果回填

把结果追加到
`.scratch/layered-architecture-refactor/issues/01-03` 对应 issue 的
`## Comments`：

```text
- YYYY-MM-DD: Windows 11 <version/build>, Visual Studio 18 <version>,
  MSVC x64 <version>. Debug/Release build: PASS|FAIL; Debug/Release tests:
  PASS|FAIL; Management Window smoke: PASS|FAIL; CLI/startup/resident smoke:
  PASS|FAIL. Warnings or failures: <none or exact details>.
```

只有当 Debug/Release、tests 和相关原生冒烟均通过时，才能将 issues
01–03 从 `ready-for-human` 移出。如果任一项失败，保留该状态并写入完整
命令、错误输出、OS/MSVC 版本和复现条件。
