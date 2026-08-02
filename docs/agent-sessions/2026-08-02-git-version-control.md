# Git version-control baseline

## 2026-08-02 Asia/Shanghai

### Objective

Establish Git version control for the existing workspace and pressure-test the initial source boundary before creating the first baseline commit.

### Confirmed decisions

- Initialize a Local Git Repository in the current workspace on the `main` branch.
- Do not bind a remote, create tags, or push as part of this session.
- Track source, tests, documentation, `.github` workflows, build/install scripts, release configuration, and reviewable `.scratch` specifications/issues.
- Exclude runtime data, credentials, generated/build output, IDE and agent state, local evidence, Python caches, signing material, and the root-level generated `-` file.
- Treat the initial baseline as development provenance only; a future public repository and release process remain separately authorized.

### Changed files

- `.gitignore` now excludes the root-level generated `-` file and Python caches.
- `CONTEXT.md` defines `Local Git Repository` and `Clean Git Checkout`.
- `.scratch/liquid-glass-ui/verification-matrix.md` no longer contains a personal absolute path.
- `docs/adr/0050-establish-a-clean-git-source-boundary.md` records the source boundary decision.
- Git metadata was initialized under `.git/`; it is not a tracked project file.

### Verification

- `python3 scripts/audit_source_tree.py --tracked` passed for 370 staged paths.
- Staged-path checks found no runtime data, credentials, generated binaries, build directories, IDE/agent state, Python caches, or signing material.
- At the time of this entry, the first baseline commit had not yet been created.
- No product build or runtime test was run; this session changes repository metadata and documentation only.

### Remaining work

- Create the initial baseline commit after this record and ADR are staged (completed in the 21:00 update).
- Continue the interview for remote owner/repository identity, visibility, branch protections, signing policy, and tag/release authorization.

### Next entry point

Review the final staged summary, create the one initial baseline commit, then resume the next Git policy decision without binding or publishing a remote (completed in the 21:00 update).

## 2026-08-02 21:00 Asia/Shanghai

### Completion update

- The initial baseline commit was created as `chore: establish initial source baseline` on `main`.
- The final commit contains 372 paths and no remote, tag, or push was created.
- After the commit, `tests/windows_resident_lifecycle_smoke.ps1`, `tests/windows_winui_shell_contract_tests.ps1`, and `windows/app/MainWindow.xaml.cpp` showed separate uncommitted modifications. They remain outside this baseline and were not staged or changed by this session.
- The source-tree audit and staged-path policy checks passed before the commit. No product build or runtime test was run.

### Next entry point

Continue the Git interview with the future public Repository Identity, remote visibility, branch protections, signing policy, and tag/release authorization. Treat the three post-commit Windows edits as existing work to review separately.

## 2026-08-02 21:21 Asia/Shanghai

### Confirmed policy

- The future public Repository Identity is `CoolPlume/vault-auto-unlock`; no remote is created or bound in this session.
- Future changes use short-lived branches and Pull Requests into protected `main`; force-push and branch deletion are disabled, and required CI/security controls include Secret Scanning/Push Protection, Dependabot, and CodeQL.
- Commit and tag signing is not forced until signing-key management is ready.
- Formal release tags use the immutable `v<Semantic Version>` form and are created only after the official source and release authorizations are complete. The local baseline remains untagged.

### Documentation changes

- `docs/adr/0051-protect-main-and-keep-release-tags-immutable.md` records the collaboration and release-tag policy.

### Verification

- The local `main` branch remains at the initial baseline with no remote or tag.
- The three existing uncommitted Windows files remain outside all Git staging and commits.

### Next entry point

The Git policy is documented. Future work may create the public remote only after explicit authorization and remote security configuration; then the initial push can be made from a clean checkout without moving or rewriting release tags.

## 2026-08-02 21:31 Asia/Shanghai

### Remote creation and push status

- The public empty repository `CoolPlume/vault-auto-unlock` was created through the authenticated GitHub browser session with no generated README, `.gitignore`, or license.
- Local `origin` now points to the HTTPS repository URL. No commit has been pushed yet.
- Read access to the empty remote succeeds, but Git CLI write authentication is unavailable on this machine; the push stopped before transmitting any commit.
- The local `main` history and all existing uncommitted work remain unchanged. No force push or tag operation was attempted.

### Next entry point

Complete one Git CLI authentication flow, then run the normal `git push -u origin main`. The push should include only committed history and must not stage or include the existing uncommitted Windows/release evidence changes.

## 2026-08-02 21:46 Asia/Shanghai

### Push completion

- Git CLI authentication became available through the local credential setup, and `git push -u origin main` completed successfully.
- The public remote `origin/main` now points to the committed `83c673b` history and local `main` tracks it.
- The push contained only committed history. Existing uncommitted Windows/release evidence changes remain outside the remote branch.

### Verification

- `git ls-remote --heads origin` reports `refs/heads/main` at `83c673b`.
- The working tree still reports only the existing uncommitted files; no tag or force push was created.

### Next entry point

Use short-lived branches for future changes, keep `main` protected on the public remote, and do not create or move release tags without the documented authorization and evidence gates.
