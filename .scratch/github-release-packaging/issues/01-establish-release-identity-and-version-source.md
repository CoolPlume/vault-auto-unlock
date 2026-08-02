# Establish Vault Auto Unlock identity and one Release Metadata source

Status: ready-for-human

Spec: [../spec.md](../spec.md)

## Work

- Make `release/release.json` the only editable source for product name, executable stem, bundle identifier, repository name, Semantic Version, Publish Date, and Build Sequence.
- Add generation/validation that projects the manifest into Xcode, Info.plist, MSBuild resources, Windows executable metadata, Inno Setup, DMG labels, filenames, About/version text, SBOM metadata, and release workflow inputs.
- Replace the public and technical `OnePasswordAutoUnlock` application identity with `Vault Auto Unlock` / `VaultAutoUnlock`, including build targets, resources, startup registrations, AppInstance/mutex identity, window class names, installed paths, diagnostics, and user-facing product text.
- Preserve “1Password” only when referring to the supported external desktop application. Add the independent-third-party/non-affiliation identity and remove any borrowed vendor visual asset.
- Implement conservative identity migration. macOS may validate/copy only non-sensitive preferences when the new data root is absent; it clears any password and Login Unlock/Resident Startup state, requires fresh plaintext-risk acknowledgement before saving a new password, identifies/removes stale startup registration, and guides the user through old/new Accessibility entries without deleting old data or the old app. Windows keeps old portable data outside the new identity until issue 05's explicit import.
- Generate the initial projections for `1.0.0` and the checked-in candidate date `20260801`; keep that Publish Date stale until a human authorizes the actual stable-publication date rather than inferring today's date.
- Map Build Sequence `0` to the initial internal build and the first same-day replacement exactly to sequence `1`, without changing the public version string; do not skip the first replacement sequence.
- Treat a clean public Git checkout as the only official source for a release build. Local workspace state and locally built payloads remain `Source` evidence and cannot become official artifacts.

## Acceptance

- A repository search and generated-file audit show one canonical Release Metadata source and no independently maintained `1.1.0` or old product identity on production/package surfaces.
- Validation fails on drift among manifest, tag form, embedded versions, filenames, bundle identifier, executable name, and visible version.
- The expected initial projections are `v1.0.0`, `20260801 (1.0.0)`, `1.0.0.0`, `com.ziruo.vaultautounlock`, and the names specified by the spec.
- The checked-in `20260801` value is not an authorization to publish; a human-selected date must be recorded before the official tag/Draft build, followed by regeneration and full revalidation.
- Reusing an unpublished Draft, canonical tag, or asset names after an artifact-affecting change requires an explicit Draft Abandonment Record and narrow human authorization; no silent retargeting is accepted.
- Each identity/metadata gate names `tag/CI`, `exact Draft artifact`, or `real host` as its evidence target; local generation and static inspection remain `Source`.
- Migration tests use synthetic old data, prove copy-only behavior, and keep Settings, startup state, and Accessibility authorization as separate evidence.
- No real Settings File, password, user evidence, remote repository, tag, or Release is read, changed, or published.

## Comments

- This is an identity and metadata change, not evidence that either installed application runs successfully.
- 2026-08-02 source audit: `release/release.json`, generated Xcode/MSBuild projections, application metadata, package names, and local metadata tests use the Vault Auto Unlock `1.0.0` identity consistently. This is `Source`, not installed-application acceptance.
- The planned Publish Date `20260801` has elapsed in `Asia/Shanghai`. Before an official build or Stable publication, a human must select the actual publication date; then all projections and both platform artifacts must be regenerated and revalidated. No tag, remote, asset, or Release has been created.
- 2026-08-02 metadata follow-up: release tests, macOS trust/SwiftUI contracts, and the Windows installer contract now derive candidate version, date, tag, display version, build version, and asset expectations from `release/release.json` or its projections. Windows build messages and the DMG first-open guide no longer hard-code `1.0.0`; the guide renders the Semantic Version during packaging. This is `Source` evidence only; no Windows host execution occurred.
- 2026-08-02 documentation-only contract update: the issue now records the stale-until-authorized Publish Date, the `0 -> 1` replacement sequence, clean public Git provenance, and abandonment-gated unpublished Draft/tag/name reuse. No status or runtime evidence changed.
