# GitHub release preparation

## 16:10 Asia/Shanghai

### Objective

Prepare the authorized `1.0.0` dual-platform candidate for the public GitHub
repository using Git version control, while preserving the Draft-only release
boundary until exact asset acceptance is complete.

### Confirmed decisions

- Repository identity is `CoolPlume/vault-auto-unlock`.
- The candidate Publish Date is `20260803` in Asia/Shanghai.
- Both platforms use Semantic Version `1.0.0` and the canonical tag `v1.0.0`.
- Distribution remains unsigned: Windows Setup is unsigned and macOS is
  arm64, ad-hoc/Hardened Runtime only, without Developer ID or notarization.
- Historical Windows failure evidence remains retained; local Windows evidence
  does not replace exact Draft acceptance.

### Files changed

- Updated `release/release.json`, generated release projections, the release
  matrix, release notes, readiness guidance, build instructions, and the
  Windows acceptance runbook to the `20260803` candidate.
- Added this public-safe session record.

### Verification

- Release metadata projection check passed.
- Python contract suite passed: 46 tests.
- Tracked source audit passed: 376 paths.
- No GitHub tag, Draft, or Stable Release exists yet for this candidate.

### Remaining work

- Commit and push the candidate metadata.
- Create and push the immutable `v1.0.0` tag.
- Dispatch the pinned GitHub Actions workflow and inspect its official five-asset
  Draft, checksums, SBOMs, and provenance.
- Run exact-Draft macOS Tahoe and Windows 11 25H2 lifecycle acceptance, commit
  redacted Pass Evidence Records, and only then consider Stable Publish.

## 16:16 Asia/Shanghai

### Official workflow follow-up

- Both initial `release-draft.yml` runs reached the macOS build successfully but
  failed before Windows compilation because the `windows-2025` image did not
  satisfy the obsolete `WindowsAppSdkSupport.Cpp` vswhere component filter.
- Added `release/evidence/draft-abandonment-20260803-v1.0.0.md` before retiring
  the failed unpublished tag candidate. No Draft or release assets existed.
- Updated `Build.ps1` to require only the toolchain components used by the
  NuGet-based build and selected the VS2022/SDK26100 `windows-2022` runner.
- The replacement tag and official Draft must be rebuilt from the corrected
  commit; no previous workflow or local artifact is reusable evidence.
- The old `v1.0.0` tag was retired after confirming no Draft or Stable Release
  existed, then recreated as an annotated tag at `790ba38`. The abandonment
  record now records the completed retirement and replacement source identity.

## 16:43 Asia/Shanghai

### Official workflow follow-up

- Run `30797635663` passed the corrected Windows compiler/toolchain and macOS
  build, but Inno Setup stopped before asset creation because the runner lacked
  `ChineseSimplified.isl`.
- Added the upstream Inno Setup Chinese Simplified language resource under
  `packaging/windows/ChineseSimplified.isl`, changed the installer to use the
  repository-owned file, and extended the installer contract and notices.
- Added `release/evidence/draft-abandonment-20260803-v1.0.0-1.md`; no Draft or
  asset bytes exist to carry forward. The tag must be retired and recreated
  again before the next official Draft run.
- The second failed candidate tag was retired after confirming no Draft or
  Stable Release existed, then recreated at `50a86ca` with the vendored
  language resource. Its abandonment record now records the completed reset.

## 17:02 Asia/Shanghai

### Official workflow follow-up

- Run `30798952871` completed the Windows application build, shared tests, and
  Inno compiler, but the installer contract rejected line-anchored checks on
  the runner's CRLF checkout. No Draft or asset bytes exist to carry forward.
- Updated `tests/windows_installer_contract_tests.ps1` to normalize text line
  endings before evaluating platform-independent contracts.
- Added `release/evidence/draft-abandonment-20260803-v1.0.0-2.md`; the current
  tag must be retired and recreated again before the next official Draft run.
- The third failed candidate tag was retired after confirming no Draft or
  Stable Release existed, then recreated at `01a3910` with the newline-safe
  installer contract. Its abandonment record now records the completed reset.

## 18:12 Asia/Shanghai

### Official Draft identity recorded

- Objective: synchronize the official `v1.0.0` Draft identity and release evidence to GitHub using Git version control.
- Confirmed decisions: keep the Draft unpublished; retain the historical Windows `Fail`; do not claim macOS Tahoe or repository-security acceptance without direct evidence.
- Changed files: `release/VERIFICATION_MATRIX.json`, `release/READINESS.md`, `release/VERIFICATION_MATRIX.md`, and three official Draft evidence records under `release/evidence/`.
- Verification: source commit `01a391097a204742df25f50282c552c7371c97e4`; workflow `30800172331`; exact five asset digests and `SHA256SUMS.txt` match the Draft snapshot; the recorded attestation reference is `38533785`.
- Remaining work: macOS Tahoe exact-Draft lifecycle, Windows exact-Draft replacement lifecycle, repository security settings, and a clean-checkout strict gate run with authenticated GitHub CLI.
- Next entry point: commit and push this verification record, then resume host acceptance when the Mac is unlocked and the Windows environment is available.

### Verification follow-up

- The five-file clean asset directory passed `sha256sum --check SHA256SUMS.txt`.
- The local Python contract suite passed 46 tests; metadata projections, tracked-source audit, matrix validation, and all three new evidence records passed.
- The strict gate remains intentionally blocked by the lifecycle/security rows and could not reverify GitHub attestations or Draft state because this Mac has no authenticated `gh` session. The prior authenticated Draft inspection remains recorded as the source of the attestation reference.

### Remote security audit follow-up

- Read-only GitHub checks report Private Vulnerability Reporting disabled, `main` unprotected, and no repository ruleset. The committed Dependabot workflow configuration is present; other security-alert and branch-protection endpoints require authenticated access.
- The old CodeQL failure on commit `a761e112` failed inside both production-build steps and included a public GitHub 503 annotation on Windows. It is not evidence against current commit `dfeddc6`; the new CodeQL run was still in progress during this session.
- No remote security setting was changed without authenticated owner access.

## 21:23 Asia/Shanghai

### Build Sequence 1 Draft synchronized

- Objective: publish the authorized non-stable Draft candidate to GitHub and
  record its exact official build identity using Git version control.
- Confirmed decisions: keep the Release as Draft; preserve the historical
  Windows lifecycle `Fail`; do not claim macOS Tahoe, Windows replacement
  lifecycle, or repository-security acceptance without direct evidence.
- Remote operations: pushed annotated `v1.0.0` to source commit
  `fbe105034fcb366383617cbed32df0beac346be7` and dispatched
  `release-draft.yml` with Publish Date `20260803`.
- Official result: run `30816143097` completed successfully. Draft `364225196`
  contains exactly the five canonical assets and remains unpublished.
- Asset identity: GitHub Release asset API digests match `SHA256SUMS.txt`:
  Windows Setup `1a96dbb3...cac1082d`, macOS DMG `5ad6b7db...e0db1b5`,
  Windows SBOM `a427e453...34aff18`, macOS SBOM `01a35d02...04ffd9d`, and
  manifest `193208f7...3044cfa`. GitHub Attestations returns subject evidence
  `38573746` for all five assets.
- Changed files: `release/VERIFICATION_MATRIX.json`, `release/READINESS.md`,
  three Build Sequence 1 evidence records, and this session record.
- Verification: metadata and workflow checks passed; the replacement tag peels
  to `fbe105034fcb366383617cbed32df0beac346be7`; historical evidence remains
  unchanged. The strict final gate is still blocked by lifecycle/security rows
  and requires a clean checkout plus exact five-asset directory.
- Next entry point: download the exact Draft assets on the Windows and macOS
  acceptance hosts, run the lifecycle branches, and retain the Draft until all
  required gates pass.

## 21:33 Asia/Shanghai

### Official macOS DMG read-only audit

- Objective: inspect the exact Draft DMG without launching or installing it.
- Input identity: `VaultAutoUnlock-macOS-arm64-20260803-v1.0.0.dmg`, SHA-256
  `5ad6b7dbf46cab604d9b054e30dfaf6fa460063254749aa636a883041e0db1b5`.
- Observed: read-only image verification passed; the bundle is arm64 with
  bundle id `com.ziruo.vaultautounlock`, semantic version `1.0.0`, and build
  `20260803.1`. The app has ad-hoc Hardened Runtime signing, no Team ID, and
  no Developer ID certificate, matching the unsigned distribution decision.
- Scope boundary: no app launch, `/Applications` copy, Accessibility/TCC
  change, 1Password interaction, or uninstall operation was performed. The
  macOS Tahoe lifecycle gate remains `Pending`.
- Next entry point: perform the real-host lifecycle procedure against this
  exact DMG only when the acceptance host is ready; retain the Draft while the
  Windows 11 25H2 and repository-security rows remain unresolved.

## 21:41 Asia/Shanghai

### Git transport fallback and reference alignment

- Git Smart HTTP briefly timed out while the GitHub REST API remained
  available. The already-created local documentation change was uploaded via
  the Git Database API as an equivalent commit and the remote `main` ref was
  fast-forwarded without force-updating any history.
- `git fetch origin main` then retrieved the remote object; local `main` and
  `origin/main` now both point to `6cdd1c0`. The working tree is clean.
- No tag, Draft asset, Release state, or source commit was changed by the
  transport fallback.
