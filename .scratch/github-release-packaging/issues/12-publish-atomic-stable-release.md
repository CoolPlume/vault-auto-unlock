# Publish the immutable atomic Stable Release

Status: ready-for-human

Blocked by: 10, 11

Spec: [../spec.md](../spec.md)

## Work

- Confirm issue 08 recorded a clean public-Git-source audit, the human-selected owner/org, public repository security configuration, canonical tag, and Draft workflow run without opening the real Settings File. Do not create, replace, or upload Draft assets in this issue.
- Treat the checked-in Publish Date as stale until the first authorization selects the actual date. Confirm the actual `Asia/Shanghai` publication date; if it differs from Release Metadata, stop: update metadata, rebuild both artifacts, recreate SBOM/checksum/attestations, and rerun issues 09-11.
- If an unpublished Draft crosses the date or any artifact-affecting field changes, require the public-safe Draft Abandonment Record and narrow human authorization before rebuilding; reuse of the same Semantic Version, canonical tag, or asset names is allowed only through that controlled procedure.
- Confirm every required Release Verification Matrix row is `Pass` for the exact Draft asset hashes, that both platforms share the same artifact source tag/commit, Semantic Version, and Publish Date, and that the committed verification record is a descendant of that source commit while the tag and Release target remain on `sourceCommit`.
- Present the final asset list, warnings, release notes, matrix, and irreversible publication boundary to the user. This is the second independent human authorization point: publish `v1.0.0` only after explicit final confirmation, as one non-prerelease Stable Release with both platforms.
- After publication, verify immutable state and public download metadata. Never replace/delete a published artifact; prepare `1.0.1` for any correction.

## Acceptance

- No Stable publication occurs before the explicit final human gate and all dependencies are resolved. Earlier repository/tag/Draft mutations are limited to the separately authorized issue 08 operational run.
- The public release title, tag, filenames, embedded versions, checksums, SBOMs, attestations, commit, and actual Publish Date agree exactly.
- Both Platform Release Artifacts become public in the same Stable Release; there is no public RC/prerelease and no platform-leading release.
- Published assets are immutable and any later change requires a new Semantic Version.
- The final record preserves all `Pass`/`Source`/`Untested` boundaries and never claims support for advisory-range systems.
- Every required gate has a declared evidence target and exact public-safe evidence; local `Source` checks never become `Pass` merely because they are repeatable.
- Historical `Fail` evidence remains linked when a current candidate later passes; publication cannot erase or reinterpret a prior failure.

## Comments

- This ticket is intentionally `ready-for-human` because repository publication is external and irreversible. The current task does not execute it.
- 2026-08-02 readiness audit: issues 10 and 11 are unresolved, the gate checker is not releasable, no exact Draft assets or remote security evidence exists, and the planned `20260801` Publish Date has elapsed. Stable publication remains blocked; no repository, push, tag, asset, Draft, or Release mutation was performed.
- 2026-08-02 documentation-only contract update: Stable publication now explicitly separates first authorization (owner/repository/tag/Draft) from second authorization (irreversible Stable Publish), preserves stale-date and abandonment rules, keeps sourceCommit/descendant verification distinct, and retains historical Fail evidence. No status or remote operation changed.
- 2026-08-04 current candidate: Draft `364784763` is unpublished, non-prerelease, and
  contains the exact five verified 20260804 assets from source commit
  `4ac30af919ef455e1642670fae54f1f3d576ad31`. Every non-lifecycle gate is `Pass`.
  Stable publication remains blocked by macOS Tahoe `Pending` and Windows 11 25H2 x64
  `Fail`; no policy exception or substitute host has been accepted.
