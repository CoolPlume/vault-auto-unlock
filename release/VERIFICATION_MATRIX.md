# Release Verification Matrix

`VERIFICATION_MATRIX.json` is the machine-readable, versioned record for the
`1.0.0` Build Sequence 1 candidate. It is tied to the canonical Release Metadata, the eventual
tag and commit, exact asset hashes, workflow run, host, and evidence paths.
The values `Pass`, `Source`, `Pending`, `Fail`, and `Untested` are intentionally
not interchangeable. `Source` proves an implementation or static contract;
only `Pass` satisfies a required Stable Release gate.

The public repository owner is recorded as `CoolPlume/vault-auto-unlock`. The
prior Build Sequence 0 Draft was retired under its preserved Draft Abandonment
Record. The active Build Sequence 1 matrix records source commit `fbe1050`,
workflow `30816143097`, five official asset hashes, and attestation
`38573746`; metadata, contract, localization/update, deterministic platform,
and remote repository security gates are Pass, while real-host lifecycle rows
remain open.

Each gate has one Evidence Target:

| Evidence Target | Required direct observation |
| --- | --- |
| `tag/CI` | The named control succeeds on the canonical source tag in the official GitHub Actions run. |
| `exact Draft artifact` | The downloaded official Draft asset set, hashes, SBOMs, or attestations are inspected. |
| `real host` | The required platform behavior is observed on a named host using the exact downloaded Draft artifact. |

Local checks aimed at another target remain `Source`. A later current-candidate
`Pass` updates the active row and links its [Pass Evidence Record](templates/pass-gate-evidence.md)
without deleting or rewriting historical `Fail` evidence.

Run the gate checker before any publication action:

```sh
python3 scripts/check_release_gate.py
python3 scripts/check_release_gate.py --require-releasable \
  --asset-dir /path/to/exact-downloaded-draft-assets
```

The second command must fail for the checked-in candidate. It will become
successful only after every `requiredForStable` row is `Pass`, every passed
gate has its target and a machine-checked [Pass Evidence Record](templates/pass-gate-evidence.md),
all five exact Draft assets have hashes and provenance, the matrix records its
artifact `sourceCommit`, selected repository owner, and workflow run, and the
Publish Date matches the current `Asia/Shanghai` calendar date. The canonical
tag and GitHub Release target remain on `sourceCommit`; the descendant
verification commit is derived from the clean checkout containing the matrix
and evidence and never replaces that target. Its SHA cannot be embedded in its
own contents. The command verifies that this descendant exists on GitHub, then
checks the downloaded asset directory, the exact still-unpublished Draft,
canonical tag/commit ancestry, GitHub workflow run, and each GitHub attestation
through `gh`. Advisory operating-system rows remain `Untested` by policy and
are not required Stable gates, including future versions above a Validated
Baseline; they receive a non-blocking Compatibility Advisory.

The five official assets are the Windows Setup, macOS DMG, Windows SPDX
document, macOS SPDX document, and `SHA256SUMS.txt`. The checksum manifest lists
the four non-manifest files and cannot contain its own digest. Its own SHA-256
and Release Provenance/attestation are recorded externally in the matrix and
each Pass Evidence Record.

The exact stable 1Password version/build observed during a real-host gate must
be recorded as an acceptance sample only. It does not establish compatibility
for every 1Password version.

Two independent human authorization points are required: authorization for
repository initialization, canonical tag push, and Draft creation; then a
second authorization for irreversible Stable Publish after all required gates
are `Pass` and the exact evidence is complete.
