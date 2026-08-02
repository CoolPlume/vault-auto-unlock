# Adaptive Liquid Glass UI Wireframes

Status: low-fidelity reference

These wireframes define hierarchy, grouping, stable dimensions, and responsive behavior. They do not prescribe exact pixels, platform glyph artwork, or custom-drawn replacements for standard native controls.

## Legend

```text
▓  structural glass: sidebar, titlebar, stable tool region
░  interactive glass: selected item, primary action, transient feedback
·  content layer: near-solid, readable, unframed content
[ ] command or field
( ) radio-like choice shown only where the native control requires it
```

Content sections are not floating cards. Rules and whitespace indicate grouping; only Modal, Toast, and genuinely framed tools receive a contained surface.

## Full Window Shell

```text
┌───────────────────────┬──────────────────────────────────────────────────────┐
│▓ native controls [≪]  │▓ drag region                  [Refresh] [Win controls]│
│▓                      │·                                                     │
│▓ app icon  自动解锁   │·  Destination title                                 │
│▓                      │·  Short, task-specific supporting sentence          │
│░ ◉ 概览               │·                                                     │
│▓   设置               │·  Page content                                       │
│▓ ◇ 自动解锁           │·                                                     │
│▓ ◇ 驻留模式           │·                                                     │
│▓                      │·                                                     │
│▓                      │·                                                     │
│▓ ◇ 诊断与维护         │·                                                     │
│▓                      │·                                                     │
├───────────────────────┴──────────────────────────────────────────────────────┤
│░  Unsaved changes                            [Discard]  [Save and apply]      │
└──────────────────────────────────────────────────────────────────────────────┘
```

- On macOS, the native traffic lights occupy the top-left Sidebar region. On Windows, native caption commands remain at the top-right and retain Snap Layout. There is no separate opaque title strip or duplicate product title.
- The titlebar and sidebar form one structural glass layer. `[≪]` switches between Expanded and Compact; the vertical divider can also resize only the Expanded form.
- Expanded width is constrained to roughly `200-300` logical units. Reaching the minimum does not collapse it; Compact is entered only through the explicit pane command.
- The product identity appears once in the Expanded Sidebar. About and third-party information live in the platform application menu or About window, not as a fifth destination.
- The content layer is continuous. It does not become a grid of translucent cards.
- The unsaved action bar has reserved height. It can become visually quiet when the Settings Draft is clean, but must not push page content when it appears.
- `Refresh` is an icon command with Tooltip and accessible name. It does not compete with the contextual primary action.

The page-specific wireframes below abbreviate the Sidebar to leave room for content. The Full Window Shell above is authoritative for the pane command, “设置” group label, integrated titlebar, draggable divider, product identity, and bottom-pinned diagnostics placement.

## Sidebar Interaction States

```text
Expanded, user-resizable:       Compact, fixed:

┌───────────────────────┐       ┌──────┐
│ native controls [≪]  ↔│       │  [≫] │
│ app icon  自动解锁    ↔│       │  app │
│ ◉ 概览                ↔│       │  ◉   │
│   设置                ↔│       │  ◇   │
│ ◇ 自动解锁            ↔│       │  ◇   │
│ ◇ 驻留模式            ↔│       │      │
│                       ↔│       │      │
│ ◇ 诊断与维护          ↔│       │  ◇   │
└───────────────────────┘       └──────┘
       about 200-300               about 64
```

- Clicking the pane command is the only voluntary way to change Expanded versus Compact.
- Dragging tracks the pointer `1:1`, changes only Expanded width, has no inertia, and remembers the last legal Expanded width.
- A constrained window may temporarily show Compact. Widening restores the saved form and width.
- Every icon retains Tooltip, accessible name, selected state, focus indication, and the same command order in both forms.

## Overview: Ready

```text
┌───────────────────┬──────────────────────────────────────────────────────────┐
│▓ Sidebar          │·  概览                                                   │
│░  ◉ 概览          │·  自动解锁已就绪                                         │
│▓  ◇ 自动解锁      │·  登录后将按当前设置处理 1Password。                     │
│▓  ◇ 驻留模式      │·                                  ░[手动解锁测试]       │
│▓                  │·                                                         │
│▓  ◇ 诊断与维护    │·  1Password                                             │
│▓                  │·  ● 已解锁                              [details chevron]│
│▓                  │·  ─────────────────────────────────────────────────────  │
│▓                  │·  登录行为                                               │
│▓                  │·  ● 自动解锁开启 · 驻留模式开启          [details]       │
│▓                  │·  ─────────────────────────────────────────────────────  │
│▓                  │·  凭据与权限                                             │
│▓                  │·  ○ 密码已保存，本地未受静态保护         [details]       │
│▓                  │·                                                         │
│▓                  │·  最近结果                                               │
│▓                  │·  解锁成功 · 本次会话                                    │
└───────────────────┴──────────────────────────────────────────────────────────┘
```

The overall conclusion is compact, not a Hero. Status rows remain independently understandable and do not collapse into a score.

## Overview: Needs Attention

```text
┌───────────────────┬──────────────────────────────────────────────────────────┐
│▓ Sidebar          │·  概览                                                   │
│░  ◉ 概览          │·  登录项需要修复                                         │
│▓  ◇ 自动解锁      │·  保存的登录行为与系统当前注册状态不一致。               │
│▓  ◇ 驻留模式      │·                                      ░[修复登录项]     │
│▓                  │·                                                         │
│▓  ◇ 诊断与维护    │·  1Password                                             │
│▓                  │·  ● 已锁定，可尝试解锁                                   │
│▓                  │·  ─────────────────────────────────────────────────────  │
│▓                  │·  登录行为                                               │
│▓                  │·  ! Startup Drift                         [details]       │
│▓                  │·  ─────────────────────────────────────────────────────  │
│▓                  │·  凭据与权限                                             │
│▓                  │·  ● 已就绪                                               │
│▓                  │·                                                         │
│▓                  │·  最近结果                                               │
│▓                  │·  登录项未同步 · 今天 09:42                              │
└───────────────────┴──────────────────────────────────────────────────────────┘
```

Only the highest-priority actionable condition owns the primary button. Lower-priority information remains visible without gaining another prominent button.

## First Configuration

```text
┌───────────────────┬──────────────────────────────────────────────────────────┐
│▓ Sidebar          │·  概览                                                   │
│░  ◉ 概览          │·  完成自动解锁设置                                       │
│▓  ◇ 自动解锁      │·  进度由真实保存状态决定，可以随时离开并返回。           │
│▓  ◇ 驻留模式      │·                                          ░[设置密码]   │
│▓                  │·                                                         │
│▓  ◇ 诊断与维护    │·  ○  设置并保存密码                                      │
│▓                  │·  ○  授予辅助功能权限          macOS only                │
│▓                  │·  ○  选择登录行为                                        │
│▓                  │·  ○  保存并应用                                          │
│▓                  │·  ○  执行手动解锁测试                                    │
│▓                  │·                                                         │
│▓                  │·  关于此工具                                             │
│▓                  │·  独立第三方工具，与 1Password / AgileBits 无隶属关系。  │
└───────────────────┴──────────────────────────────────────────────────────────┘
```

There is no welcome carousel, modal wizard, celebration, or hidden navigation. At compact widths the visible sidebar becomes the same accessible icon rail shown below. On Windows, the Accessibility step is omitted and the remaining rows close the gap naturally.

The checklist has no persisted onboarding progress. Password, Accessibility, Settings Draft, and Startup Drift rows derive from existing state; the login-behavior row reports the selected combination and treats both switches off as a valid neutral choice. Manual Unlock Test is a non-blocking recommendation whose row reflects availability, running state, and the current session result. Only required readiness conditions control the transition to the daily Overview.

## Automatic Unlock

```text
┌───────────────────┬──────────────────────────────────────────────────────────┐
│▓ Sidebar          │·  自动解锁                                               │
│▓  ◇ 概览          │·  管理用于 Automatic Unlock 的凭据和等待时间。           │
│░  ◉ 自动解锁      │·                                                         │
│▓  ◇ 驻留模式      │·  密码                                                   │
│▓                  │·  [••••••••••••••••••••••••••••••••] [eye icon]         │
│▓  ◇ 诊断与维护    │·  确认密码                                               │
│▓                  │·  [••••••••••••••••••••••••••••••••]                    │
│▓                  │·  [清除密码]                                             │
│▓                  │·  ○ 已保存的密码位于本地 Settings File，                 │
│▓                  │·    当前没有 Credential-at-Rest Protection。             │
│▓                  │·                                                         │
│▓                  │·  登录后自动解锁                              [switch]    │
│▓                  │·  登录延迟                         [ 20 ][stepper] 秒     │
│▓                  │·  解锁超时                         [ 90 ][stepper] 秒     │
│▓                  │·                                                         │
│▓                  │·  [手动解锁测试]                                         │
├───────────────────┴──────────────────────────────────────────────────────────┤
│░  有未保存修改                            [放弃修改]  [保存并应用]           │
└──────────────────────────────────────────────────────────────────────────────┘
```

- The Eye button lives inside the field and does not resize it.
- When the saved password is unchanged, confirmation can remain collapsed until the password is edited, provided the existing matching requirement is still enforced before save.
- Disabling Login Unlock disables the delay control without hiding its saved value.
- Manual Unlock Test stays secondary here because save is the current Settings Draft's primary command.

## Resident Mode

```text
┌───────────────────┬──────────────────────────────────────────────────────────┐
│▓ Sidebar          │·  驻留模式                                               │
│▓  ◇ 概览          │·  控制登录后的常驻方式与关闭 Management Window 的结果。  │
│▓  ◇ 自动解锁      │·                                                         │
│░  ◉ 驻留模式      │·  登录后驻留菜单栏 / 通知区域                [switch]    │
│▓                  │·  这不会自动启用 Login Unlock。                          │
│▓  ◇ 诊断与维护    │·  ─────────────────────────────────────────────────────  │
│▓                  │·  关闭管理窗口时                                        │
│▓                  │·  [每次询问                                      v]     │
│▓                  │·  ─────────────────────────────────────────────────────  │
│▓                  │·  当前状态                                               │
│▓                  │·  ● 系统登录项与当前设置一致                             │
│▓                  │·  ● Resident Mode 可从平台状态菜单进入                   │
├───────────────────┴──────────────────────────────────────────────────────────┤
│░  有未保存修改                            [放弃修改]  [保存并应用]           │
└──────────────────────────────────────────────────────────────────────────────┘
```

The platform term in the switch label adapts to “菜单栏” on macOS and “通知区域” on Windows. The specification and accessibility description continue to use the canonical Resident Mode concept.

## Diagnostics and Maintenance

```text
┌───────────────────┬──────────────────────────────────────────────────────────┐
│▓ Sidebar          │·  诊断与维护                                             │
│▓  ◇ 概览          │·  用于排查和恢复；普通使用不需要留在此页。               │
│▓  ◇ 自动解锁      │·                                                         │
│▓  ◇ 驻留模式      │·  诊断摘要                                               │
│▓                  │·  可信进程 1 · 支持窗口 1 · 最近错误 无   [复制诊断]     │
│░  ◉ 诊断与维护    │·  [显示原始详情 v]                                      │
│▓                  │·  ─────────────────────────────────────────────────────  │
│▓                  │·  本地文件                                               │
│▓                  │·  Settings File  .../settings.ini        [打开目录]      │
│▓                  │·  Last Result    .../last-status.txt     [重新加载]      │
│▓                  │·  ─────────────────────────────────────────────────────  │
│▓                  │·  登录项                                                 │
│▓                  │·  ! 与当前设置不一致          [修复登录项] [系统设置]    │
│▓                  │·                                                         │
│▓                  │·  重置损坏设置                                           │
│▓                  │·  清除密码和全部偏好，不删除授权历史。                   │
│▓                  │·  [重置设置…]                                            │
└───────────────────┴──────────────────────────────────────────────────────────┘
```

The final reset region is separated by whitespace and a heading, not a large red card. Red is reserved for the destructive command and confirmation state.

## Compact Width

```text
┌──────┬────────────────────────────────────────────┐
│▓ [≫] │· 概览                                      │
│▓ app │· 登录项需要修复                            │
│░  ◉  │· 保存设置与系统状态不一致。                │
│▓  ◇  │·                         ░[修复登录项]     │
│▓  ◇  │·                                           │
│▓     │·                                           │
│▓  ◇  │· 1Password                                │
│▓     │· ● 已锁定，可尝试解锁                      │
│▓     │· ────────────────────────────────────────  │
│▓     │· 登录行为                                  │
│▓     │· ! Startup Drift                           │
│▓     │· ────────────────────────────────────────  │
│▓     │· 凭据与权限                                │
│▓     │· ● 已就绪                                  │
│▓     │·                                           │
│▓     │· 最近结果                                  │
│▓     │· 登录项未同步 · 今天 09:42                 │
└──────┴────────────────────────────────────────────┘
```

- The icon rail remains a sidebar, not a hidden hamburger menu.
- Compact may be an explicit user choice or a temporary result of constrained width; the pane command remains visible in either case.
- Every icon has Tooltip, accessible name, selected state, and stable `64`-unit rail geometry.
- Content uses one column; horizontal label/control rows stack vertically before text truncates.
- Actions wrap with the contextual primary action first in visual and focus order.

## Unsaved Action Bar States

```text
Clean:
┌────────────────────────────────────────────────────────────┐
│  Settings are current                                      │
└────────────────────────────────────────────────────────────┘

Dirty:
┌────────────────────────────────────────────────────────────┐
│░ Unsaved changes                  [Discard] [Save and apply]│
└────────────────────────────────────────────────────────────┘

Saving:
┌────────────────────────────────────────────────────────────┐
│░ Saving settings…                          [Cancel disabled]│
└────────────────────────────────────────────────────────────┘

Saved:
┌────────────────────────────────────────────────────────────┐
│░ Settings saved and applied                                │
└────────────────────────────────────────────────────────────┘
```

All four states use the same reserved bounds. While Dirty, Save and apply owns the window's only primary styling; contextual actions become secondary or disable when they require saved settings. The saved message crossfades and then returns to the clean state without moving content.

## Inline Error and Persistent Issue

```text
Inline field error:

  确认密码
  [••••••••••••••••••••••••••••••••]
  ! 两次输入的密码不一致。

Persistent operational issue:

  登录项
  ! 与当前设置不一致
    设置已保存，但系统登录项尚未同步。             [修复登录项]
```

Field errors stay next to the field. Persistent issues stay visible until the underlying state changes and can also influence the Overview summary.

## Destructive Confirmation

```text
                 ┌───────────────────────────────────────┐
                 │  重置损坏设置                         │
                 │                                       │
                 │  这会重建 Settings File，并清除密码  │
                 │  和全部偏好。Accessibility            │
                 │  Authorization History 不会删除。     │
                 │                                       │
                 │             [取消] [重置设置]          │
                 └───────────────────────────────────────┘
```

macOS presents this as a Sheet attached to the window. A running WinUI Management Window presents an accessible `ContentDialog`; `TaskDialog` is reserved for pre-XAML system failures. The destructive button is specific; there is no generic “OK”.

## Close Choice

```text
                 ┌───────────────────────────────────────┐
                 │  关闭管理窗口                         │
                 │                                       │
                 │  退出应用，或继续在平台状态区域驻留。 │
                 │                                       │
                 │  [ ] 记住我的选择                     │
                 │                                       │
                 │      [取消] [驻留模式] [退出程序]      │
                 └───────────────────────────────────────┘
```

The platform adapts “平台状态区域” to “菜单栏” or “通知区域”. Direct Quit never shows this choice.

## Resident Menu

```text
┌────────────────────────────────────┐
│  Open icon   打开管理窗口           │
│  Unlock icon 立即尝试解锁           │
├────────────────────────────────────┤
│              最近结果：解锁成功     │  disabled information
├────────────────────────────────────┤
│  Quit icon   退出 1Password 自动解锁│
└────────────────────────────────────┘
```

The native platform menu owns blur, shadow, focus, keyboard navigation, and screen-edge placement. The application does not draw a custom floating menu simply to force a glass effect.

## Lightweight Completion Notice

```text
                                      ┌──────────────────────────┐
                                      │✓ 设置已保存并应用         │
                                      └──────────────────────────┘
```

The notice is a transient framed surface, announces completion once, never contains a password, and does not cover the unsaved action bar or primary command.

## Responsive Verification Frames

At minimum, implementation screenshots and interaction checks must cover:

| Frame | Purpose |
| --- | --- |
| `640 x 480 @ 100%` | Minimum logical window, icon rail, stacked controls |
| `800 x 560 @ 125%` | Sidebar breakpoint and common laptop work area |
| `960 x 680 @ 150%` | Default target under high DPI |
| `1120 x 720 @ 100%` | Wide breakpoint and optional two-column relationships |
| `1440 x 900 @ 200%` | High-density display, text and material scaling |

Each frame is tested in light, dark, Reduced Transparency, Reduced Motion, high contrast where available, clean and dirty Settings Draft states, and with long English stress strings.
