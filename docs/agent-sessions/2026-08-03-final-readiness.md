# Final Stable Readiness

## Objective

Advance the Build Sequence 1 `1.0.0` candidate toward Stable Publish while
preserving the unpublished Draft, canonical tag, historical Windows `Fail`,
abandonment records, and exact official asset identity.

## Confirmed decisions

- `main` remains the verification branch at the descendant of source commit
  `fbe105034fcb366383617cbed32df0beac346be7`; `v1.0.0` remains unchanged.
- The official Draft remains unpublished and bound to run `30816143097`, the
  exact five assets, and attestation `38573746`.
- The five tag/CI gates for metadata, automated contracts,
  localization/update seam, macOS pre-15 rejection, and Windows pre-19045
  rejection are now `Pass` with separate Pass Evidence Records. These are not
  runtime compatibility claims.
- The release workflow now passes dispatch and build values through environment
  variables rather than interpolating them into shell-quoted arguments. A
  contract test protects this boundary.
- Owner-authenticated GitHub API operations enabled Private Vulnerability
  Reporting, vulnerability alerts, Dependabot security fixes, Immutable
  Releases, and Actions SHA pinning. Secret Scanning/Push Protection and
  read-only default workflow permissions were already enabled.
- macOS host GUI acceptance is blocked by the host being locked; no password,
  security prompt, or 1Password interaction was automated. The installed
  1Password bundle metadata observed `8.12.30` / build `8.12.30` as an
  acceptance sample only, without compatibility generalization.
- The available Parallels VM is configured as Windows ARM64 and its start
  operation is canceled; it is not evidence for the required Windows 11 25H2
  x64 host. CrossOver and local-source checks are not substitutes.

## Files changed

- `.github/workflows/release-draft.yml`
- `tests/release_workflow_contract_tests.py`
- `release/VERIFICATION_MATRIX.json`
- `release/READINESS.md`
- Five Pass Evidence Records under `release/evidence/`
- `release/evidence/remote-repository-security-settings-20260803.md`
- This session record and the metadata audit record

## Verification

- 49 Python contract tests passed.
- macOS arm64 CMake Release build passed; all 11 CTest cases passed.
- Tracked source audit passed for 391 paths.
- `python3 scripts/check_release_gate.py` now reports only the two lifecycle
  gates as blockers after the remote repository security row was evidenced.
- Official run `30816143097` metadata, macOS, Windows, and Draft asset jobs all
  completed successfully on the canonical tag.
- Official Draft DMG and Windows Setup digests match the matrix; the exact
  five-file asset directory is ready for the strict gate.

## Unresolved work and next entry point

- Finish the official Setup download and run the strict gate with all five
  exact assets. The Draft must remain unpublished while lifecycle rows are not
  Pass.
- Resume macOS GUI acceptance only after the user manually unlocks the host.
- Use a real Windows 11 25H2 x64 host for exact-Draft Setup acceptance; the
  current ARM64 Parallels VM cannot satisfy that evidence target.

## 2026-08-03T22:58:00+08:00 Protected main synchronization

### Objective

Synchronize the committed repository-security evidence to the protected remote
`main` without force push or tag movement, while preserving the final ruleset.

### Confirmed decisions

- The active `main-protection` ruleset correctly rejected a direct owner ref
  update because changes must be made through a pull request.
- GitHub Free does not support the `evaluate` enforcement mode. A repository
  role bypass was therefore enabled only for one owner-controlled,
  `force=false` fast-forward ref update, then removed immediately.
- The final ruleset is active, requires one approving PR review and resolved
  review threads, blocks deletion and non-fast-forward updates, and has an
  empty bypass actor list.
- The `v1.0.0` tag was not changed.

### Changed files

- `release/evidence/remote-repository-security-settings-20260803.md`
- This session record

### Verification

- Remote `refs/heads/main` now resolves to the equivalent Git Database commit
  `0c5bdbdcc9bde71b566f1782ca6430fa42080eeb`, whose tree is the committed local
  tree `07ceea491f6ae4d3ecc5c0cc364783e758ff8ffb`.
- Final ruleset API readback reports `active` and `bypass_actors: []`.
- The strict gate with the exact five assets still reports only macOS Tahoe
  lifecycle `Pending` and Windows 11 25H2 x64 lifecycle `Fail`.

### Remaining work and next entry point

Materialize the equivalent remote commit in the local refs, rerun the strict
gate from that clean checkout, and report the two real-host blockers. Do not
publish the Draft or move `v1.0.0`.
