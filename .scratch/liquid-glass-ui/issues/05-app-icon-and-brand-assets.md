# Create the independent app icon and brand assets

Status: ready-for-human

Spec: [../spec.md](../spec.md)

## Work

- 设计表达“本地、自动、解锁”的独立应用图标，保持少量实心、可分层形状和清晰负空间，不复用或仿制 1Password / AgileBits 的钥匙孔、商标或官方图标。
- 保留可编辑的分层矢量源；源图层不烘焙应由系统负责的 blur、mask、reflection 或 shadow，也不把细小玻璃纹理作为识别图标的必要条件。
- 为 macOS 生成适合 Icon Composer 的分层源、系统外观变体和 macOS 15 可用的回退资源；为 Windows 生成包含构建与高 DPI 所需尺寸的完整 ICO 资源，并提供高对比度下可辨识的轮廓。
- 将资产接入 macOS CMake 与 Windows 官方应用工程的资源流程，并用于应用 bundle / executable、Management Window、Resident Mode、通知以及不支持平台对话框；图标资产不得增加独立运行时依赖或独立构建工程。
- 保持产品显示名称“1Password 自动解锁”，并在 About 与 First Configuration 的
  安全说明中使用一致的独立第三方声明，明确本工具与 1Password / AgileBits
  无隶属关系。
- 记录图标源文件、导出尺寸、颜色空间和重新生成步骤，使后续更新不依赖不可追溯的手工二进制编辑。

## Acceptance

- 商标审查确认图标不包含 1Password 官方钥匙孔、官方图标轮廓或足以造成隶属关系误解的组合，界面和平台元数据中的显示名称保持“1Password 自动解锁”。
- macOS 资产包含可编辑分层源、系统外观变体和 macOS 15 回退；Windows ICO 至少覆盖 `16`、`20`、`24`、`32`、`40`、`48`、`64` 与 `256` pixel 表示，且资源检查能列出这些尺寸。
- 在 `16`、`20`、`24`、`32` 与 `48` pixel、浅色/深色桌面和 Windows 高对比度下，图标轮廓与负空间仍可辨识，不依赖模糊、反射或微小玻璃细节。
- Windows executable 与 macOS bundle、Management Window、Resident Mode、通知和不支持平台对话框均显示正确平台资源，没有拉伸、错误遮罩、透明边缘或旧图标残留。
- About 与 First Configuration 安全说明可访问且包含第三方声明；声明不使用
  恐吓式警告，也不暗示 Credential-at-Rest Protection 已存在。
- 从干净工作区执行各平台官方构建可重现全部平台资源，且图标流程未引入外部图标运行时或 ADR-0037 已批准 Windows 平台依赖图之外的新增 production dependency。

## Comments

- 2026-07-29: Added deterministic layered SVG sources for default, dark,
  tinted, and high-contrast appearances; a 1024-pixel inspection PNG; macOS
  ICNS; and Windows ICO with 16/20/24/32/40/48/64/256 representations.
  `scripts/generate_app_icons.sh` and `assets/app-icon/README.md` document the
  sRGB generation path. CMake/platform resources reference the generated icon.
- 2026-07-29: macOS bundle/window rendering is visible in retained evidence.
  Windows executable, title, notification-area, notification, high-contrast,
  and unsupported-dialog rendering remain pending Windows evidence.
- 2026-07-29 Windows partial evidence: the PE resource audit lists
  16/20/24/32/40/48/64/256 pixel 32-bit representations, and the retained
  Management Window frames show the current independent app icon in the title
  surface. `Build.ps1` now compiles and embeds `platform/windows/app.rc`. See
  [binary audit](../evidence/windows/binary-audit.json) and the
  [960 x 680 light frame](../evidence/windows/960x680-225-light-overview-clean.png).
- 2026-07-29 boundary: notification-area, notification, high-contrast, and
  unsupported-dialog icon rendering remain Pending, so this issue moves to
  `ready-for-human` instead of being marked fully accepted.
- 2026-07-30: ADR-0037 changes the Windows application build to MSBuild and
  Windows App SDK. The icon contract remains active, but its dependency check
  now excludes the approved platform runtime and still rejects asset-specific
  runtime dependencies.
