# Windows 11 25H2 Local Run Result

This is a public-safe summary for a local diagnostic or acceptance-preparation
run. It is not a Pass Evidence Record and cannot promote a Release Verification
Matrix gate.

## Identity

- Result status: `Incomplete`
- Observed at (UTC): `2026-08-03T05:21:32Z`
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
- Security-policy observation: `Allowed; no SmartScreen, Defender, Smart App Control, enterprise-policy, or UAC prompt was observed or reported during repeated non-elevated Setup launches`

## Automated Results

| Check | Result | Public-safe observation |
| --- | --- | --- |
| Release build and locked restore | `Pass` | Same local artifact carried forward from the completed 2026-08-02 build run. |
| Shared CTest suite | `Pass` | 9/9 tests passed for the same local artifact. |
| Windows source/contracts | `Pass` | 46/46 Python tests and all four applicable PowerShell contracts passed for the same local artifact. |
| Release trust and payload audit | `Pass` | Unsigned local executable and complete staged payload passed the local audit. |
| Launch-routing smoke | `Pass` | Installed GUI, setup, headless, startup, Resident, and Close Choice routes matched their contracts. |
| ResidentActivation smoke | `Pass` | Same local artifact passed hidden Resident host and second-instance activation. |
| Full Resident lifecycle smoke | `Pass` | Same local artifact passed reopen, notification activation, Direct Quit, and icon cleanup. |
| Second-instance redirection | `Pass` | Secondary exited 0, one long-lived process remained, and the existing Management Window was reused. |

## Installer Lifecycle

| Check | Result | Public-safe observation |
| --- | --- | --- |
| Unsigned Setup status | `Pass` | SHA-256 matched the recorded local artifact; Authenticode was `NotSigned` with no signer certificate. |
| Fresh current-user install | `Pass` | Repeated non-elevated installs used the fixed current-user root, registered only for the current user, created no implicit startup, and did not launch automatically. |
| Shortcut/default options | `Pass` | Start menu and default-checked desktop shortcuts targeted the installed executable; completion-page launch remained unchecked. |
| Manual upgrade and data retention | `Pending` | No controlled Setup below version 1.0.0 exists. |
| Downgrade refusal | `Pending` | No controlled Setup below version 1.0.0 exists. |
| Legacy Portable Settings Import | `Pass` | Explicit source selection and plaintext-risk acknowledgement succeeded; the source remained present and unchanged, Last Result was excluded, no continuing synchronization occurred, and both startup behaviors remained off. |
| Uninstall with default data removal | `Pass` | Known data, program files, shortcuts, startup registration, and Installed apps registration were removed. |
| Uninstall with data retained | `Pass` | Known data and an unknown sentinel were retained while every EXE/DLL, shortcut, startup registration, and Installed apps entry was removed; reinstall showed both startup behaviors off. |

## Product Runtime

The stable 1Password sample observed in this run was version `8.12.30.21`.
This is an acceptance sample, not a compatibility promise for other versions.

| Check | Result | Public-safe observation |
| --- | --- | --- |
| 1Password not running | `Pass` | Starting from no 1Password process, one bounded window request launched the real application and completed with the lock screen absent. |
| 1Password locked | `Pass` | A supported lock screen was detected; Automatic Unlock completed and the protected password control disappeared without exposing the password. |
| 1Password already unlocked | `Pass` | Current State was Unlocked before the test and no lock screen or duplicate password prompt appeared afterward. |
| Login Unlock | `Pass` | The startup route made one real Automatic Unlock attempt, exited 0 within the bound, and created neither a visible Management Window nor a Resident Surface. |
| Resident Startup and reopen | `Pass` | Hidden host, Resident Surface, and same-process reopen passed for the same local artifact. |
| Close Choice and Direct Quit | `Pass` | Exit and continue-in-Resident choices behaved as expected; Direct Quit completed within the bounded observation window. |

## Scope And Redactions

- Explorer restart: `Not run`
- OS shutdown: `Not run`
- Advisory-range Windows versions: `Untested by release policy`
- Repository root runtime data: `Not read or modified`
- Synchronization handoff: `Final result saved in the synchronized repository root`
- Redactions applied: `yes`
- Redacted fields: `paths, identity, PIDs, handles, raw diagnostics, credential values, and Settings File contents`
- Failure summary: `No remaining local Setup, real-product, import, or uninstall failure was observed after the valid disposable test credential was confirmed and the affected scenarios were rerun.`
- Follow-up required: `Obtain a controlled Setup below 1.0.0 for upgrade and downgrade-refusal checks, then repeat sections 5-13 against the exact official Draft Setup and complete five-asset identity.`

The test installation, disposable installed data, unknown sentinel, and this
run's temporary legacy-import directory were removed after verification. The
Windows release matrix gate remains `Fail`: this local source run has no exact
official Draft identity, workflow, five-asset hashes, SBOMs, or provenance.
