# Release metadata

`release.json` is the single source for the public product identity and both
platform versions. Build scripts may render platform-native generated files,
but those files must never become independent version sources.

`publishDate` is the intended GitHub stable Release **Publish** date in
Asia/Shanghai. Both binaries embed it before human acceptance. If the Draft is
not published on that calendar date, update the value, rebuild both artifacts,
and repeat every required release gate.

The authorized candidate Publish Date is `20260803` in Asia/Shanghai. Both
platform projections and the official workflow must use this value. If the
Draft is not published on that calendar date, abandon the unpublished
candidate and rebuild with a new Publish Date before acceptance.

If an artifact-affecting value changes after a Draft exists, do not use the
normal Draft updater to move its tag or replace its asset set. First create a
public-safe [Draft Abandonment Record](templates/draft-abandonment-record.md),
obtain explicit human authorization to abandon the unpublished Draft and
canonical tag, then regenerate metadata, create a fresh tag and Draft, and
repeat acceptance. The record is an audit trail, not an authorization or a
gate result. This is never allowed after Stable Publish.

`buildSequence` is `0` for the first candidate and `1` for the first same-day
rebuild (`0 -> 1`). Increment it once per additional candidate; do not skip
the first rebuild to `.2`. The current replacement uses `1` because the prior
Build Sequence 0 workflow was abandoned after its official Draft assets were
found to predate required fixes; it did not produce a published Release or
immutable asset that could consume the replacement sequence. The user-visible
version remains `YYYYMMDD (x.y.z)`; platform build metadata records the
sequence.

An unpublished Draft, its canonical tag, and its public asset names may be
reused only after a public-safe [Draft Abandonment Record](templates/draft-abandonment-record.md)
has been completed and explicit human authorization permits that narrow reuse.
The old Draft and tag must be retired first. A normal Draft updater may reuse an
attachment only when its SHA-256 is unchanged; it must never silently replace
bytes under an existing name. This exception ends at Stable Publish.

The verification matrix records two different commits when an official Draft
is accepted: `sourceCommit` is the immutable canonical tag, binary source, and
GitHub Release target; the verification commit is the later clean `HEAD`
containing the complete redacted acceptance evidence and matrix. Its SHA is
derived from Git instead of being written into its own contents, which would be
a circular hash. The final gate requires the verification commit to be a
source-commit descendant and to exist on GitHub; it never moves the tag or
Release target away from `sourceCommit`.

Every matrix row promoted to `Pass` replaces source-code path references with a
public-safe [Pass Evidence Record](templates/pass-gate-evidence.md). Each record
binds one Gate ID to its required Evidence Target (`tag/CI`, `exact Draft
artifact`, or `real host`), the official Draft, source commit, workflow run, and
all five exact asset hashes. `Source` is not `Pass`; a current `Pass` updates
the active row while historic `Fail` evidence remains separate and retained.

The owner/org for the public repository is a required human decision before
any Draft is created. Until `owner/vault-auto-unlock` is recorded, no official
Draft or releasable gate exists.

The official release contains exactly five assets: the Windows Setup, macOS
DMG, Windows SPDX document, macOS SPDX document, and `SHA256SUMS.txt`.
`SHA256SUMS.txt` lists the four preceding files and cannot list itself; the
manifest's own SHA-256 and Release Provenance/attestation are external.

Real-host acceptance records the exact observed stable 1Password version/build
as an acceptance sample only. It is not a compatibility promise for every
1Password version. Systems above a Validated Baseline receive a non-blocking
Compatibility Advisory and remain explicitly `Untested`.

There are two independent human authorization points: first, repository
initialization, canonical tag push, and Draft creation; second, irreversible
Stable Publish after all required gates are `Pass` and evidence is complete.
Automation may prepare local artifacts and records but must not perform either
remote authorization or publication on its own.

Windows 11 25H2 operators should follow the [Windows acceptance runbook](WINDOWS_25H2_ACCEPTANCE_RUNBOOK.md).
It covers the local redirection smoke, unsigned Setup lifecycle, evidence
redaction, and the required rerun against the exact official Draft. A local
build never substitutes for an official Draft asset.

Validate and inspect the rendered values with:

```sh
python3 scripts/release_metadata.py --json
```

Immediately before Stable Publish, run the strict gate from the committed
verification checkout with the five exact downloaded Draft assets in an
otherwise empty directory:

```sh
python3 scripts/check_release_gate.py --require-releasable \
  --asset-dir /path/to/exact-downloaded-draft-assets
```

This command rejects a dirty or unpushed verification checkout and verifies
local hashes/checksums, the exact still-unpublished Draft, tag and commit
ancestry, the GitHub workflow run, and GitHub artifact attestations through
`gh`.

After a stable immutable Release is published, never rebuild or replace its
assets. Any changed binary requires a new semantic version.
