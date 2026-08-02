# Pass Evidence Record Template

Copy this template to `release/evidence/<gate-id>-<publish-date>.md` only after
the named control has passed against the official Draft. Replace every angle-
bracketed placeholder. Keep the field labels and the `Verification Commit`
marker exactly as shown; the strict release gate derives that commit from the
clean checkout containing this record and verifies it exists on GitHub.

One record describes one gate. A historic, local, `Source`, `Pending`, `Fail`,
or `Untested` record must remain separate and cannot be edited into this form.
Do not include credentials, private paths, host names, Settings File contents,
passwords, raw diagnostics, or copied command output.

## Required Machine-Checked Header

Gate ID: <exact gate id from VERIFICATION_MATRIX.json>
Status: Pass
Evidence Target: <tag/CI | exact Draft artifact | real host>
Official Draft: https://github.com/<owner>/vault-auto-unlock/releases/tag/<vX.Y.Z>
Source Commit: <40-character lowercase source commit SHA>
Verification Commit: derived from this committed record
Workflow Run: https://github.com/<owner>/vault-auto-unlock/actions/runs/<run-id>
Artifact SHA-256:
- <exact Windows Setup file name>: <64-character lowercase SHA-256>
- <exact macOS DMG file name>: <64-character lowercase SHA-256>
- <exact Windows SPDX SBOM file name>: <64-character lowercase SHA-256>
- <exact macOS SPDX SBOM file name>: <64-character lowercase SHA-256>
- SHA256SUMS.txt: <64-character lowercase SHA-256>

`SHA256SUMS.txt` lists the four preceding files. Its own SHA-256 and Release
Provenance/attestation are external values recorded here and in the matrix; do
not add the manifest's digest to its own contents. Replace `<owner>` with the
selected public repository owner before recording evidence.

## Observation

- Observed at (UTC): `<YYYY-MM-DDTHH:MM:SSZ>`
- Host or control environment: `<public-safe structured description>`
- Observed 1Password stable version/build (acceptance sample only): `<exact version/build or Not applicable>`
- Procedure: `<bounded steps that exercised this gate>`
- Result: `<what was directly observed>`
- Redactions: `<what was deliberately omitted; never include secrets first>`

The recorded 1Password version/build is the exact sample used for this gate; it
must not be generalized into a compatibility guarantee for all 1Password
versions. A current `Pass` may supersede an active historical `Fail`, but the
historical record and its link remain retained and unchanged.

## Reproduction

- Tool and version: `<tool version>`
- Command or UI path: `<public-safe exact procedure>`
- Input identity: `<official asset name and SHA-256, or exact source commit>`
- Output identity: `<public-safe result or output SHA-256>`

Before changing the matrix row to `Pass`, commit this record together with the
updated matrix, push that commit, and run the strict gate from the same clean
checkout with the five exact downloaded Draft assets outside the repository.
