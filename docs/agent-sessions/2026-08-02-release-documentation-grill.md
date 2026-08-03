# Release Documentation Grilling Session

## 2026-08-02

### Objective and scope

Pressure-test and persist the `github-release-packaging` contract. This session
changes documentation only. It does not change product code, select a new
Publish Date, create or mutate a GitHub repository/tag/Draft/Release, or
promote any evidence to `Pass`.

### Confirmed decisions

- Keep `20260801` as stale candidate metadata until a human authorizes the
  official Draft preparation and explicitly selects the actual Publish Date.
  A date change invalidates both artifacts and all candidate-dependent gates.
- Official artifacts can originate only from a clean, traceable public Git
  checkout. This non-worktree development directory and its user-owned files
  are not release inputs and must not be cleaned or treated as tracked-source
  evidence.
- Preserve the historical Windows second-instance `Fail`; a source fix cannot
  replace exact-Draft runtime acceptance. A later current-candidate `Pass`
  keeps the old failure through a history/supersession reference.
- Require two independent human authorizations: one for public repository
  initialization, canonical tag/Draft creation, and one later for irreversible
  Stable Publish.
- Any artifact-affecting change after Draft creation requires a public-safe
  Draft Abandonment Record, narrow authorization, a clean rebuild, and a full
  gate reset. Before Stable Publish, the Semantic Version, tag text, and asset
  names may be reused only through that recorded process; silent retargeting or
  byte replacement is forbidden. Published assets are never replaced.
- Advisory-range systems remain `Untested` and non-blocking. Below-floor
  systems receive only a deterministic Unsupported Platform Gate. Versions
  above the exact Validated Baseline also receive a non-blocking untested
  Compatibility Advisory rather than silently implying compatibility.
- Unsigned guidance begins with SHA-256 and provenance verification, uses only
  platform-native user confirmation paths, never automates global/recursive
  security weakening, stops at enterprise administrator policy, and states
  that Smart App Control has no per-app exception.
- Retain plaintext credential storage as an accepted `1.0.0` risk. A blocking
  acknowledgement is not Credential-at-Rest Protection; passwords never enter
  logs, Last Result, notifications, SBOMs, screenshots, or release evidence.
- The first same-day rebuild changes Build Sequence from `0` to `1`; no
  unexplained `.1` gap is reserved.
- Later public identity/signing decisions supersede old macOS repository-root
  bootstrap, old bundle/path, and future Developer ID/notarization assumptions
  in the relevant portions of ADR-0021/0025/0026/0027.
- macOS public-identity migration copies only non-sensitive preferences,
  clears the password, disables both startup behaviors, and requires a fresh
  plaintext acknowledgement before saving a new password. Windows Legacy
  Portable Settings Import may copy a password only after acknowledgement and
  never enables startup behavior automatically.
- Uninstall removes startup registrations and clears saved startup behavior
  flags even when other known data is retained. Reinstall never silently
  restores Login Unlock or Resident Startup.
- `SHA256SUMS.txt` lists the four payload/SBOM digests. Its own digest and
  provenance are external and recorded in the matrix/evidence, avoiding a
  self-referential checksum.
- Every release gate declares an evidence target: official tag/CI,
  exact-Draft artifact, or real host. Local evidence remains `Source`; a
  `Pass` needs the target-specific official observation and a Pass Evidence
  Record.
- The public repository owner is a required human input before Draft creation.
  Until then the repository identity remains `null` and strict release gates
  cannot pass.
- Release Trust Gate coverage is one explicit checklist, split between Draft
  and Stable prerequisites, including locked inputs, least privilege,
  checksums, SBOMs, provenance, unsigned disclosure, repository security
  controls, partial CodeQL scope, and immutable releases.
- Keep the existing Release Notes title/body, but mark the file as prepared
  and not yet published. Final date and asset projections come from canonical
  metadata.
- Record the exact observed stable 1Password version/build in each lifecycle
  Pass Evidence Record as an acceptance sample, not a universal compatibility
  claim.
- The canonical tag and GitHub Release target remain on the immutable artifact
  `sourceCommit`. The later verification commit contains matrix/evidence and
  must be a pushed descendant; it never becomes the artifact tag target.
- Persist future material sessions under `docs/agent-sessions/` using the
  repository rule in `AGENTS.md` and `docs/agents/session-records.md`.

### Files changed

See the final session update after documentation verification. No code or
remote state is changed by this session.

### Verification and next entry point

Completed by the verification and next-entry-point details below.

### Completion update (2026-08-02 14:07 CST)

#### Files changed

Documentation-only changes were completed in the following repository-relative
areas:

- `AGENTS.md`, `CONTEXT.md`, `README.md`;
- `docs/agents/session-records.md` and this session record;
- `docs/adr/0021`, `0025`, `0026`, `0027`, `0029`, `0045`, `0047`, `0048`, and
  `0049`;
- `.scratch/github-release-packaging/spec.md` and all 11 files under
  `.scratch/github-release-packaging/issues/`;
- `release/README.md`, `release/READINESS.md`, `release/RELEASE_NOTES.md`,
  `release/VERIFICATION_MATRIX.md`, `release/VERIFICATION_MATRIX.json`,
  `release/WINDOWS_25H2_ACCEPTANCE_RUNBOOK.md`,
  `release/templates/pass-gate-evidence.md`, and
  `release/templates/draft-abandonment-record.md`.

No product code, test source, release-matrix status, Publish Date, remote
repository, GitHub tag, Draft, Release, or evidence status was changed.

#### Verification

- `python scripts/release_metadata.py --json`: passed. Candidate metadata is
  still `20260801`, Build Sequence `0`.
- `python scripts/check_release_gate.py`: passed as a diagnostic command and
  reported the expected blocked state: `Source`/`Pending` gates, the retained
  historical `windows-11-25h2-x64-lifecycle=Fail`, and pending repository
  security.
- `release/VERIFICATION_MATRIX.json`: parsed successfully; schema and matrix
  statuses remain unchanged.
- `python tests/release_artifact_scripts_tests.py`: 5/5 passed.
- `python tests/release_gate_tests.py`: 17/19 passed. The two failures are
  `test_exact_downloaded_assets_must_match_matrix_hashes_and_checksums` and
  `test_final_checks_require_real_assets_git_and_github_evidence`, both
  reporting `artifact.checksums.sha256=Mismatch`.

The two test failures are an existing Windows fixture defect, not a document
regression: `tests/release_gate_tests.py` hashes LF-only text before
`Path.write_text()` converts it to CRLF on Windows. The production checksum
writers already use explicit LF newlines, and the release gate correctly hashes
raw asset bytes. Fixing that fixture is outside this documentation-only task.

A Markdown reference scan found 260 local links and no missing links in the
project documentation changed by this session. Five unresolved paths are
intentional example links inside unrelated `.agents/skills/` teaching files.
The recursive conflict-marker scan found none.

#### Next entry point

For a future implementation session, first obtain the human authorization and
public repository identity required by the release contract, then address the
Windows test fixture separately if cross-platform test cleanliness is desired.
Do not mark any current `Pending`, `Source`, or historical `Fail` row as `Pass`
from local evidence alone.

### Windows validation handoff (2026-08-02 15:14 CST)

#### Objective and confirmed status

Inspect the synchronized repository for post-fix Windows results and leave a
durable entry point for Codex on the Windows 11 25H2 validation host. No new
product or release decision was made.

Windows validation is not complete. The only checked-in Windows lifecycle
evidence remains the historical second-instance activation-redirection
failure. No post-fix Windows Release build, launch-routing smoke,
`ResidentActivation`, complete Resident lifecycle, unsigned Setup lifecycle,
or exact official Draft acceptance result has synchronized back. The
`windows-11-25h2-x64-lifecycle` gate therefore remains `Fail`.

The local source now captures activation arguments before instance
registration and sends agile WinRT references to the MTA redirection worker.
That change and its shell-contract regression assertions are source evidence
only; they do not establish Windows runtime acceptance.

#### Files changed in the continuation

- `windows/app/main.cpp` and
  `tests/windows_winui_shell_contract_tests.ps1` contain the local redirection
  fix and its contract assertions.
- `release/WINDOWS_25H2_ACCEPTANCE_RUNBOOK.md` and
  `release/templates/windows-25h2-run-result.md` define the Windows diagnostic,
  lifecycle, redaction, and result-recording workflow.
- `release/README.md`, `docs/windows-build.md`, and
  `.scratch/github-release-packaging/issues/11-accept-windows-release-lifecycle.md`
  link the runbook. Runbook section 14 now contains the copy-paste Windows
  Codex continuation task.
- Release metadata contract fixtures were made derivation-based in the related
  Python, shell, and PowerShell test/audit files; canonical
  `release/release.json` was not changed.
- This session record was appended for cross-device continuation.

#### Verification

- `python3 -m unittest discover -s tests -p '*tests.py' -v`: 43/43 passed.
- `python3 scripts/check_release_gate.py`: completed and reported the expected
  blocked state, including `windows-11-25h2-x64-lifecycle=Fail`.
- `python3 scripts/release_metadata.py --json`: canonical metadata and generated
  projections agree on the intentionally stale `20260801 (1.0.0)` candidate.
- The targeted Markdown-link, conflict-marker, trailing-whitespace, and
  sensitive-pattern scans passed.
- This host has no Windows PowerShell, MSVC, Windows App SDK, or Inno Setup;
  Windows build and runtime checks were not run here.

#### Remaining work and next entry point

On the synchronized Windows 11 25H2 x64 host, open the repository root in Codex
and paste the task from section 14 of
`release/WINDOWS_25H2_ACCEPTANCE_RUNBOOK.md`. Run local source validation first
and save only a redacted, public-safe result copied from the reusable template.
Do not read repository-root runtime data, weaken Windows security controls,
perform remote GitHub operations, advance the Publish Date, or promote the
Windows gate from local evidence. Exact-Draft acceptance remains a later,
separately authorized step.

### Windows local source run synchronized (2026-08-03 12:11 CST)

#### Objective and confirmed status

Recheck whether the Windows validation has advanced far enough for release.
The synchronized public-safe result is
`release/evidence/windows-25h2-local-source-20260802.md`.

The Windows 11 25H2 build `26200` local source run passed Release MSBuild and
locked restore, shared CTest, Windows contracts, payload/trust audit,
launch-routing, `ResidentActivation`, full Resident lifecycle, second-instance
redirection, and unsigned Setup construction. This is source/local evidence,
not exact-Draft release evidence.

The user-controlled Setup UI, SmartScreen/security-policy review, fresh
current-user install, real 1Password states, Legacy Portable Settings Import,
both uninstall data branches, and a controlled older Setup for upgrade and
downgrade refusal remain incomplete. The official Draft, repository identity,
workflow run, five exact asset hashes/provenance, macOS Tahoe acceptance, and
remote repository security evidence remain absent. The matrix and historical
Windows `Fail` are unchanged.

#### Verification

- `python3 -m unittest discover -s tests -p '*tests.py'`: 46/46 passed on this
  host.
- `python3 scripts/check_release_gate.py`: reports `not releasable`, including
  `windows-11-25h2-x64-lifecycle=Fail`.
- The local Windows result is explicitly `Incomplete` and not a Pass Evidence
  Record; its redactions do not contain credentials or repository-root runtime
  data.

#### Next entry point

On Windows, continue from the same runbook variables after the local Setup has
been built. Verify the unsigned Setup hash and start it without elevation:

```powershell
$metadata = Get-Content -Raw -Encoding UTF8 (Join-Path $repo 'release\release.json') | ConvertFrom-Json
$setupName = 'VaultAutoUnlock-Windows-x64-{0}-v{1}-Setup.exe' -f $metadata.publishDate, $metadata.semanticVersion
$setup = Join-Path $releaseOut $setupName
Get-AuthenticodeSignature -LiteralPath $setup | Format-List Status, StatusMessage, SignerCertificate
Get-FileHash -LiteralPath $setup -Algorithm SHA256
$installerProcess = Start-Process -FilePath $setup -Wait -PassThru
if ($installerProcess.ExitCode -ne 0) { throw "Setup exited with code $($installerProcess.ExitCode)." }
```

Complete runbook sections 6-10 through user-controlled UI and disposable test
data. Do not enter credentials into Codex, disable security controls, or treat
this local Setup as an official Draft. If no controlled Setup below `1.0.0`
exists, record upgrade and downgrade as `Pending`; after the remaining local
branches, the next release step is exact-Draft preparation, not Stable Publish.
