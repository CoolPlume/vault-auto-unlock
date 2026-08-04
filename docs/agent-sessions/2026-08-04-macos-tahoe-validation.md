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
  documented abandonment process, select new Release Metadata for the actual publication
  date, build a new five-asset Official Draft, and rerun acceptance against that exact
  artifact.
- Gatekeeper first-open, controlled upgrade and migration, actual login-item scenarios,
  and both uninstall branches remain open independently of this failure.

## 13:42 Asia/Shanghai

### Objective

Diagnose and fix the exact-Draft Not Running timeout through a deterministic,
credential-free feedback loop while preserving the failed artifact result and all release
trust boundaries.

### Confirmed decisions

- The 1Password Window Request itself is not delayed by the absence of a main run loop.
  A temporary LSUIElement target launched while the caller's main thread remained blocked,
  with both null and non-null completion handlers.
- The root cause is process discovery. The failed Draft repeatedly read
  `NSWorkspace.runningApplications`; the macOS SDK states that this property changes only
  while the main run loop runs in a common mode. Headless `test` and `autounlock` execute
  synchronously without that run loop, so they retained the pre-launch empty snapshot.
- A credential-free harness repeatedly proved the distinction: the target marker existed
  while `NSWorkspace.runningApplications` remained empty and
  `NSRunningApplication.runningApplicationsWithBundleIdentifier` returned the live target.
- macOS process discovery now uses the live bundle-identifier class query. Production still
  rechecks the bundle identifier, process ID, executable path, and the existing official
  1Password Team ID signature requirement for every candidate. No identity or credential
  submission rule was relaxed.
- The regression test launches an ad-hoc LSUIElement fixture with no UI or user data,
  records its exact PID in a temporary marker, proves that the live discovery seam sees
  that PID while the headless main thread blocks, and proves that the fixture exits.
- The current Official Draft DMG remains failed and unchanged. A local source fix and local
  app build are not Pass Evidence and cannot rehabilitate or replace that artifact.

### Changed files

- `CMakeLists.txt`
- `platform/macos/process_verify.h`
- `platform/macos/process_verify.mm`
- `tests/fixtures/RunningApplicationProbe-Info.plist.in`
- `tests/fixtures/running_application_probe_macos.mm`
- `tests/running_application_discovery_macos_tests.mm`
- `.scratch/github-release-packaging/issues/10-accept-macos-release-lifecycle.md`
- `docs/agent-sessions/2026-08-04-macos-tahoe-validation.md`

### Verification

- The final exact-PID regression test was run once with the old snapshot implementation
  and failed only its live-discovery assertion; after restoring the fix it passed.
- Two concurrent groups of five repeated focused tests passed, covering duplicate bundle
  identifiers without sharing marker files or process identity.
- A fresh Release build directory and first LaunchServices registration passed the focused
  test. Debug and Release builds each passed all 12 CTest cases.
- The Python contract suite passed all 49 tests. The macOS SwiftUI frontend contract,
  localization catalog, and release-trust audit tests passed.
- Temporary `[DEBUG-...]` instrumentation was removed. No real Settings File content,
  password, or 1Password accessibility text was read or recorded.

### Remaining work and next entry point

- Commit and push the source fix and public-safe records to PR #4 after final read-only
  review and tracked-source audit.
- Do not update the macOS matrix row to Pass. Retire the failed unpublished Draft through
  the documented abandonment procedure, advance the candidate identity as required by the
  release policy, and build a new five-asset Official Draft from an eligible clean commit.
- Re-run the original real Not Running scenario only against the new exact Official Draft.
  The current 1Password process did not honor normal automated Quit requests; no force
  termination was used as a substitute.
- Gatekeeper first-open, controlled upgrade and migration, actual login-item scenarios,
  both uninstall branches, and the historical Windows lifecycle failure continue to block
  Stable publication.

## 13:54 Asia/Shanghai

### Objective

Close the source-fix review findings, revalidate the clean macOS builds, and preserve the
correct audit boundary between this fix and replacement-candidate release operations.

### Confirmed decisions

- The discovery helper is explicitly internal and returns candidates named as unverified;
  `GetVerifiedProcesses` remains the only production result surface and still applies the
  official bundle and Team ID code requirement to every candidate.
- The test fixture now writes its PID to a same-directory temporary file and publishes it
  with an atomic rename. It removes both temporary and published marker paths when it exits.
  The test accepts only a complete newline-terminated PID and no longer treats an unknown
  PID as proof that the fixture exited.
- The exact Build Sequence 1 Draft failure must be retained as public-safe `Fail` history
  before Draft retirement. Its currently checked-in `Pending` matrix row cannot be silently
  cleared when a replacement matrix is initialized.
- The source change invalidates all evidence bound to the old source commit, workflow run,
  and five asset hashes. The replacement candidate must be rebuilt by GitHub Actions and
  fully revalidated; local build results remain Source only.
- A replacement candidate created on `20260804` uses Publish Date `20260804` and Build
  Sequence `0`. If rebuilding crosses another Asia/Shanghai date, that actual date is used
  and its sequence likewise starts at `0`.
- The Windows historical `Fail` remains a Stable publication blocker across the candidate
  reset. This source-fix commit does not modify the matrix, Release Metadata, readiness
  record, Draft, tag, or published state.

### Changed files

- `CMakeLists.txt`
- `platform/macos/process_verify.h`
- `platform/macos/process_verify.mm`
- `tests/fixtures/RunningApplicationProbe-Info.plist.in`
- `tests/fixtures/running_application_probe_macos.mm`
- `tests/running_application_discovery_macos_tests.mm`
- `.scratch/github-release-packaging/issues/10-accept-macos-release-lifecycle.md`
- `docs/agent-sessions/2026-08-04-macos-tahoe-validation.md`

### Verification

- Fresh Ninja Debug and Release builds each passed all 12 CTest cases.
- The focused regression passed 10 consecutive times in each configuration and eight
  concurrent Debug executions; no fixture marker remained afterward.
- The Python contract suite passed all 49 tests. The macOS localization catalog passed all
  183 keys, the SwiftUI frontend contract passed, and the macOS release-trust integration
  test passed.
- The tracked-source audit passed all 403 tracked paths, and the staged diff passed its
  whitespace and sensitive-content checks.
- The release gate still reports macOS `Pending` and Windows `Fail`.
- Commit and push remain to be completed.

### Remaining work and next entry point

- Complete the remaining source and release-contract checks, commit this narrowly scoped
  fix, and update PR #4.
- In a separate auditable release-history change, record the old exact-Draft macOS `Fail`
  before any abandonment or candidate reset.
- Draft retirement still requires action-time authorization bound to the exact unpublished
  Draft. Only after retirement may the replacement metadata, canonical tag, five official
  assets, and complete verification cycle be created.

## 14:08 Asia/Shanghai

### Objective

Diagnose and remove the macOS CodeQL production-build blocker exposed after the process
discovery fix was pushed to PR #4, without weakening the official arm64 artifact contract.

### Confirmed decisions

- The previous and current PR runs both failed the macOS production DMG step before any
  compilation. The workflow's pre-CodeQL check observed an arm64 runner, while the same
  job's post-initialization packager observed `uname -m` as `x86_64`.
- CodeQL's C/C++ tracer injects its library into the build shell and runs that process under
  Rosetta. Ambient process architecture is therefore not reliable evidence of the physical
  runner architecture inside the traced step.
- The runner check now clears `DYLD_INSERT_LIBRARIES` only for an absolute-path system probe
  that must successfully execute `/usr/bin/uname` as arm64. An Intel host cannot satisfy
  that probe. The production Xcode build remains inside the CodeQL tracing environment.
- The packager's later `lipo` check and release-trust audit continue to require the final
  executable to be arm64-only. No x86_64 or Universal 2 artifact is accepted.
- A `--verify-runner-only` diagnostic mode provides a seconds-scale feedback loop without
  creating an artifact. The regression test supplies a controlled translated-process view
  that reports Darwin with `uname -m` equal to `x86_64`.

### Changed files

- `packaging/macos/build_dmg.sh`
- `tests/macos_release_trust_tests.sh`
- `.scratch/github-release-packaging/issues/08-build-official-release-workflows.md`
- `docs/agent-sessions/2026-08-04-macos-tahoe-validation.md`

### Verification

- Before the architecture fix, the minimized regression test exited `1` with the exact
  GitHub symptom: `the release runner must be arm64 (got x86_64)`.
- After the fix, the same regression path passed, the real-host runner-only check passed,
  both changed shell files passed `bash -n`, and the complete macOS release-trust integration
  test passed.
- A complete local Xcode Release DMG build passed with the checked-in `20260803` metadata;
  its arm64-only app, ad-hoc Hardened Runtime identity, unsigned DMG, and local trust audit
  all passed. This is local Source evidence, not an official release asset.
- The broader contracts, tracked-source audit, commit, push, and replacement GitHub CodeQL
  result remain to be completed.

### Remaining work and next entry point

- Rerun release contracts and the tracked-source audit after this shell change.
- Commit and push this CI-specific fix separately from the process discovery fix, then wait
  for all three CodeQL jobs on the new PR head.
- Do not treat a passing PR CodeQL run as release-candidate evidence or change the existing
  Draft, matrix, Release Metadata, tag, or Stable publication state.

## 14:35 Asia/Shanghai

### Objective

Resolve the Swift CodeQL compatibility failure on PR #4 while preserving separate
arm64 coverage for the macOS C/C++ and Swift production surfaces.

### Confirmed decisions

- The current CodeQL run passed macOS C/C++ and failed only the Swift shard with
  `no-source-code-seen-during-build` under the macOS 26/Xcode 26.6 environment.
- The Swift shard will use the GitHub-hosted `macos-15` arm64 runner, whose default
  toolchain is Xcode 16.4; the C/C++ shard remains on `macos-26`.
- This is a CI compatibility change, not a release trust or artifact-policy change.
  The verification matrix, Release Metadata, Draft, tag, and Stable publication state
  remain unchanged.

### Changed files

- `.github/workflows/codeql.yml`
- `tests/release_workflow_contract_tests.py`
- `docs/agent-sessions/2026-08-04-macos-tahoe-validation.md`

### Verification

- The focused CodeQL workflow contract suite passed all 8 tests after the change.
- `git diff --check` passed.
- The replacement CodeQL run has not yet started; the previous Swift failure remains
  historical evidence until the new run completes.

### Remaining work and next entry point

- Commit and push this workflow fix, then wait for the replacement CodeQL run and inspect
  all three shards.
- Keep the old exact-Draft macOS lifecycle failure and Windows lifecycle `Fail` visible;
  neither is rehabilitated by CI success.
- Do not publish Stable or create replacement release assets until the separate release
  history and lifecycle gates are completed.

## 15:47 Asia/Shanghai

### Objective

Resolve the second Swift CodeQL failure without weakening the independent C++ coverage
or the official macOS packaging path.

### Confirmed decisions

- Replacement run `30884625094` passed Windows C++ and macOS C++.
- Its macOS Swift shard reached the build step on arm64 `macos-15`/Xcode 16.4 but
  failed before CodeQL analysis because the full Xcode target compiled C++ and reported
  that `std::stop_token` was unavailable. This is a toolchain/build-surface mismatch,
  not a Swift source analysis result.
- The Swift shard now invokes `swiftc -emit-module` against the production
  `OnePasswordAutoUnlockApp.swift` and the real Objective-C bridge header. The complete
  C++/Objective-C++ app and DMG build remains the responsibility of the macOS C++ shard
  on `macos-26`.

### Changed files

- `.github/workflows/codeql.yml`
- `tests/release_workflow_contract_tests.py`
- `docs/agent-sessions/2026-08-04-macos-tahoe-validation.md`

### Verification

- The production Swift source passed a local Xcode `swiftc -typecheck` and
  `swiftc -emit-module` command with the checked-in bridge header and macOS 15 target.
- The replacement CodeQL run's Windows C++ and macOS C++ jobs passed; the Swift job
  failed only at the old full-target build step and did not produce a Swift analysis.
- The verification matrix, Release Metadata, Draft, tag, and Stable publication state
  remain unchanged.

### Remaining work and next entry point

- Run the focused workflow contracts, commit and push this Swift-shard build change,
  then inspect the next CodeQL run's Swift Analyze result.
- Keep Stable publication blocked until the macOS and Windows real-host lifecycle rows
  are independently replaced with exact-Draft evidence and the strict five-asset gate
  passes.

## 16:05 Asia/Shanghai

### Objective

Make the isolated Swift CodeQL compile produce an extractor-visible Swift compilation
unit after the module-only invocation still yielded no Swift source database.

### Confirmed decisions

- Run `30889871038` proved the isolated `swiftc -emit-module` command succeeds, but
  CodeQL 2.26.2 finalized with `no-source-code-seen-during-build`.
- The Swift shard now uses `swiftc -c` to emit a real object file for the production
  Swift source while retaining the bridge header, arm64 target, and macOS 15 SDK.
- C++ and Objective-C++ coverage remains in the independent macOS 26 shard; no release
  artifact or lifecycle gate is changed.

### Changed files

- `.github/workflows/codeql.yml`
- `tests/release_workflow_contract_tests.py`
- `docs/agent-sessions/2026-08-04-macos-tahoe-validation.md`

### Verification

- Local Xcode `swiftc -c` compilation of `OnePasswordAutoUnlockApp.swift` passed and
  produced an arm64 object file.
- The prior run's Windows C++ and macOS C++ jobs passed; Swift analysis remained the
  only failed shard.

### Remaining work and next entry point

- Run the workflow contract suite, commit and push this extractor-specific change, then
  inspect the next Swift CodeQL Analyze result.

## 15:55 Asia/Shanghai

### Objective

Check whether the local Parallels environment can provide the required Windows 11
25H2 x64 acceptance host before attempting the exact Setup lifecycle.

### Confirmed decisions

- The available Parallels guest is Windows 11 on an ARM64 virtual machine (`cpu type=arm`,
  `BIOS type=efi-arm64`), while the release gate requires Windows 11 25H2 x64 build
  26200 or later. It cannot produce x64 lifecycle evidence.
- The guest was stopped before this check. A start attempt was canceled by Parallels;
  no guest files, security settings, or application data were changed.
- The Windows matrix remains historical `Fail`; no local ARM64 or emulated result may be
  relabeled as the required x64 `Pass`.

### Changed files

- `docs/agent-sessions/2026-08-04-macos-tahoe-validation.md`

### Verification

- Read-only `prlctl list --info` confirmed the guest architecture and stopped state.
- No Windows Setup was installed and no Windows evidence was created.

### Remaining work and next entry point

- Push the Swift CodeQL fix once GitHub connectivity returns and confirm its Analyze job.
- Obtain an eligible Windows 11 25H2 x64 host or a GitHub-hosted/manual acceptance path,
  then use the exact official Setup and the runbook to replace the historical failure.
- Stable publication remains blocked until both platform lifecycle rows and the strict
  exact-five-asset gate pass.

## 16:26 Asia/Shanghai

### Objective

Replace the unsupported raw Swift compiler invocation in the CodeQL Swift shard with a
supported SwiftPM build while preserving production-source coverage.

### Confirmed decisions

- CodeQL run `30890982792` still reports `no-source-code-seen-during-build` for Swift;
  Windows C++ and macOS C++ remain independent shards.
- The Swift shard now creates an ephemeral SwiftPM package inside the checkout,
  copies the production Swift source and bridge declarations byte-for-byte, supplies
  only a compile-time Objective-C bridge stub, and invokes `swift build --arch arm64`.
- This CI-only change does not alter product code, Release Metadata, the verification
  matrix, the Official Draft, the tag, or Stable publication state.

### Changed files

- `.github/workflows/codeql.yml`
- `tests/release_workflow_contract_tests.py`
- `docs/agent-sessions/2026-08-04-macos-tahoe-validation.md`

### Verification

- A local SwiftPM reproduction compiled the copied production Swift file and bridge
  header successfully on arm64 macOS.
- `python3 -m unittest tests.release_workflow_contract_tests -v`: 8/8 passed.
- `git diff --check`: passed.
- The temporary reproduction directory was moved outside the repository and is not
  tracked.

### Remaining work and next entry point

- Commit and push this workflow change, then inspect the replacement CodeQL Swift
  Analyze result.
- Keep Stable publication blocked until macOS Tahoe and Windows 11 25H2 x64 lifecycle
  rows have exact-Draft real-host Pass evidence and the strict five-asset gate passes.

## 16:41 Asia/Shanghai

### Objective

Correct the SwiftPM CodeQL workflow shell parse failure observed after the first
supported-build change was pushed.

### Confirmed decisions

- Run `30892502645` failed both macOS matrix jobs at the shared build step because the
  generated-file heredoc delimiters were indented after YAML block normalization; the
  shell rejected the script before either platform build started.
- The two generated files and their `EOF` delimiters are now aligned at the normalized
  shell line start. Product source and release state remain unchanged.

### Changed files

- `.github/workflows/codeql.yml`
- `tests/release_workflow_contract_tests.py`
- `docs/agent-sessions/2026-08-04-macos-tahoe-validation.md`

### Verification

- `python3 -m unittest tests.release_workflow_contract_tests -v`: 8/8 passed.
- The YAML-decoded `Trace the production macOS build` script passed `bash -n`.
- `git diff --check`: passed.

### Remaining work and next entry point

- Commit and push the heredoc correction, then inspect the replacement run's three
  CodeQL jobs.
- Do not change the Draft, tag, Release Metadata, matrix, or Stable state while the
  independent real-host lifecycle gates remain open.

## 17:11 Asia/Shanghai

### Objective

Close the final static review finding before merging the macOS CodeQL workflow.

### Confirmed decisions

- The temporary SwiftPM manifest now declares macOS `15.0`, matching the product
  deployment floor and the existing AppKit/SwiftUI target.
- The temporary package now symlinks production Swift and Objective-C bridge
  declarations so CodeQL locations remain on tracked source paths, then
  byte-compares those sources before building.

### Changed files

- `.github/workflows/codeql.yml`
- `tests/release_workflow_contract_tests.py`
- `docs/agent-sessions/2026-08-04-macos-tahoe-validation.md`

### Verification

- `python3 -m unittest tests.release_workflow_contract_tests -v`: 8/8 passed.
- `git diff --check`: passed.
- The preceding CodeQL run `30893085912` passed all three jobs before this
  review-only correction; the correction will be checked by a new run after push.

### Remaining work and next entry point

- Commit and push this correction, wait for the replacement CodeQL run, then merge
  PR #4 under the repository's protected-main procedure.
- Stable publication remains blocked by the real-host lifecycle rows; no matrix,
  Draft, tag, or asset state was changed in this section.

## 17:45 Asia/Shanghai

### Objective

Retire the stale 20260803 Draft after the macOS source and CodeQL fixes were
merged, then prepare a clean 20260804 Build Sequence 0 candidate.

### Confirmed decisions

- PR #4 passed the replacement CodeQL run `30895784217` (Windows x64, macOS
  arm64 C++/Objective-C++, and Swift) and merged to `main` as `44738d6`.
- The repository ruleset remains active with no bypass actors after the
  owner-controlled merge operation.
- The old Draft `364225196` is still unpublished and its five assets remain
  historical only. The new candidate reuses semantic version `1.0.0` only
  after retiring the old Draft/tag, with Publish Date `20260804` and sequence
  `0`.

### Changed files

- `release/release.json`
- `release/ReleaseMetadata.xcconfig`
- `release/ReleaseMetadata.props`
- `release/VERIFICATION_MATRIX.json`
- `release/VERIFICATION_MATRIX.md`
- `release/READINESS.md`
- `release/README.md`
- `release/RELEASE_NOTES.md`
- `release/WINDOWS_25H2_ACCEPTANCE_RUNBOOK.md`
- `docs/macos-local-release.md`
- `docs/windows-build.md`
- `release/evidence/draft-abandonment-20260804-v1.0.0.md`
- `docs/agent-sessions/2026-08-04-macos-tahoe-validation.md`

### Verification

- Metadata projections render `20260804 (1.0.0)`, macOS build `20260804`, and
  Windows file version `1.0.0.0`.
- Python metadata, gate, and workflow contract suite: `33/33` passed.
- `git diff --check` passed; the checked-in matrix is structurally valid and
  intentionally reports candidate-dependent gates as `Pending` plus the
  historical Windows lifecycle `Fail`.
- Remote Draft/tag retirement and replacement candidate synchronization remain
  the next remote operations; no Stable Release has been published.

## 18:45 Asia/Shanghai

### Objective

Begin real-host acceptance of the replacement 20260804 Build Sequence 0
Official Draft without publishing it, weakening host security, deleting user
data, or submitting a saved credential.

### Confirmed decisions

- Draft release `364784763` remains unpublished and non-prerelease, targets
  source commit `4ac30af919ef455e1642670fae54f1f3d576ad31`, and contains the
  expected five assets.
- The exact macOS asset is
  `VaultAutoUnlock-macOS-arm64-20260804-v1.0.0.dmg`, SHA-256
  `9488469f96abc471929ceb7d2685fa915d0d8af8bd30b0c5f5e6d6cd9ada6478`.
- The replacement candidate was inspected from its read-only mounted image but
  was not yet copied over the installed 20260803 Build Sequence 1 application.
  The Finder replacement/run action is awaiting the required action-time user
  confirmation.
- Gatekeeper assessments remain globally disabled, and the downloaded exact
  DMG has no quarantine attribute. Therefore this host still cannot establish
  the unsigned first-open rejection and Open Anyway path; that requirement is
  explicitly not recorded as Pass.
- Normal Quit and the application's complete-quit shortcut did not remove the
  running 1Password process. No force termination was used, so the exact-Draft
  Not Running branch remains untested.
- No Pass Evidence Record was created and the verification matrix was not
  changed.

### Changed files

- `docs/agent-sessions/2026-08-04-macos-tahoe-validation.md`

### Verification

- Host: macOS `26.5.2` build `25F84`, arm64.
- The disk image checksum and internal UDIF/APFS verification passed. Its
  read-only volume contained exactly the application, `/Applications` alias,
  and Simplified Chinese first-open guide.
- The mounted application reports bundle ID `com.ziruo.vaultautounlock`,
  semantic version `1.0.0`, build `20260804`, display version
  `20260804 (1.0.0)`, and an arm64-only executable.
- Strict deep code-signature verification and the release trust audit passed.
  The bundle uses the documented ad-hoc Hardened Runtime signature, has no Team
  ID, and truthfully has no notarization requirement or ticket.
- The executable SHA-256 is
  `c8b0d61c021df4b0f7c555aa243af0ebc7b2bd24b03d093d84a28ea01f80a06e`;
  its bundle-file hashes match the macOS SPDX document.
- GitHub attestation verification bound all five exact asset hashes to source
  commit `4ac30af919ef455e1642670fae54f1f3d576ad31`; the DMG hash also
  matched `SHA256SUMS.txt`.
- The exact mounted executable completed a credential-free `probe` against the
  observed stable 1Password `8.12.30` / build `8.12.30`, reporting a verified
  process and no compatible locked target. No 1Password window text, Settings
  File content, password, or credential value was read or recorded.
- Existing application-data files were inspected only for presence and file
  metadata; their contents and hashes were not read. The credential-free probe
  atomically updated the non-sensitive Last Result file as part of normal
  operation. Settings File, risk acknowledgement, authorization history, and
  migration-marker metadata remained unchanged; no TCC entry, startup
  registration, or security setting was changed.

### Remaining work and next entry point

- After action-time confirmation, replace the installed application through
  the mounted exact DMG, then verify installed identity, data preservation,
  normal Manual Open, Accessibility state, Resident Mode, Close Choice, and
  Direct Quit without submitting a credential.
- Real Not Running, Locked, Manual Unlock Test, Login Unlock, Resident Startup,
  controlled older-version upgrade/migration, and both uninstall data choices
  remain required. Pause before any action that could submit a saved credential,
  delete application data, change TCC, or change Gatekeeper.
- The macOS lifecycle row must remain `Pending` until every required real-host
  item passes. Stable publication remains blocked independently by the Windows
  11 25H2 x64 lifecycle `Fail`.

## 18:58 Asia/Shanghai

### Objective

Bind every completed non-lifecycle release gate to the replacement 20260804
Official Draft, preserve incomplete lifecycle truth, and prepare an auditable
verification change for protected-main review.

### Confirmed decisions

- Official workflow run `30900259989` completed all four jobs successfully for
  canonical tag `v1.0.0` and source commit
  `4ac30af919ef455e1642670fae54f1f3d576ad31`.
- Draft `364784763` remains unpublished and non-prerelease. Its five exact
  assets match the release API digests and `SHA256SUMS.txt`; both SBOMs are
  SPDX 2.3 documents with package data.
- Each of the five downloaded subjects passed cryptographic attestation
  verification constrained to the repository, source commit, tag ref, and
  `.github/workflows/release-draft.yml`. The public attestation reference is
  `https://github.com/CoolPlume/vault-auto-unlock/attestations/38766001`.
- Nine candidate-specific Pass Evidence Records now cover canonical metadata,
  clean tracked source, automated contracts, same-commit builds, exact assets,
  localization/update seams, both deterministic platform floors, and remote
  repository security settings.
- No lifecycle status was promoted. macOS Tahoe remains `Pending`, and Windows
  11 25H2 x64 retains the historical `Fail`.

### Changed files

- `release/VERIFICATION_MATRIX.json`
- `release/VERIFICATION_MATRIX.md`
- `release/READINESS.md`
- `release/evidence/draft-abandonment-20260804-v1.0.0.md`
- `release/evidence/canonical-metadata-20260804.md`
- `release/evidence/clean-source-audit-20260804.md`
- `release/evidence/official-same-commit-build-20260804.md`
- `release/evidence/automated-contract-tests-20260804.md`
- `release/evidence/official-assets-checksum-sbom-provenance-20260804.md`
- `release/evidence/localization-and-update-seam-20260804.md`
- `release/evidence/macos-pre-15-unsupported-platform-gate-20260804.md`
- `release/evidence/windows-pre-19045-unsupported-platform-gate-20260804.md`
- `release/evidence/remote-repository-security-settings-20260804.md`
- `.scratch/github-release-packaging/issues/09-verify-release-contracts.md`
- `.scratch/github-release-packaging/issues/10-accept-macos-release-lifecycle.md`
- `.scratch/github-release-packaging/issues/11-accept-windows-release-lifecycle.md`
- `.scratch/github-release-packaging/issues/12-publish-atomic-stable-release.md`
- `docs/agent-sessions/2026-08-04-macos-tahoe-validation.md`

### Verification

- The complete Python contract suite passed `49/49`.
- The tracked-source audit passed all `404` tracked paths, JSON parsing passed,
  and `git diff --check` passed.
- The ordinary gate reports only
  `macos-tahoe-26-arm64-lifecycle=Pending` and
  `windows-11-25h2-x64-lifecycle=Fail`.
- The strict gate inspected the exact five-asset directory, verified all five
  online attestations and the still-unpublished Draft, and reported only those
  same two lifecycle blockers.
- The local HEAD and remote source commit have the same Git tree. Their commit
  graphs differ because prior synchronization used the Git Database API; a
  descendant verification commit must therefore be created from remote `main`,
  not treated as a descendant merely because the trees match.

### Remaining work and next entry point

- Obtain action-time confirmation for exact-DMG replacement installation and
  run the remaining macOS real-host scenarios without weakening Gatekeeper/TCC,
  deleting data, or submitting a credential without separate confirmation.
- Obtain a real Windows 11 25H2 x64 build 26200-or-later host and a controlled
  Setup below `1.0.0`; ARM64 Parallels, CrossOver, emulation, source tests, and
  GitHub build runners do not satisfy the Windows lifecycle gate.
- Commit the candidate records as a descendant of remote source commit
  `4ac30af919ef455e1642670fae54f1f3d576ad31`, push through a protected PR, and
  rerun the strict gate from that clean committed checkout after both lifecycle
  records exist.
- Keep Draft `364784763` unpublished. Stable publication is permitted only
  after every required row is `Pass` and the final strict gate succeeds on the
  actual `20260804` Asia/Shanghai publication date.
