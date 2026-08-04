# Verify automated release contracts and open the exact-artifact matrix

Status: ready-for-human

Blocked by: 02, 03, 04, 05, 06, 07, 08

Spec: [../spec.md](../spec.md)

## Work

- Create a versioned Release Verification Matrix tied to manifest contents, tag, artifact source commit, descendant verification commit, exact asset hashes, workflow run, platform host, evidence paths, and one declared evidence target (`tag/CI`, `exact Draft artifact`, or `real host`) for every gate.
- Run clean shared/platform builds, locked restores, unit/contract/integration tests, package allowlist audits, secret-sentinel tests, version/architecture checks, SBOM/checksum/provenance checks, install-tree simulations, and source/privacy/localization audits.
- Record each row only as `Pass`, `Source`, `Pending`, `Fail`, or deliberately `Untested`; reject `Partial Pass` as a release-satisfying state.
- Mark every unexecuted macOS 26 and Windows 11 25H2 real installation/credential/resident/upgrade/uninstall row `Pending` until issues 10/11 execute the exact official Draft assets; preserve the known Windows second-instance failure as `Fail`.
- Only the exact named macOS 26 Tahoe arm64 and Windows 11 25H2 x64 validated baselines are no-advisory targets; all other in-floor and above-baseline systems stay `Untested` with the Compatibility Advisory.
- Carry forward the current Windows second-instance `Fail` with its evidence path until a new same-contract run proves activation redirection succeeds. Do not overwrite or reinterpret historical evidence.
- A replacement current-candidate `Pass` must link through historical/supersession metadata and never overwrite, reinterpret, or delete the historical failure.
- The official source and artifacts are resolved from a clean public Git checkout; a local workspace or locally built payload cannot satisfy any official target or become `Pass`.
- The canonical tag and Draft release target remain on the immutable artifact `sourceCommit`; the verification commit is a pushed descendant containing matrix/evidence and never replaces that target.
- Add a machine-checkable release-gate summary that refuses publication whenever a required row is not `Pass`, required passed-gate evidence is incomplete, the owner is unset, the official commit/run or five asset hashes/provenance references are missing, or the Publish Date does not match the final `Asia/Shanghai` calendar date.

## Acceptance

- Every automated command, toolchain version, artifact source commit, input hash, output hash, and evidence path needed to reproduce the result is recorded without credentials or private paths. The verification commit is derived from the clean committed checkout containing those records and verified on GitHub, because a commit cannot embed its own SHA.
- Local source/build facts remain `Source` when they do not exercise the requested runtime behavior. A non-lifecycle release-control row may promote to `Pass` only after its exact official source/workflow/artifact procedure has completed and committed redacted evidence; that promotion makes no broader compatibility claim.
- Every gate records its evidence target, and local source/build facts remain `Source` until the named official target has run; repeatable local checks never become `Pass` by themselves.
- macOS 15 and Windows builds `19045-26199` are `Untested` by policy, not `Pending` or compatibility `Pass`; below-floor deterministic gates are tested without product compatibility claims.
- The current Windows activation failure remains visible and release-blocking until exact replacement evidence passes.
- Gate tooling reports “not releasable” after this issue because human runtime acceptance remains pending and the current Windows Resident lifecycle evidence is `Fail`; any corresponding GitHub Release can only remain Draft.

## Comments

- Completing automated verification is not authorization to create a remote repository or publish a Stable Release.
- 2026-08-02 source audit: `release/VERIFICATION_MATRIX.json`, its explanatory Markdown, and `scripts/check_release_gate.py` now record the five-state vocabulary, exact five artifact roles, and a machine-checkable Stable gate. Eighteen local Python release tests, the macOS localization contract, and macOS release-trust fixture checks pass as local evidence.
- The checker correctly reports not releasable: canonical metadata, automated contracts, and localization are only `Source`; clean-source, official build/assets, macOS acceptance, and remote settings are `Pending`; Windows acceptance remains `Fail`. Exact hashes, provenance, commit/run identity, Windows host checks, and both real-platform lifecycles are still absent.
- 2026-08-02 follow-up: 26 local Python contracts now include the Windows localization boundary, and macOS CMake Release/CTest passes 11 checks. A local unsigned arm64 DMG also passed package allowlist, mount, and ad-hoc/Hardened Runtime audit. These remain `Source`; no GitHub official build, exact Draft hash, Windows execution, or real-platform lifecycle evidence was created.
- 2026-08-02 gate hardening: the verifier now fixes the required/advisory gate schema, requires host/evidence for every passed required gate, requires source commit/workflow run for a passed official-build gate, and requires SHA-256/provenance for every role in a passed official-assets gate. It also checks the final `Asia/Shanghai` Publish Date under `--require-releasable`. Thirty-one local Python tests pass; this adds no runtime `Pass` evidence.
- 2026-08-02 final-gate hardening: strict verification now requires an exact downloaded five-asset directory, validates every matrix hash and `SHA256SUMS.txt`, verifies the canonical tag's artifact source commit and the descendant verification commit, checks the named successful Draft workflow run, and asks GitHub CLI to verify every artifact attestation with the exact signer workflow. Lifecycle `Pass` records require macOS 26 arm64 or Windows 11 25H2 x64 build 26200-or-later host structures. Thirty-six local Python tests pass; this remains `Source` evidence only.
- 2026-08-02 evidence hardening: matrix schema 2 removes the impossible self-referential `verificationCommit` field. The strict gate derives the clean evidence checkout's `HEAD`, verifies source ancestry, verifies that commit exists on GitHub, and compares the committed matrix/evidence contents with the checkout. Every `Pass` record must use the public-safe Pass Evidence Record header, bind the official Draft, source commit, workflow run, and all five exact asset hashes, and reject historical `Fail` evidence. It also verifies the Draft is still unpublished and its asset set is exact. Forty-three local Python tests, macOS localization/SwiftUI contracts, macOS release-trust fixture, and 11 macOS CTest cases pass. No GitHub workflow, Draft asset, Windows host acceptance, or Stable publication occurred.
- 2026-08-02 documentation-only contract update: the matrix issue now makes per-gate evidence targets, clean public Git provenance, owner gating, exact-baseline advisory semantics, and historical-Fail supersession explicit while preserving the sourceCommit/descendant verification boundary. No status or evidence state changed.
- 2026-08-04 replacement-candidate verification: official run `30900259989` passed all four jobs for `v1.0.0` at `4ac30af919ef455e1642670fae54f1f3d576ad31`. Draft `364784763` contains exactly five assets; downloaded hashes, `SHA256SUMS.txt`, both SPDX 2.3 documents, and all five repository/source/ref/signer-constrained attestations passed. Candidate-specific Pass records now cover every non-lifecycle gate. The strict gate remains intentionally blocked by macOS Tahoe `Pending` and Windows 11 25H2 x64 `Fail`.
