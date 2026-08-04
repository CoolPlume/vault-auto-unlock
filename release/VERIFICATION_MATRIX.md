# Release Verification Matrix

`VERIFICATION_MATRIX.json` is the machine-readable, versioned record for the
`1.0.0` Build Sequence 0 candidate dated 20260804. It is tied to canonical
Release Metadata, tag `v1.0.0`, source commit `4ac30af919ef455e1642670fae54f1f3d576ad31`,
workflow run `30900259989`, exact asset hashes, provenance, hosts, and evidence
paths for every completed gate.
The values `Pass`, `Source`, `Pending`, `Fail`, and `Untested` are intentionally
not interchangeable. `Source` proves an implementation or static contract;
only `Pass` satisfies a required Stable Release gate.

The public repository owner is recorded as `CoolPlume/vault-auto-unlock`. The
prior 20260803 Build Sequence 1 Draft and tag are retained under a preserved
Draft Abandonment Record. The active 20260804 Official Draft is unpublished and
non-prerelease. Its CI, source, exact-asset, SBOM, checksum, provenance, platform
floor, localization/update-seam, and repository-security gates are `Pass`.
macOS lifecycle acceptance remains `Pending`, and the historical Windows
lifecycle `Fail` remains visible and release-blocking.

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

The second command must still fail for the checked-in candidate because both
real-host lifecycle gates are not `Pass`. It will become successful only after
every `requiredForStable` row is `Pass`, every passed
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
