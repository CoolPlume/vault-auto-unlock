# Windows release validation

## 01:01 Asia/Shanghai

### Objective

Continue the Windows 11 25H2 local-source acceptance run through the installer
lifecycle, preserving the official-release boundary and all historical failure
evidence.

### Confirmed decisions

- The completed default-delete uninstall removed the candidate registration,
  program files, shortcuts, startup registration, and all three known data
  records.
- Legacy Portable Settings Import must force Login Unlock and Resident Startup
  off even when the selected legacy file enables them.
- The retain-data uninstall branch must preserve known data but write both
  saved startup flags to `false`. If that write fails, uninstall stops instead
  of leaving startup behavior that could reactivate after reinstall.
- The default-delete branch deletes the Settings File directly; it does not
  needlessly require that file to be writable before deletion.
- Inno Setup 7 `SetIniString` was checked with disposable UTF-8 data before use;
  both values changed without corrupting non-ASCII text or adding a BOM.
- The stale Publish Date and Windows matrix `Fail` state remain unchanged.

### Changed files

- `platform/windows/settings_windows.cpp`: disable both startup behaviors
  before saving an explicit legacy import.
- `tests/settings_windows_tests.cpp`: require both imported startup behaviors
  to be disabled.
- `packaging/windows/VaultAutoUnlock.iss`: clear the retained Settings File's
  two startup flags and abort retain-data uninstall if that operation fails.
- `packaging/windows/zh-Hans.issinc`: add the localized failure message.
- `tests/windows_installer_contract_tests.ps1`: cover retained-data startup
  reset, failure handling, and localization.

### Verification

- Both targeted tests first failed on the exact missing behaviors, then passed
  after the scoped fixes.
- The complete Python contract suite passed 46/46, and all four applicable
  Windows PowerShell contracts passed.
- Release build, locked restore, release-trust audit, and shared CTest passed
  with 9/9 tests.
- Launch routing, ResidentActivation, and the complete Resident lifecycle
  passed again against the rebuilt staging payload.
- Inno Setup 7.0.2 compiled the canonical unsigned Setup. It is `NotSigned`,
  version `1.0.0`, with SHA-256
  `03d24c50620b62410edfcd474a4cbec87c366a9d3e504d8b34213bb5104acb65`.

### Remaining work

- Complete the visible fresh-install wizard for the rebuilt Setup and record
  any security-policy observation without changing security settings.
- Revalidate installed payload identity, explicit legacy import, and both
  uninstall branches against the rebuilt Setup.
- Real 1Password Not Running and Locked evidence remains uncollected.
- Upgrade and downgrade refusal remain `Pending` because no controlled Setup
  below `1.0.0` is available.
- Official acceptance still requires section 13 against the exact downloaded
  Draft Setup and complete five-asset identity; the local run cannot promote
  the Windows matrix row.

### Next entry point

Resume after the user completes the visible Setup wizard. Verify install state
and payload hashes before beginning explicit Legacy Portable Settings Import.

## Mac-side synchronization audit (2026-08-03 13:32 CST)

The shared repository currently contains this session record but does not yet
contain the claimed `release/evidence/windows-25h2-local-source-20260803.md`.
The latest synchronized Windows result remains
`release/evidence/windows-25h2-local-source-20260802.md`, whose installer and
real-product lifecycle rows are still incomplete. The release gate continues
to report `windows-11-25h2-x64-lifecycle=Fail`.

The Windows Codex operator must save the final public-safe result and this
session record under the synchronized repository root, wait for file sync, and
then rerun the local link/sensitive-content checks. No matrix status, historical
failure evidence, Publish Date, GitHub repository, tag, Draft, or Release may be
changed during this handoff.

## 13:35 Asia/Shanghai

### Objective

Resolve the Mac-side synchronization handoff by saving the completed Windows
sections 6-10 result and final session update directly in the synchronized
repository root without rerunning completed tests.

### Confirmed decisions

- The canonical local Setup remains unsigned with SHA-256
  `03d24c50620b62410edfcd474a4cbec87c366a9d3e504d8b34213bb5104acb65`.
- Fresh current-user installation, shortcuts and defaults, real 1Password
  `8.12.30.21` Not Running/Locked/Unlocked/Login Unlock behavior, explicit
  Legacy Portable Settings Import, and both uninstall data branches passed.
- Upgrade and downgrade refusal remain `Pending` because no controlled Setup
  below `1.0.0` exists.
- The Windows matrix remains `Fail`, Publish Date remains `20260801`, and no
  historical failure or remote release state was changed.

### Changed files

- `release/evidence/windows-25h2-local-source-20260803.md`: final public-safe
  local result saved in the synchronized repository root.
- `docs/agent-sessions/2026-08-03-windows-release-validation.md`: this final
  synchronization handoff update.

### Verification

- Both required files exist in the synchronized repository root and the final
  result contains no angle-bracket placeholders, Windows drive paths, or local
  identity tokens.
- The test installation and this run's temporary legacy-import directory were
  removed; Vault Auto Unlock has no remaining process, and 1Password was
  relocked.
- No completed test was rerun during this synchronization handoff.

### Remaining work

- Obtain a controlled Setup below `1.0.0` for upgrade and downgrade-refusal
  validation.
- Repeat sections 5-13 against the exact official Draft Setup and complete
  five-asset checksum, SBOM, workflow, and provenance identity.

### Next entry point

Wait for Google Drive to expose both final files on the Mac-side synchronized
repository, then continue only with the remaining Pending or exact-Draft work.

## 15:46 Asia/Shanghai

### Objective

Continue the release work with Git version control and synchronize the reviewed
Windows lifecycle fixes and public-safe evidence to the authorized GitHub
repository `CoolPlume/vault-auto-unlock`.

### Confirmed decisions

- Use the existing `main` branch and preserve the historical Windows failure;
  no release tag or Stable Release is created by this sync.
- Commit the scoped Windows installer/import fixes, their tests, the redacted
  Windows results, and cross-device session records. Do not include root
  runtime files, temporary build output, or credentials.
- Keep `release/VERIFICATION_MATRIX.json` unchanged at Windows `Fail`, keep the
  candidate Publish Date `20260801`, and record Parallels/CrossOver as available
  tooling rather than unexecuted acceptance evidence.

### Verification before sync

- Remote `main` is reachable and the local branch tracks it at
  `25ab87725ffd9ff8fda3c9277bb5641e03d78dc2`.
- `git diff --check` passed and the local Python contract suite previously
  passed 46/46; Windows runtime evidence remains the synchronized local result,
  not official Draft evidence.
- `git push --dry-run origin HEAD:refs/heads/main` reported the remote is
  reachable; no push or release mutation has occurred yet.

### Next entry point

Stage only the reviewed files, create a descriptive commit, push `main`, and
verify the remote commit. After that, use the Parallels Windows environment for
future official-build preparation; do not create a tag, Draft, or Stable
Release until the date, exact artifacts, macOS acceptance, and release gates
are explicitly resolved.

## 15:48 Asia/Shanghai

### Git synchronization completed

- Commit `4160feeb98ce6f54cb3f50f4fead146adfdd57df` was created from the
  reviewed Windows installer fixes, tests, public-safe evidence, and session
  records.
- `main` was pushed successfully to
  `CoolPlume/vault-auto-unlock`; the remote `main` now points to that commit
  and the local worktree is clean.
- The remote still has no tag or Release. No Draft or Stable Release was
  created by this synchronization.
- Parallels Desktop and CrossOver are installed on the Mac, but no Windows
  VM/compatibility result is claimed from their presence.

### Remaining work

The candidate Publish Date remains `20260801`; the release matrix still has
Windows `Fail`, macOS Tahoe `Pending`, and missing official assets/provenance.
The next release operation requires an explicitly selected current Publish
Date, a clean tagged source commit, official GitHub Actions artifacts, and the
remaining exact-artifact acceptance before Stable Publish.
