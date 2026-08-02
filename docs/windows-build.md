# Windows Release Build

`release/release.json` is the only editable source for the Windows product
identity, semantic version, Publish date, build sequence, and release asset
name. The production project is `windows/VaultAutoUnlock.sln`; `Build.ps1`
owns locked restore, shared tests, the Release build, staging, and payload
audit.

GitHub Actions on an x64 Windows runner is the only official binary source.
Local output is development evidence and must not be substituted into a Draft
or Stable GitHub Release.

For operator steps on the Windows 11 25H2 validation host, use the
[Windows acceptance runbook](../release/WINDOWS_25H2_ACCEPTANCE_RUNBOOK.md).
It separates local source diagnostics from the later exact-Draft acceptance.

## Toolchain

Use Windows x64 with Visual Studio 2022 or later and these components:

- MSVC x64 tools (`v143` or later);
- C++ WinUI application support;
- NuGet;
- Windows SDK 26100;
- CMake, CTest, and Ninja;
- Inno Setup 6 or 7.

NuGet versions are centralized in `windows/Directory.Packages.props` and locked
by `windows/packages.lock.json`. Restore runs in locked mode. Build, restore,
staging, and installer intermediates stay below:

```text
%LOCALAPPDATA%\VaultAutoUnlockDev\
```

## Build and Package

From the repository root:

```powershell
powershell.exe -NoLogo -NoProfile -NonInteractive `
  -ExecutionPolicy Bypass -File .\Build.ps1 -Configuration Release

powershell.exe -NoLogo -NoProfile -NonInteractive `
  -ExecutionPolicy Bypass -File .\packaging\windows\build_installer.ps1 `
  -SkipApplicationBuild `
  -ExpectedPublishDate 20260801 `
  -OutputPath "$env:TEMP\VaultAutoUnlock-release"
```

The first command runs shared/platform contracts, builds the unpackaged
self-contained WinUI x64 payload, and stages the complete directory at:

```text
%LOCALAPPDATA%\VaultAutoUnlockDev\staging\Release\
```

The release audit includes hidden payload files. Alternate data streams attached to
files are rejected. Evidence replacement rechecks the destination directory
identity immediately before writing. It does not treat `Move-Item` as an atomic-write guarantee.

The second command compiles the unsigned Inno Setup asset whose exact name is
derived from the manifest, for example
`VaultAutoUnlock-Windows-x64-20260801-v1.0.0-Setup.exe`.

## Installer Contract

The installer is current-user only (`asInvoker`) and never offers elevation,
an all-users scope, or another destination. It always installs to:

```text
%LOCALAPPDATA%\Programs\VaultAutoUnlock\
```

It includes the complete self-contained WinUI payload, excludes runtime data,
always creates a Start menu shortcut, offers a desktop shortcut checked by
default, and leaves “打开 Vault Auto Unlock” unchecked. A newer installer uses
normal Restart Manager shutdown, preserves `settings.ini` and known state, and
refuses to overwrite a newer semantic version.

Uninstall removes program files, shortcuts, startup registration, and the
installed-apps record. Its default-checked option also deletes only the known
`settings.ini`, Last Result, and plaintext-risk acknowledgement files. If the
option is cleared, those files remain while installed program files are
removed. The installer never recursively deletes a directory containing an
unknown file.

Legacy portable settings are not scanned or imported by Setup. On the first
applicable application launch, the user may explicitly select an old
`settings.ini`; the application validates and copies supported fields, excludes
Last Result, leaves the source untouched, and requires the plaintext-password
risk acknowledgement before importing a credential.

## Unsigned Status

`VaultAutoUnlock.exe`, Setup, the Inno uninstaller, and first-party libraries
must all remain without Authenticode for 1.0.0. The build and installer scripts
fail if they unexpectedly observe a first-party signature. No certificate,
signing key, publisher subject, personal token, or long-lived release secret is
part of the official build.

The public README and installed preflight notice distinguish SmartScreen,
Defender false positives, Smart App Control, and enterprise App Control. Smart
App Control has no per-app exception. Nothing in the installer or application
disables or changes a Windows security feature.

## Acceptance Boundary

Static contracts and a successful Windows build are `Source` or automated test
evidence only. Stable publication still requires the exact downloaded Draft
Setup to pass installation, upgrade, downgrade rejection, real 1Password,
startup/resident, second-instance, and both uninstall branches on Windows 11
25H2 x64 build 26200 or later. The existing second-instance lifecycle failure
remains blocking until replaced by a passing exact-artifact run.
