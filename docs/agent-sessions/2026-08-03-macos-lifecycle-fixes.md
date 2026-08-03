# 2026-08-03 macOS lifecycle fixes

## 20:16 Asia/Shanghai

### Objective

Close two macOS lifecycle gaps found during release validation: sanitize both
startup behaviors during Settings Bootstrap, and prevent uninstall data removal
when startup reset reports Startup Drift.

### Confirmed decisions

- Automatic legacy migration clears the password, plaintext-risk
  acknowledgement, Login Unlock, and Resident Startup.
- Other migrated preferences remain unchanged.
- Uninstall preparation may continue past a settings-backed startup reset only
  when `saveAndApply` succeeds and its `SaveAndApplyResult` has no
  `startupError`.
- The fail-closed rule is an Application-layer predicate used by the macOS
  Frontend Bridge and exercised without UI dependencies.

### Changed files

- `application/lifecycle/uninstall_preparation.h`
- `app/macos/SwiftUI/OPAFrontendBridge.mm`
- `platform/macos/settings_macos.cpp`
- `tests/core_tests.cpp`
- `tests/settings_macos_tests.cpp`
- `tests/macos_swiftui_frontend_contract_tests.sh`
- `docs/agent-sessions/2026-08-03-macos-lifecycle-fixes.md`

### Verification

- CMake focused tests `core`, `settings-macos`, and
  `swiftui-frontend-contract-macos`: Pass (3/3).
- Xcode Debug build of the SwiftUI application for arm64 macOS: Pass with code
  signing disabled for the local compile check.

### Remaining work

- No remaining implementation work for these two fixes.
- The release candidate must be rebuilt before exact-artifact lifecycle
  acceptance because these source changes postdate the current Draft assets.

### Next entry point

Review the focused diff, then include these files in the next controlled source
commit and rebuild the official release candidate.

## 21:05 Asia/Shanghai

### Objective

Close the remaining uninstall race and invalid-settings retention path in the
SwiftUI frontend.

### Confirmed decisions

- Uninstall preparation is rejected while Probe or Unlock is active, and the
  failure emits a refreshed snapshot.
- Pending operation generations are invalidated before known application data
  is removed, so a late Probe completion cannot recreate Last Result.
- If an existing Settings File is unreadable and the user selected retention,
  startup is disabled but known data is not removed and the result is failure.
- Retention remains allowed when the Settings File is missing; deletion remains
  allowed when an existing Settings File is unreadable.

### Changed files

- `application/lifecycle/uninstall_preparation.h`
- `app/macos/SwiftUI/OPAFrontendBridge.mm`
- `app/macos/SwiftUI/Localizable.xcstrings`
- `tests/core_tests.cpp`
- `tests/macos_swiftui_frontend_contract_tests.sh`
- `docs/agent-sessions/2026-08-03-macos-lifecycle-fixes.md`

### Verification

- `OnePasswordAutoUnlockCoreTests`: Pass.
- `bash tests/macos_swiftui_frontend_contract_tests.sh`: Pass.
- `python3 tests/macos_localization_catalog_tests.py`: Pass.
- `git diff --check`: Pass.

### Remaining work

- Rebuild the official release candidate before lifecycle acceptance.
