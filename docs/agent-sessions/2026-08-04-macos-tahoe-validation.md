# macOS Tahoe exact-Draft validation

## 00:02 Asia/Shanghai

### Objective

Continue real-host acceptance of the exact official Build Sequence 1 macOS
Draft DMG without publishing the Stable Release or weakening system security.

### Confirmed decisions

- The user explicitly authorized installing and running the official unsigned
  DMG. This authorization does not extend to changing global Gatekeeper state,
  resetting TCC, deleting application data, or entering a real credential.
- The exact official DMG is
  `VaultAutoUnlock-macOS-arm64-20260803-v1.0.0.dmg`, SHA-256
  `5ad6b7dbf46cab604d9b054e30dfaf6fa460063254749aa636a883041e0db1b5`.
- The installed `/Applications` application matches the mounted Draft
  executable, SHA-256
  `7c235b8d5ae0c0ef0c196a5ec98c402d180db42cf32a95c79e60bba9f3a02aed`.
- Existing application data was neither read nor deleted. The Management
  Window showed that a saved credential is present, but no credential value
  was inspected or recorded.
- The lifecycle gate remains `Pending`. In particular, the current host has
  Gatekeeper assessments disabled and neither the DMG nor installed app has a
  quarantine attribute, so this run cannot prove the unsigned first-open
  rejection and Open Anyway flow.
- The current replacement over pre-existing real data is an informative
  retention observation, not the required controlled older-version upgrade
  evidence.

### Changed files

- This session record only.

### Verification

- Host: macOS `26.5.2` build `25F84`, arm64.
- Installed identity: semantic version `1.0.0`, build `20260803.1`, arm64,
  bundle ID `com.ziruo.vaultautounlock`.
- Trust identity: strict deep code-signature verification passed; the app has
  an ad-hoc Hardened Runtime signature and no Team ID.
- Stable 1Password sample: `8.12.30` / build `8.12.30`. This is an acceptance
  sample only, not a general compatibility claim.
- The installed app launched successfully. Accessibility was `Granted`, and
  refreshing the permission state kept it `Granted` without restart.
- Saved Login Unlock and Resident Startup were both off. The application
  reported the login item as matching settings with no registration present;
  host inspection found no Vault Auto Unlock background-task registration.
- With Close Preference set to Ask, closing the Management Window displayed
  Resident, Exit, and Cancel choices with Remember unchecked.
- Choosing Resident kept the same process alive as a menu-bar-style UIElement.
  Opening the installed app from Finder restored the Management Window in the
  same process. Direct Quit then removed the process within the two-second
  bound.
- A separate run chose Exit from the Close Choice and terminated normally.
- The Uninstall Data Choice was observed to default to removing known data;
  no uninstall action was started.
- `probe` completed without an Accessibility error and reported a verified
  1Password process with no compatible visible unlock target. It did not
  submit a credential.
- `spctl --status` reported assessments disabled. Assessment accepted the app
  only with `override=security disabled`; quarantine metadata was absent from
  both the exact DMG and installed app.
- The checked-in verification matrix was not changed: macOS Tahoe remains
  `Pending`, and Windows 11 25H2 remains the historical `Fail`.
- The duplicate local Xcode cache app was temporarily removed from Launch
  Services only to disambiguate UI automation, then restored and registered
  before the session ended.

### Remaining work and next entry point

- Before real unlock testing, the user must resolve the currently open
  1Password edit state, then lock and completely quit 1Password. The agent must
  not decide whether that user-owned edit is saved or discarded.
- Obtain a genuine quarantined copy of the exact official DMG on a host with
  Gatekeeper enabled and observe the preferred Open Anyway flow. Do not change
  global security settings without fresh action-time authorization.
- Exercise first-time Accessibility authorization and recovery guidance without
  automated TCC reset.
- Hand off all real credential entry to the user, then cover Not Running,
  Locked, Already Unlocked, Manual Unlock, and actual Login Unlock behavior.
- Complete the real login-item four-state matrix, including actual login-item
  launches, and the Resident Startup cases.
- Use controlled synthetic state for fresh installation, older-version
  replacement upgrade, public-identity migration, and both uninstall data
  branches. Obtain fresh confirmation immediately before any delete-data
  uninstall action.
- Do not create a Pass Evidence Record or update the matrix until every
  required real-host row passes. Stable Publish remains blocked independently
  by the Windows lifecycle `Fail`.

## 00:18 Asia/Shanghai

### Continuation check

- The exact installed executable was not running at the start of this check;
  1Password's own background process remained present.
- A read-only `probe` through the installed official executable again reported
  one verified 1Password process, zero visible windows, zero secure fields,
  zero submit buttons, and zero compatible targets. No credential was
  submitted.
- The working tree, remote branch, pull request, and verification matrix were
  unchanged. The next action requiring user confirmation is the real manual
  unlock test, which would submit the locally saved password to the local
  1Password process without exposing it in output.

## 00:39 Asia/Shanghai

### Confirmed manual unlock attempt

- The user explicitly confirmed the action immediately before execution.
- The exact installed official executable ran `test --timeout 30` and returned
  exit code `0`.
- A subsequent sanitized `probe` observed one visible 1Password window, zero
  secure fields, zero submit buttons, and zero compatible locked targets. No
  window text or credential value was read.
- Exit code `0` is the success family for the product's `Unlocked` and
  `AlreadyUnlocked` outcomes. The separate Last Result was intentionally not
  read before the post-probe, so this run is recorded as a successful manual
  unlock attempt with the exact outcome branch left unclaimed.
- The official UI test process was stopped, the duplicate development app was
  restored and re-registered, and no release matrix or Draft state changed.

### Remaining work

- Capture separate Locked and Already Unlocked observations with a fresh
  action-time confirmation as needed, without reading 1Password window text.
- Complete Login Unlock/resident startup at actual OS login, controlled upgrade,
  migration, uninstall branches, and the Gatekeeper first-open flow before any
  macOS Pass Evidence Record is created.

## 00:43 Asia/Shanghai

### Unlock outcome coverage

- The user confirmed the first real test immediately before it ran. The exact
  official executable's `test --timeout 30` returned exit code `0`; the
  following sanitized probe saw one visible 1Password window with zero secure
  fields and zero submit buttons. This is recorded as a successful manual
  unlock attempt without claiming an unobserved Last Result branch.
- A second `test --timeout 30` ran while the visible 1Password window remained
  unlocked. It returned exit code `0`, and the immediate non-sensitive Last
  Result was `already_unlocked`. No 1Password window text was read.
- The separate Locked branch still needs a user-initiated lock followed by a
  fresh test. Login Unlock, controlled upgrade/migration, uninstall, and
  Gatekeeper first-open gates remain open; the matrix remains unchanged.

## 00:49 Asia/Shanghai

### Locked branch

- After the user locked 1Password without entering a password, the sanitized
  probe observed one visible window, one secure field, one compatible target,
  and no readable field content.
- The exact installed official executable ran `test --timeout 30` and returned
  exit code `0`; the immediate non-sensitive Last Result was `unlock_success`.
- No 1Password text or password value was read. The Locked -> Unlocked branch
  is now directly observed on the Tahoe host.
- The Not Running branch remains. It requires a normal user-initiated quit of
  1Password; the agent will not force-terminate the password manager because
  that could discard an unobserved edit.

## 13:00 Asia/Shanghai

### Objective

Record and diagnose the exact Official Draft failure in the real 1Password Not Running
branch without weakening host security, reading private application content, or changing
release status.

### Confirmed decisions

- A true Not Running state was established before testing: the sanitized probe observed
  zero verified processes, windows, secure fields, buttons, and compatible targets and
  returned exit code `17`.
- The exact installed Official Draft executable then ran `test --timeout 30`. It returned
  exit code `7`, and the non-sensitive Last Result was `timeout_no_password_field`.
- Immediately after that timeout, a sanitized probe observed one verified process, one
  visible window, one secure field, and one compatible target. This establishes that
  1Password became available only after the bounded operation had failed.
- A second clean Not Running attempt used the saved 90-second timeout through
  `test --timeout 90`. It returned exit code `7` after 91 seconds with Last Result
  `timeout_no_password_field`.
- This is an exact-Draft lifecycle failure. The current DMG must not receive macOS Pass
  evidence, and Stable publication remains blocked. No immutable evidence was replaced.

### Changed files

- `docs/agent-sessions/2026-08-04-macos-tahoe-validation.md`

### Verification

- A post-failure sanitized `probe` at 13:00 observed one verified 1Password process, one
  visible window, one secure field, zero submit buttons, and one compatible target.
- No 1Password window text, Settings File content, or password value was read or recorded.
- The checked-in verification matrix remains unchanged: macOS Tahoe is `Pending`, and
  Windows 11 25H2 retains its historical `Fail`.

### Remaining work and next entry point

- Build an agent-runnable, seconds-scale red/green feedback loop at the macOS 1Password
  Window Request seam before changing implementation.
- Diagnose whether the cold-launch request depends on an asynchronous completion or main
  run-loop activity that the synchronous headless unlock operation does not service.
- If a source change is required, retire this failed unpublished Draft through the
  documented abandonment process, increment the Build Sequence, build a new five-asset
  Official Draft, and rerun acceptance against that exact artifact.
- Gatekeeper first-open, controlled upgrade and migration, actual login-item scenarios,
  and both uninstall branches remain open independently of this failure.
