# Windows 11 25H2 Local Run Result

This is a public-safe summary for a local diagnostic or acceptance-preparation
run. It is not a Pass Evidence Record and cannot promote a Release Verification
Matrix gate. Replace every angle-bracketed placeholder or mark it `Not run`.
Never include a password, Settings File content, user or machine name, private
path, PID, window handle, raw diagnostics, token, or security-policy secret.

## Identity

- Result status: `<Pass | Fail | Incomplete>`
- Observed at (UTC): `<YYYY-MM-DDTHH:MM:SSZ>`
- Host: `Windows 11 25H2 x64, build <26200+>, UBR <number>`
- Input type: `<Local source build | Exact official Draft Setup>`
- Semantic Version: `<x.y.z>`
- Publish Date in candidate metadata: `<YYYYMMDD>`
- Source commit: `<40-character SHA | Not available for local non-Git workspace>`
- Workflow run: `<public URL | Not applicable to local build>`
- VaultAutoUnlock.exe SHA-256: `<64-character SHA>`
- Payload manifest SHA-256: `<64-character SHA>`
- Setup file name: `<exact name | Not built>`
- Setup SHA-256: `<64-character SHA | Not built>`
- Security-policy observation: `<Allowed | SmartScreen warning | Defender detection | Smart App Control blocked | Enterprise policy blocked>`

## Automated Results

| Check | Result | Public-safe observation |
| --- | --- | --- |
| Release build and locked restore | `<Pass | Fail | Not run>` | `<summary>` |
| Shared CTest suite | `<Pass | Fail | Not run>` | `<passed/total or failure summary>` |
| Windows source/contracts | `<Pass | Fail | Not run>` | `<summary>` |
| Release trust and payload audit | `<Pass | Fail | Not run>` | `<summary>` |
| Launch-routing smoke | `<Pass | Fail | Not run>` | `<summary>` |
| ResidentActivation smoke | `<Pass | Fail | Not run>` | `<summary>` |
| Full Resident lifecycle smoke | `<Pass | Fail | Not run>` | `<summary>` |
| Second-instance redirection | `<Pass | Fail | Not run>` | `<secondary exited 0; one long-lived process; original window reopened>` |

## Installer Lifecycle

| Check | Result | Public-safe observation |
| --- | --- | --- |
| Unsigned Setup status | `<Pass | Fail | Not run>` | `<NotSigned or mismatch>` |
| Fresh current-user install | `<Pass | Fail | Not run>` | `<fixed path; no UAC; Installed apps record>` |
| Shortcut/default options | `<Pass | Fail | Not run>` | `<Start menu; desktop checked; launch unchecked>` |
| Manual upgrade and data retention | `<Pass | Fail | Pending | Not run>` | `<summary>` |
| Downgrade refusal | `<Pass | Fail | Pending | Not run>` | `<summary>` |
| Legacy Portable Settings Import | `<Pass | Fail | Pending | Not run>` | `<source retained; no scan/sync; Last Result excluded>` |
| Uninstall with default data removal | `<Pass | Fail | Not run>` | `<known data and executable cleanup>` |
| Uninstall with data retained | `<Pass | Fail | Not run>` | `<known data retained; no executable payload>` |

## Product Runtime

| Check | Result | Public-safe observation |
| --- | --- | --- |
| 1Password not running | `<Pass | Fail | Not run>` | `<bounded request/result>` |
| 1Password locked | `<Pass | Fail | Not run>` | `<unlock outcome; no credential copied>` |
| 1Password already unlocked | `<Pass | Fail | Not run>` | `<no duplicate submission>` |
| Login Unlock | `<Pass | Fail | Not run>` | `<one attempt; expected visibility>` |
| Resident Startup and reopen | `<Pass | Fail | Not run>` | `<hidden host; Resident Surface; reopen>` |
| Close Choice and Direct Quit | `<Pass | Fail | Not run>` | `<bounded non-sensitive outcome>` |

## Scope And Redactions

- Explorer restart: `<Pass | Fail | Not run>`
- OS shutdown: `<Pass | Fail | Not run>`
- Advisory-range Windows versions: `Untested by release policy`
- Repository root runtime data: `Not read or modified`
- Redactions applied: `<yes | no>`
- Redacted fields: `<paths, identity, PID, handles, raw diagnostics, other>`
- Failure summary: `<public-safe concise summary | None>`
- Follow-up required: `<bounded next action>`

If `Input type` is `Local source build`, keep the release gate at `Source`,
`Pending`, or its existing `Fail` state. For an exact official Draft result,
create a separate machine-checked
[`pass-gate-evidence.md`](pass-gate-evidence.md) record only after every required
identity, hash, provenance, workflow, host, and lifecycle condition passes.
