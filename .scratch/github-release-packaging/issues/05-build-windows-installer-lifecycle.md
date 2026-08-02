# Build the Windows current-user installer lifecycle

Status: ready-for-human

Blocked by: 01, 02, 03, 04

Spec: [../spec.md](../spec.md)

## Work

- Add an Inno Setup x64 installer that wraps the complete unpackaged self-contained WinUI payload without changing ADR-0037's one-first-party-EXE architecture.
- Install current-user only to the fixed `%LOCALAPPDATA%\Programs\VaultAutoUnlock\` root with no elevation, all-users choice, or alternate destination chooser. Keep `settings.ini` and application state beside the EXE while ensuring upgrades never overwrite user-owned state.
- Always create the Start menu shortcut. Offer a desktop shortcut checked by default. Offer post-install launch unchecked by default. Do not pin to the taskbar or silently enable Login Unlock/Resident Startup.
- Implement manual newer-version upgrade with bounded normal shutdown and preserved data. Reject a detected newer installed Semantic Version rather than downgrading it.
- Register a standard installed-apps uninstall entry. Uninstall closes the app and removes startup/resident state, shortcuts, known program files, and registration; its default-checked data option uses the shared Uninstall Data Choice, and both remove and retain branches clear startup flags before the retain path leaves data without executable files.
- Add first-applicable-launch Legacy Portable Settings Import using an explicit file picker. Validate the selected `settings.ini`, import supported settings but not Last Result, leave the source untouched, require the blocking plaintext-risk acknowledgement before copying a password, and keep Login Unlock/Resident Startup disabled after import until explicit re-enablement.
- Keep unsigned-publisher and Windows security guidance outside the executable as well as in installed help because Smart App Control can block Setup before launch.

## Acceptance

- Inno compilation and static audit confirm x64, current-user `asInvoker`, the exact install root, complete payload inclusion, manifest-driven upgrade/uninstall, and the specified shortcut/launch defaults.
- Synthetic install-tree tests prove update preserves state, uninstall remove/retain branches touch only allowlisted paths, and unknown files prevent unsafe directory deletion.
- Version tests refuse downgrade and enforce build `19045`/`26200` gates consistently with the application.
- Legacy import tests prove explicit selection, validation, supported-field import, acknowledgement-gated password handling, startup-disabled post-import state, Last Result exclusion, no scanning, no source deletion, and no ongoing synchronization.
- Each installer gate names `tag/CI`, `exact Draft artifact`, or `real host` as its evidence target; local build/static checks remain `Source`.
- These checks are `Source`/automated evidence only; Windows installer/runtime acceptance remains issue 11.

## Comments

- The released Setup, uninstaller, EXE, and first-party libraries remain unsigned and must not be labeled as a verified publisher.
- 2026-08-02 source audit: the Inno definition and build/audit contracts encode current-user `asInvoker` installation, the fixed install root, shortcut/launch defaults, manual upgrade and downgrade refusal, allowlisted uninstall choices, unsigned guidance, and explicit Legacy Portable Settings Import.
- Windows PowerShell contracts, MSVC/WinUI Release build, Inno compilation, and exact Setup lifecycle have not run on this Mac. This ticket is `ready-for-human`; issue 11 remains release-blocking, including the historical second-instance `Fail`.
- 2026-08-02 documentation-only contract update: Windows import now explicitly gates password copying on acknowledgement and keeps startup disabled; uninstall retain also clears startup flags, with evidence targets and local `Source` boundaries recorded. No status or runtime evidence changed.
