# Windows 11 25H2 Local Run Result

This is a public-safe summary for a local source acceptance-preparation run.
It is not a Pass Evidence Record and cannot promote a Release Verification
Matrix gate.

## Identity

- Result status: `Incomplete`
- Observed at (UTC): `2026-08-03T04:01:20Z`
- Host: `Windows 11 25H2 x64, build 26200, UBR 8973`
- Input type: `Local source build`
- Semantic Version: `1.0.0`
- Publish Date in candidate metadata: `20260801`
- Source commit: `Not available for local non-Git workspace`
- Workflow run: `Not applicable to local build`
- VaultAutoUnlock.exe SHA-256: `386d1d38f0685141a268a474c6560e3b3dad1cbbaf4ab163c07277ea05312816`
- Payload manifest SHA-256: `3c0f325d897f0446cdf4d47290ab73931a27acefbce2cc73274326ca655feb1b`
- Setup file name: `VaultAutoUnlock-Windows-x64-20260801-v1.0.0-Setup.exe`
- Setup SHA-256: `03d24c50620b62410edfcd474a4cbec87c366a9d3e504d8b34213bb5104acb65`
- Security-policy observation: `Pending explicit user observation; no UAC prompt was encountered and no security setting was changed`

## Automated Results

| Check | Result | Public-safe observation |
| --- | --- | --- |
| Release build and locked restore | `Pass` | Locked restore and x64 Release MSBuild completed. |
| Shared CTest suite | `Pass` | 9/9 tests passed. |
| Windows source/contracts | `Pass` | 46/46 Python tests and all four applicable PowerShell contracts passed after the installer fixes and again after lifecycle completion. |
| Release trust and payload audit | `Pass` | Unsigned local executable accepted; 290 staged files, including the payload manifest, were audited. |
| Launch-routing smoke | `Pass` | GUI, setup, headless, startup, tray, and Close Choice routes matched their contracts. |
| ResidentActivation smoke | `Pass` | Hidden Resident host and second-instance activation passed. |
| Full Resident lifecycle smoke | `Pass` | Reopen, Resident Close, notification activation, Direct Quit, and icon cleanup passed. |
| Second-instance redirection | `Pass` | Secondary exited 0; one long-lived process remained; original window reopened. |

## Installer Lifecycle

| Check | Result | Public-safe observation |
| --- | --- | --- |
| Unsigned Setup status | `Pass` | Inno Setup 7.0.2 produced the canonical file; version metadata matched and Authenticode status was `NotSigned`. |
| Fresh current-user install | `Pass` | Fixed current-user install root, complete payload identity, current-user Installed apps registration, no machine registration, no implicit startup, no automatic launch, and no observed UAC prompt. |
| Shortcut/default options | `Pass` | Start menu and default-checked desktop shortcuts targeted the installed executable; the completion-page launch option remained unchecked. |
| Manual upgrade and data retention | `Pending` | No controlled Setup below version 1.0.0 is available. |
| Downgrade refusal | `Pending` | No controlled Setup below version 1.0.0 is available. |
| Legacy Portable Settings Import | `Pass` | Explicit synthetic source selection and user risk acknowledgement succeeded; the source remained unchanged, Last Result was excluded, no ongoing synchronization occurred, and both startup behaviors remained disabled. |
| Uninstall with default data removal | `Pass` | The default checkbox was confirmed checked; known data, program files, shortcuts, startup registration, Installed apps registration, and executable payload were removed. The uninstaller left only an empty install-root shell with no files or subdirectories; post-run cleanup removed that empty shell. |
| Uninstall with data retained | `Pass` | Explicitly clearing the checkbox retained all known data and an unknown sentinel while removing every EXE/DLL, shortcut, startup registration, and Installed apps entry. Reinstall showed both saved startup behaviors off and did not recreate the Run entry. |

## Product Runtime

| Check | Result | Public-safe observation |
| --- | --- | --- |
| 1Password not running | `Not run` | Real-product observation remains required. |
| 1Password locked | `Not run` | Credential entry and interactive product state are user-only. |
| 1Password already unlocked | `Not run` | Real-product observation remains required. |
| Login Unlock | `Not run` | The setting and Run registration were exercised, but an actual sign-in Automatic Unlock still requires user-only credential entry. |
| Resident Startup and reopen | `Pass` | Hidden host, Resident Surface, and same-process reopen passed. |
| Close Choice and Direct Quit | `Pass` | Exit completed normally; Direct Quit completed within the bounded observation window. |

## Commands

```powershell
& $powershell -File (Join-Path $repo 'Build.ps1') -Configuration Release -StagingPath $staging -ReleaseTrustEvidencePath $releaseTrustEvidence
& $powershell -File (Join-Path $repo 'tests/windows_launch_routing_smoke.ps1') -StagingPath $staging -ObservationMilliseconds 1200
& $powershell -File (Join-Path $repo 'tests/windows_resident_lifecycle_smoke.ps1') -StagingPath $staging -Scenario ResidentActivation -AllowFocusChange -EvidenceDirectory $activationEvidence
& $powershell -File (Join-Path $repo 'tests/windows_resident_lifecycle_smoke.ps1') -StagingPath $staging -Scenario All -AllowFocusChange -EvidenceDirectory $residentEvidence
python -m unittest discover -s tests -p '*tests.py' -v
& $powershell -File (Join-Path $repo 'tests/windows_msbuild_contract_tests.ps1')
& $powershell -File (Join-Path $repo 'tests/windows_winui_shell_contract_tests.ps1')
& $powershell -File (Join-Path $repo 'tests/windows_installer_contract_tests.ps1') -StagingPath $staging -InstallerPath $setup
& $powershell -File (Join-Path $repo 'tests/windows_release_trust_contract_tests.ps1')
& $powershell -File (Join-Path $repo 'packaging/windows/build_installer.ps1') -StagingPath $staging -OutputPath $releaseOut -ExpectedPublishDate $publishDate -SkipApplicationBuild
Get-AuthenticodeSignature -LiteralPath $setup
Get-FileHash -LiteralPath $setup -Algorithm SHA256
Start-Process -FilePath $setup -Wait
& $powershell -File (Join-Path $repo 'tests/windows_launch_routing_smoke.ps1') -StagingPath $installedRoot -ObservationMilliseconds 1200
Start-Process -FilePath $uninstaller -Wait
```

The installer command completed with Inno Setup 7.0.2. The Setup has file
version `1.0.0.0`, product version `1.0.0`, and is a local development output.

## Scope And Redactions

- Explorer restart: `Not run`
- OS shutdown: `Not run`
- Advisory-range Windows versions: `Untested by release policy`
- Repository root runtime data: `Not read or modified`
- Redactions applied: `yes`
- Redacted fields: `paths, identity, PIDs, handles, and raw diagnostics`
- Failure summary: `No remaining source, local Setup, import, or uninstall-contract failure was observed. Real-product, security-policy, upgrade/downgrade, and official-Draft acceptance remain incomplete.`
- Follow-up required: `Record explicit SmartScreen, Defender, Smart App Control, enterprise-policy, and UAC observations; run real 1Password Not Running, Locked, Unlocked, and Login Unlock scenarios with the exact stable 1Password build; obtain a controlled Setup below version 1.0.0 for upgrade/downgrade tests; and repeat sections 5-13 against the exact five-asset official Draft.`

The Windows release matrix gate remains `Fail` because this was a local source
run and the required exact official Draft identity and lifecycle evidence do not
exist.
