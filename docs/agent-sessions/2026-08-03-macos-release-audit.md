# macOS release audit

## 15:55 Asia/Shanghai

### Objective and scope

Audit the macOS side after the repository was synchronized to the public
GitHub remote. Confirm the arm64 source/build/package checks available on the
current macOS host without treating local output as an official release asset.

### Confirmed decisions

- The official macOS asset remains the arm64 DMG produced by the pinned GitHub
  Actions macOS 26 runner. A local DMG is diagnostic Source evidence only.
- The current unsigned, ad-hoc Hardened Runtime distribution contract remains
  unchanged. Developer ID signing, notarization, and Gatekeeper bypasses were
  not introduced.
- CrossOver and Parallels do not replace the required native macOS arm64
  runner or the exact downloaded Draft DMG lifecycle target.

### Files changed

- Added this session record only.

### Verification

- `bash tests/macos_swiftui_frontend_contract_tests.sh` passed (localization
  catalog and SwiftUI frontend contracts).
- `bash tests/macos_release_trust_tests.sh` passed (local ad-hoc trust fixture
  and negative controls).
- `cmake --fresh --preset macos-clion-release` and the matching Release build
  passed.
- `ctest` for the macOS Release build passed all 11 tests.
- `packaging/macos/build_dmg.sh --app ... --expected-publish-date 20260801`
  passed for a local arm64 DMG. The generated package and trust audit remain
  outside the repository and are not official Draft evidence.
- The checkout remained clean relative to `origin/main` before this record.

### Unresolved work and next entry point

- `macos-tahoe-26-arm64-lifecycle` remains `Pending`: install, first-open
  disclosure, Accessibility authorization, real 1Password lock/unlock,
  startup/resident behavior, replacement upgrade, and both uninstall data
  choices must use the exact downloaded official Draft DMG.
- Official same-commit assets, SPDX files, checksums, provenance, repository
  security settings, and the verification commit are still required before a
  Stable Release can be considered.
- The checked-in candidate Publish Date `20260801` remains intentionally stale;
  it must be selected and rebuilt as a new candidate after Draft preparation
  authorization, not silently retargeted.
- Next entry point: obtain the official Draft from the pinned workflow, then
  run the macOS Tahoe acceptance runbook against the exact downloaded DMG and
  write a public-safe Pass Evidence Record.
