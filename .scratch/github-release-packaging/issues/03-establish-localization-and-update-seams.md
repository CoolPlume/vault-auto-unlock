# Establish localization resources and a disabled update seam

Status: ready-for-human

Blocked by: 01, 02

Spec: [../spec.md](../spec.md)

## Work

- Move all production user-visible macOS strings to a String Catalog and all WinUI strings to `.resw`/`x:Uid` or an equivalent Windows resource boundary. Reserve a separate Simplified Chinese resource for the Inno installer and cover CLI, warning, uninstall, DMG, and resident text.
- Make Shared Application Backend and Domain outputs stable codes with structured interpolation parameters; do not allow them to construct Chinese presentation sentences.
- Ship complete `zh-Hans` only, use it as the fallback, and reject partial placeholder languages from the release payload.
- Add an Application-layer Update Availability Provider with a production “not enabled” implementation. It must have no URL, request, timer, network permission, hidden traffic, download path, or update execution behavior.
- Do not expose an inactive “检查更新” control. Keep the future contract limited to stable-version information and opening a user-selected GitHub Release page.

## Acceptance

- Static and unit tests find no production user-visible hard-coded strings outside approved resources, except documented platform constants that cannot be localized.
- Missing-key tests fall back to complete Simplified Chinese; Shared Application Backend result tests remain language-neutral.
- A release payload audit contains no partial English UI resource and no active update endpoint or network client introduced by this issue.
- Update-provider tests prove the disabled implementation performs no I/O and cannot download or execute content.
- Localization/resource contract checks target `tag/CI`; exact-artifact UI behavior targets the exact Draft artifact and required real host. Local checks remain `Source` until the named target is observed.
- Source evidence is recorded as `Source`; UI/resource runtime checks remain pending until issues 10 and 11.

## Comments

- This seam reserves future work without adding update detection to `1.0.0`.
- 2026-08-02 source audit: the disabled Update Availability Provider has no endpoint or I/O path, the macOS `zh-Hans` String Catalog contract passes with 180 keys, and Inno Setup has a separate Simplified Chinese resource.
- 2026-08-02 final static audit: all WinUI visible XAML attributes carry unique `x:Uid` resources; dynamic management and resident notifications use `.resw`; pre-XAML failure, resident menu, and CLI/version-warning text use the executable `STRINGTABLE`; and all Inno product text is in `zh-Hans.issinc`. The Windows localization contract has eight checks, and all 26 local Python checks pass. This is `Source`, not exact-artifact UI evidence; the remaining acceptance work requires real macOS/Windows Draft artifacts and is `ready-for-human`.
- 2026-08-02 documentation-only contract update: localization and disabled-update checks now name their target boundary and preserve local/static results as `Source`. No status or runtime evidence changed.
