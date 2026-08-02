# Windows 11 25H2 Local Run Result

This is a public-safe summary for a local source acceptance-preparation run.
It is not a Pass Evidence Record and cannot promote a Release Verification
Matrix gate.

## Identity

- Result status: `Incomplete`
- Observed at (UTC): `2026-08-02T13:12:43Z`
- Host: `Windows 11 25H2 x64, build 26200, UBR 8973`
- Input type: `Local source build`
- Semantic Version: `1.0.0`
- Publish Date in candidate metadata: `20260801`
- Source commit: `Not recorded for local working-tree build`
- Workflow run: `Not applicable to local build`
- VaultAutoUnlock.exe SHA-256: `fe798be80ca26fb2b802e09c6763ea6a590b8ae9e28ab22fb9b8a68f24c360ae`
- Payload manifest SHA-256: `9239b8af8da6d5a583a2592a80d94107217349818494ee9933af4c026f919e34`
- Setup file name: `Not built`
- Setup SHA-256: `Not built`
- Security-policy observation: `Not run; Setup was not built`

## Automated Results

| Check | Result | Public-safe observation |
| --- | --- | --- |
| Release build and locked restore | `Pass` | Locked restore and x64 Release MSBuild completed. |
| Shared CTest suite | `Pass` | 9/9 tests passed. |
| Windows source/contracts | `Pass` | 46/46 Python tests and all four applicable PowerShell contracts passed. |
| Release trust and payload audit | `Pass` | Unsigned local executable accepted; 289 payload files plus manifest audited. |
| Launch-routing smoke | `Pass` | GUI, setup, headless, startup, tray, and Close Choice routes matched their contracts. |
| ResidentActivation smoke | `Pass` | Hidden Resident host and second-instance activation passed. |
| Full Resident lifecycle smoke | `Pass` | Reopen, Resident Close, notification activation, Direct Quit, and icon cleanup passed. |
| Second-instance redirection | `Pass` | Secondary exited 0; one long-lived process remained; original window reopened. |

## Installer Lifecycle

| Check | Result | Public-safe observation |
| --- | --- | --- |
| Unsigned Setup status | `Not run` | Inno Setup 6/7 compiler was unavailable, so no Setup was produced. |
| Fresh current-user install | `Not run` | No candidate Setup. |
| Shortcut/default options | `Not run` | No candidate Setup. |
| Manual upgrade and data retention | `Pending` | No candidate Setup and no controlled Setup below version 1.0.0. |
| Downgrade refusal | `Pending` | No candidate Setup and no controlled Setup below version 1.0.0. |
| Legacy Portable Settings Import | `Not run` | Requires an installed candidate and user-controlled file selection. |
| Uninstall with default data removal | `Not run` | No candidate installation. |
| Uninstall with data retained | `Not run` | No candidate installation. |

## Product Runtime

| Check | Result | Public-safe observation |
| --- | --- | --- |
| 1Password not running | `Not run` | Requires installed-candidate validation. |
| 1Password locked | `Not run` | Credential entry and interactive product state are user-only. |
| 1Password already unlocked | `Not run` | Requires installed-candidate validation. |
| Login Unlock | `Not run` | Requires installed-candidate validation and user-only credential entry. |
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
& $powershell -File (Join-Path $repo 'tests/windows_installer_contract_tests.ps1')
& $powershell -File (Join-Path $repo 'tests/windows_release_trust_contract_tests.ps1')
& $powershell -File (Join-Path $repo 'packaging/windows/build_installer.ps1') -StagingPath $staging -OutputPath $releaseOut -ExpectedPublishDate $publishDate -SkipApplicationBuild
```

The installer command stopped before artifact creation because `ISCC.exe` was
not available.

## Scope And Redactions

- Explorer restart: `Not run`
- OS shutdown: `Not run`
- Advisory-range Windows versions: `Untested by release policy`
- Repository root runtime data: `Not read or modified`
- Redactions applied: `yes`
- Redacted fields: `paths, identity, PIDs, handles, and raw diagnostics`
- Failure summary: `Runbook sections 4-10 were not completed because no Inno Setup compiler or candidate Setup was available.`
- Follow-up required: `Provide Inno Setup 6/7, rebuild the unsigned candidate, complete user-only security and credential interactions, obtain a controlled Setup below version 1.0.0 for upgrade/downgrade tests, and later repeat section 13 against the exact five-asset official Draft.`

The Windows release matrix gate remains `Fail` because this was a local source
run and the required exact official Draft identity and lifecycle evidence do not
exist.
