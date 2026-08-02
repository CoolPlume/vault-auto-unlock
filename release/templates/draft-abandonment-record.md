# Draft Abandonment Record Template

Use this template only when an **unpublished** canonical GitHub Draft can no
longer remain the source of the eventual Atomic Stable Release. It is the
auditable exception to the normal Draft updater; it does not authorize, carry
out, or script any remote action.

Copy this file to a new, never-overwritten record named
`release/evidence/draft-abandonment-YYYYMMDD-vX.Y.Z[-N].md`. Complete the
pre-abandonment snapshot before requesting explicit human authorization, then
add the outcome after the authorized operation. Keep only public-safe,
redacted facts in the completed record.

Do not use this process after Stable Publish. Published Releases and their
assets are immutable; a correction requires a new Semantic Version instead.

Before Stable Publish, the same Semantic Version, canonical tag text, and
public asset names may be reused only when this record is completed, the old
unpublished Draft and tag are retired, and explicit human authorization
permits that narrow reuse. A normal Draft updater may reuse an attachment only
when its SHA-256 is unchanged; it must never silently replace bytes under an
existing name. Any changed hash requires a fresh exact-artifact evidence chain.

## Public-Safe Boundary

Allowed: repository slug, tag, commit SHA, public metadata values, workflow
run ID or URL, public asset names, SHA-256 values, attestation references, and
sanitized authorization/outcome summaries.

Never record a token, credential, signing material, private key, user name,
email address, local path, host name, Settings File content, password,
diagnostic payload, or copied command output. Do not paste a private release
URL when its repository or visibility is not public.

## Record Header

- Record status: `<Prepared | Authorized | Completed | Stopped>`
- Record schema: `1`
- Created at (UTC): `<YYYY-MM-DDTHH:MM:SSZ>`
- Completed or stopped at (UTC): `<YYYY-MM-DDTHH:MM:SSZ | Not applicable>`
- Repository: `<owner/vault-auto-unlock>`
- Scope: `Unpublished Draft and canonical tag only`

The `<owner>` value must be the human-selected public repository owner. Do not
create an official Draft, or treat a replacement as releasable, while the
repository identity is unresolved.

`Completed` is valid only after the outcome below has been observed. `Stopped`
means no abandonment occurred; retain the reason without implying a remote
change.

## Why the Existing Draft Cannot Continue

- Trigger: `<Publish Date changed | Build Sequence changed | other artifact-affecting metadata changed | exact asset set changed | workflow/provenance invalidated | other>`
- Public-safe summary: `<why the normal updater must not modify this Draft>`
- Affected Release Metadata fields and old-to-new values:
  `<field: old value -> intended value>`
- Stable Release check: `<confirmed unpublished at UTC timestamp>`

## Pre-Abandonment Draft Snapshot

- Draft tag: `<vX.Y.Z>`
- Draft title/display version: `<YYYYMMDD (X.Y.Z)>`
- Draft target/source commit: `<40-character lowercase SHA>`
- Draft verification commit: `<40-character lowercase SHA | None>`
- Draft workflow run: `<run ID or public URL>`
- Draft state observed at (UTC): `<YYYY-MM-DDTHH:MM:SSZ>`
- Draft/prerelease state: `<Draft: yes; prerelease: no>`
- Draft release reference: `<public release ID or omit>`

The canonical tag and GitHub Release target point to the Draft's artifact
`sourceCommit`. A verification commit may be a later descendant that contains
the matrix and evidence, but it never retargets the Draft or Release.

Record the complete asset inventory exactly as observed. Do not normalize a
missing or unexpected attachment into the intended five-asset set. Use
`Missing`/`Not available` where needed and add an `Unexpected attachment` row
for every extra file.

The intended five roles are the Windows Setup, macOS DMG, Windows SPDX
document, macOS SPDX document, and `SHA256SUMS.txt`. The checksum manifest lists
the four non-manifest files; its own SHA-256 and Release Provenance/attestation
are external and must be recorded in the final column.

| Role | File name | SHA-256 | Attestation or provenance reference |
| --- | --- | --- | --- |
| Windows x64 Setup | `<...>` | `<64-character lowercase SHA>` | `<...>` |
| macOS arm64 DMG | `<...>` | `<64-character lowercase SHA>` | `<...>` |
| Windows SPDX SBOM | `<...>` | `<64-character lowercase SHA>` | `<...>` |
| macOS SPDX SBOM | `<...>` | `<64-character lowercase SHA>` | `<...>` |
| Checksum manifest | `SHA256SUMS.txt` | `<64-character lowercase SHA>` | `<...>` |
| Unexpected attachment | `<file name | None>` | `<SHA | Not available>` | `<...>` |

## Explicit Human Authorization

- Authorization status: `<Not requested | Denied | Approved>`
- Authorization recorded at (UTC): `<YYYY-MM-DDTHH:MM:SSZ | Not applicable>`
- Public-safe decision reference: `<issue, task, or concise decision summary; no personal identity>`
- Authorized abandonment scope: `<retire this unpublished Draft and its canonical tag>`
- Replacement remote-operation scope: `<included in this decision | separate decision reference | not authorized>`

An approval here is intentionally narrow. It does not authorize Stable
publication, mutation of a published Release, reuse of local artifacts, or a
change outside the stated Draft/tag scope.

## Authorized Outcome

Complete this section only after the approved operation. This template provides
no command for it.

- Draft outcome: `<retired | unchanged | not found | failed>`
- Canonical tag outcome: `<retired | unchanged | not found | failed>`
- Outcome observed at (UTC): `<YYYY-MM-DDTHH:MM:SSZ>`
- Stable Release remained unpublished: `<yes | no>`
- Public-safe outcome summary: `<what was observed, including any stop/failure>`

If the outcome is not a clean retirement and no Stable Release was published,
leave the record `Stopped` or `Authorized` as appropriate and resolve the
exception before any replacement Draft is made.

## Replacement Release Identity

- Replacement Semantic Version: `<X.Y.Z>`
- Replacement Publish Date (Asia/Shanghai): `<YYYYMMDD>`
- Replacement Build Sequence: `<non-negative integer; first candidate 0, first same-day rebuild 1>`
- Replacement display version: `<YYYYMMDD (X.Y.Z)>`
- Replacement canonical tag: `<vX.Y.Z>`
- Replacement source commit: `<40-character lowercase SHA | Pending>`
- Relationship to the abandoned tag: `<new tag text | authorized reuse after retirement>`

The replacement identity must come from regenerated `release/release.json` and
its checked-in projections. A tag text that is reused after retirement still
needs this record and a newly observed source commit; it must never be silently
retargeted by the normal Draft updater. Reused asset names likewise require
explicit authorization and newly recorded hashes/provenance; no previous
asset bytes or exact-artifact `Pass` may be carried forward implicitly.

## Required Clean Rebuild and Acceptance Reset

- [ ] Regenerate and validate the Release Metadata projections.
- [ ] Confirm explicit human authorization covers the replacement canonical
      tag and Draft; otherwise obtain and record a separate decision.
- [ ] Run the official Draft workflow from that tag; do not upload a local
      artifact as a substitute.
- [ ] Record new exact asset hashes, SBOMs, attestations, source commit, and
      workflow run.
- [ ] Rerun every required release gate and restart all candidate-dependent
      and exact-artifact acceptance rows for the replacement assets.
- [ ] Retain historic `Fail` evidence; do not relabel it as `Pass`.
- [ ] Do not carry a prior Draft's exact-artifact `Pass` forward to the
      replacement asset set.

A completed abandonment record is historical audit evidence only. It cannot
satisfy a Release Verification Matrix gate for the replacement Draft.
