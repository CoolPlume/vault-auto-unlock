# Public GitHub Release Packaging

Status: approved; implementation and runtime acceptance are pending. This document records the confirmed release contract and does not turn existing source, build, or historical evidence into a runtime Pass.

## Goal

把当前双平台应用整理为可在公开 GitHub 仓库中发布的 **Vault Auto Unlock**：macOS 与 Windows 使用统一身份、统一版本和同一次稳定版发布，各自提供明确的安装、手动升级和卸载生命周期。正式二进制由 GitHub Actions 从同一提交产生，并以校验值、SBOM、构建来源证明和真实平台验收弥补“未签名分发”带来的可验证身份缺口。

本规格同时约束首次公开发布前的产品更名、系统版本门、明文密码披露、隐私边界、未来更新检测与多语言扩展 seam，以及公开仓库所需的安全与贡献契约。

## Sources and superseding decisions

- Canonical Release Metadata: [`release/release.json`](../../release/release.json)
- Domain language: [`CONTEXT.md`](../../CONTEXT.md)
- Public identity and install lifecycle: [ADR-0047](../../docs/adr/0047-publish-vault-auto-unlock-installers-through-github.md)
- Unsigned release and provenance: [ADR-0048](../../docs/adr/0048-use-unsigned-artifacts-with-ci-provenance.md)
- Platform floors and validation baselines: [ADR-0049](../../docs/adr/0049-enforce-platform-floors-and-validate-current-baselines.md)
- Windows WinUI payload architecture retained inside the installer: [ADR-0037](../../docs/adr/0037-adopt-winui-3-for-windows-management.md)
- Plaintext Settings File risk retained: [ADR-0046](../../docs/adr/0046-retain-plaintext-settings-as-an-accepted-risk.md)
- Current Windows lifecycle failure evidence: [sanitized historical summary](../../release/evidence/windows-resident-lifecycle-20260731.md)
- Microsoft Smart App Control behavior: [Smart App Control FAQ](https://support.microsoft.com/en-us/windows/security/threat-malware-protection/smart-app-control-frequently-asked-questions)

ADR-0047 supersedes ADR-0037 only for portable public delivery and installer
lifecycle. It also supersedes ADR-0025's repository-root Settings Bootstrap and
ADR-0026's old public bundle identity/path; those remain historical migration
sources only. ADR-0048 supersedes ADR-0045, the Developer ID premise in
ADR-0029, ADR-0021's future signed/notarized distribution premise, and
ADR-0027's requirement to replace ad-hoc signing for public delivery. ADR-0049
supersedes ADR-0041 and the version-range portions of ADR-0018/0038. Their
unrelated architectural decisions remain active.

## Evidence language

Release work must keep these states distinct:

| State | Meaning |
| --- | --- |
| `Pass` | The exact required behavior was observed on the specified runtime and artifact. |
| `Source` | Static source, configuration, or build inspection supports the contract but does not establish runtime behavior. |
| `Pending` | Required evidence has not been collected. |
| `Fail` | The exact required behavior was attempted and did not satisfy the contract. |
| `Untested` | Testing is deliberately outside the release matrix; this is not a compatibility claim and does not block release where this spec says so. |

`Partial Pass` is never sufficient for a release gate. Historical evidence, locally built payloads, source inspection, and a successful build cannot be relabeled as a runtime `Pass`.

For a non-lifecycle release-control gate, `Pass` means the exact scoped control
was observed and recorded against the official source commit, workflow run, or
downloaded artifact named by the matrix. It does not make a broader runtime or
compatibility claim. Local static/build evidence remains `Source` until that
exact official control has run and its redacted evidence is committed.

Every `Pass` row references a public-safe [Pass Evidence Record](../../release/templates/pass-gate-evidence.md)
whose machine-checked header binds its Gate ID, official Draft, source commit,
workflow run, and all five exact asset SHA-256 values. The verification commit
is the clean committed checkout containing the final matrix and evidence. Its
SHA is derived and verified locally and on GitHub rather than embedded in its
own contents, which would create an impossible self-referential commit hash.

Every gate also has one Evidence Target:

| Evidence Target | What may satisfy it |
| --- | --- |
| `tag/CI` | A successful named control on the canonical source tag in the official GitHub Actions run. |
| `exact Draft artifact` | Direct inspection of the downloaded official Draft asset set, hashes, SBOMs, or attestations. |
| `real host` | A recorded observation on the required platform using the exact downloaded Draft artifact. |

Local checks and evidence aimed at a different target remain `Source`. A later
current-candidate `Pass` updates the active row but links to, and never deletes
or rewrites, any historical `Fail` evidence.

## Canonical Release Metadata

The checked-in manifest currently defines:

| Field | Confirmed value |
| --- | --- |
| Product name | `Vault Auto Unlock` |
| Executable stem | `VaultAutoUnlock` |
| macOS bundle identifier | `com.ziruo.vaultautounlock` |
| GitHub repository name | `vault-auto-unlock` |
| Semantic Version | `1.0.0` |
| Publish Date | `20260801` |
| Build Sequence | `0` |

`release/release.json` is the only editable source for these values. Xcode, MSBuild resources, Inno Setup, DMG generation, user-visible About/version text, asset names, workflows, SBOM metadata, and release notes must consume generated or validated values from this manifest; none may carry an independently maintained release version.

For the confirmed initial metadata, the required projections are:

- Git tag: `v1.0.0`
- GitHub Release title: `20260801 (1.0.0)`
- User-visible version: `20260801 (1.0.0)`
- macOS `MARKETING_VERSION`: `1.0.0`
- macOS initial `CFBundleVersion`: `20260801`
- Windows Product/File version: `1.0.0.0`
- DMG volume label: `Vault Auto Unlock 1.0.0`

Build Sequence `0` is the first build for a Publish Date. A same-day replacement candidate increments the sequence and receives a collision-free internal bundle/build suffix; the first rebuild uses sequence `1`. The public title and asset names remain based on Publish Date and Semantic Version, but every candidate replacement invalidates previous acceptance evidence.

Publish Date means the actual stable GitHub `Publish` date in `Asia/Shanghai`, not a build, tag, workflow, or draft-creation date. If the draft is not published on `20260801`, the manifest must be updated to the actual date, both artifacts rebuilt from the same commit, and the complete release matrix rerun. Once a Stable Release is public, its tag and assets are immutable; any change requires a new Semantic Version such as `1.0.1`.

An unpublished Draft is not silently retargeted. If Publish Date, Build
Sequence, or another artifact-affecting value changes after Draft creation,
preserve a public-safe [Draft Abandonment Record](../../release/templates/draft-abandonment-record.md),
obtain explicit human authorization to abandon the unpublished Draft and its
canonical tag, then regenerate metadata, create a fresh canonical tag, build a
new Draft, and restart the exact-artifact acceptance matrix. Before Stable
Publish, the same Semantic Version, canonical tag text, and asset names may be
reused only when that narrow authorization explicitly permits reuse after the
old Draft and tag are retired. A normal Draft updater may reuse an attachment
only when its hash is unchanged; it never silently replaces bytes. The record takes a
read-only snapshot before authorization, records the narrow authorized outcome,
and cannot count as a replacement-Draft gate result. It contains no remote
command, credential, private path, or user data. This exception ends when the
Stable Release is published: published tags and assets are never deleted,
moved, or replaced.

## Public product identity and migration

The public display name is **Vault Auto Unlock**. It must be described as an independent, unofficial third-party automation tool for the 1Password desktop application, with no affiliation, endorsement, or sponsorship by 1Password or AgileBits. The project must not use 1Password's logo, icon, or visual assets as its own identity.

The application, installer, About surface, and Release page do not display a personal author, company, or private email. The only copyright subject is the project-level `Vault Auto Unlock contributors` text required by the MIT license; it is not a verified-publisher claim.

The technical identity changes as one migration:

- macOS app: `/Applications/Vault Auto Unlock.app`
- macOS bundle identifier: `com.ziruo.vaultautounlock`
- macOS data root: `~/Library/Application Support/VaultAutoUnlock/`
- Windows executable: `VaultAutoUnlock.exe`
- Windows per-user install root: `%LOCALAPPDATA%\Programs\VaultAutoUnlock\`
- GitHub repository: `vault-auto-unlock`
- build targets, resources, startup registrations, mutex/AppInstance identity, window class names, diagnostics, and formal documentation use the new identity.

On macOS, the new bundle identity cannot inherit the old Accessibility authorization. If the new data root is absent, migration may validate the old data root and copy only non-sensitive preferences. It never reads the repository-root `settings.ini`, copies the old password, preserves either startup behavior as enabled, or deletes the old app/data. It removes or identifies stale old startup registrations, directs the user to remove the old Accessibility entry, and guides them to authorize the new app. The user must give a fresh plaintext-risk acknowledgement before saving a new password. A copied preference is not evidence that authorization or startup state migrated.

On Windows, former portable users receive only Legacy Portable Settings Import. On first applicable launch, the user explicitly selects the old `settings.ini`; the application validates it and may import functional preferences, Sidebar Presentation Preference, and window placement. It may copy a password only after the blocking plaintext-risk acknowledgement. Login Unlock and Resident Startup remain disabled until the user explicitly enables them after import. The import does not scan any directory, import `last-status.txt`, delete the source, or establish ongoing synchronization. The success message warns that the source may still contain a plaintext password and leaves deletion to the user.

## Platform and compatibility contract

Only these architectures are released:

- macOS: `arm64`
- Windows: `x64`

macOS x86_64, Universal 2, and Windows ARM64 artifacts are out of scope.

### macOS

- Deployment Floor: macOS 15 Sequoia.
- Validated macOS Baseline: macOS 26 Tahoe on arm64.
- Below macOS 15: the application refuses to run through the Unsupported Platform Gate.
- macOS 26 Tahoe: no version advisory; release acceptance is required on the named macOS 26 host.
- Other macOS releases at or above the Deployment Floor, including future releases above macOS 26: the application may run after a Compatibility Advisory stating that compatibility is untested and not guaranteed.
- Build settings and API use must genuinely support the Deployment Floor; changing a version constant without availability-safe code is insufficient.

### Windows

- Deployment Floor: Windows 10 22H2 build `19045`.
- Validated Windows Baseline: Windows 11 25H2 build `26200`.
- Below build `19045`: both installer and application refuse through the Unsupported Platform Gate.
- Windows 11 25H2 build `26200` or a later build of that named release: no version advisory; release acceptance is required on the named Windows 11 25H2 x64 host.
- Other Windows releases/build families at or above build `19045`, including future releases after Windows 11 25H2: installation/execution may continue after an untested Compatibility Advisory.
- The executable repeats the check so copying the installed self-contained payload cannot bypass the installer gate.

For both platforms, the Management Window displays the advisory once per process as a non-blocking banner. An explicitly invoked CLI writes the advisory to standard error without changing the command's product result. Login Unlock and Resident Startup remain silent; a later Manual Open may then display the advisory. Advisory-range systems are intentionally `Untested`, require no compatibility execution, and do not block publication.

## Release assets

The Atomic Stable Release contains exactly these official binary/evidence assets for the current metadata:

- `VaultAutoUnlock-Windows-x64-20260801-v1.0.0-Setup.exe`
- `VaultAutoUnlock-macOS-arm64-20260801-v1.0.0.dmg`
- `SHA256SUMS.txt`
- `VaultAutoUnlock-Windows-x64-20260801-v1.0.0.spdx.json`
- `VaultAutoUnlock-macOS-arm64-20260801-v1.0.0.spdx.json`

`SHA256SUMS.txt` records the exact Windows Setup, macOS DMG, and both SBOM files. It cannot contain its own digest; the matrix and every Pass Evidence Record bind the manifest's external SHA-256, and GitHub provides its separate Release Provenance attestation as the fifth official asset. GitHub's generated source ZIP/TAR remain available but are not Platform Release Artifacts. Do not publish a portable Windows ZIP, bare EXE, bare `.app`, PKG, or alternate installer.

## Windows install, upgrade, and uninstall

The Windows Platform Release Artifact is an unsigned Inno Setup x64 installer with these rules:

- current user only, `asInvoker`, no UAC request, and no “all users” option;
- fixed installation root `%LOCALAPPDATA%\Programs\VaultAutoUnlock\`, with no scope or destination chooser;
- the unpackaged self-contained WinUI payload remains complete inside that directory;
- `settings.ini` and other application-owned state remain beside `VaultAutoUnlock.exe`, and an upgrade never overwrites them;
- a Start menu shortcut is always created;
- “创建桌面快捷方式” is offered and checked by default;
- “打开 Vault Auto Unlock” appears on the completion page and is unchecked by default;
- no automatic taskbar pinning;
- installation never silently enables Login Unlock or Resident Startup;
- the standard Windows installed-apps uninstall record is registered.

Upgrade is initiated only when the user downloads and runs a newer installer. It performs a bounded, normal shutdown of the existing application, updates known program files, preserves the Settings File and state, and does not launch afterward unless the user selects the unchecked completion option. If the installed Semantic Version is newer, the installer refuses an in-place downgrade with an actionable explanation.

Uninstall normally closes the application, removes current startup registration, Resident Mode state, shortcuts, program files, and uninstall registration. The Uninstall Data Choice defaults to removing `settings.ini`, the saved plaintext password, Last Result, and other known application state; the user may uncheck it to retain those records. Both branches clear saved Login Unlock and Resident Startup flags before retention so reinstall never silently restores either behavior. Retained data must not require retaining executable program files. Cleanup is manifest-driven and must never recursively delete a directory containing unknown files.

## macOS install, upgrade, and uninstall

The macOS Platform Release Artifact is a read-only compressed, unsigned DMG containing only:

- `Vault Auto Unlock.app`;
- an `Applications` folder alias and clear drag direction;
- a Simplified Chinese first-open guide;
- required non-executable presentation assets.

It contains no PKG, automatic script, security-setting helper, or bypass utility. Installation is drag-to-`/Applications`; upgrade is the user's explicit replacement of the existing app. Settings remain outside the bundle and survive replacement. Documentation prohibits overwriting a newer app with an older one. If an older binary encounters a newer Settings File format, it preserves the file read-only and refuses to overwrite it. A deliberate downgrade requires Uninstall Data Choice removal followed by installing the old version; no automatic plaintext backup is created.

The Management Window provides “准备卸载”. It performs a bounded shutdown preparation, disables Login Unlock and Resident Startup in both retained and removed data branches, removes application-owned startup/resident state, and presents the same default-remove/optional-retain Uninstall Data Choice for the Settings File, password, Last Result, and Accessibility Authorization History marker. It then exits, opens `/Applications`, and instructs the user to move the app to the Trash. It also opens or links to System Settings > Privacy & Security > Accessibility because the app cannot reliably delete its own TCC authorization. Cleanup only targets known files and never recursively removes unknown content.

## Unsigned distribution guidance

Both platforms are intentionally unsigned for public-publisher purposes:

- macOS app: ad-hoc signature plus Hardened Runtime, no Developer ID Application identity, no notarization, no staple; DMG unsigned.
- Windows: installer, uninstaller, first-party executable, and first-party libraries have no Authenticode signature and show an unknown publisher.

The GitHub download section, README, Release Notes, installer/DMG guide, and troubleshooting content must disclose this before execution and point to SHA-256 and Release Provenance. No application, installer, script, or workflow may disable or relax a user's security settings.

macOS first-open guidance is ordered:

1. Preferred: attempt to open, then use System Settings > Privacy & Security > Open Anyway and complete Apple's confirmation flow.
2. Advanced: first verify the exact DMG SHA-256, then remove `com.apple.quarantine` only from the exact downloaded DMG path before mounting and copying it.
3. Source route: build the exact public Git tag and treat that local output as a local build, not the official binary.

Direct installed-app quarantine manipulation, temporary global Gatekeeper disablement, recursive quarantine removal, and third-party one-click bypass tools are mentioned only briefly as lower-priority, not-recommended approaches with their risk and recovery implications. Documentation must not provide copy-paste commands for global or recursive weakening.

Windows guidance distinguishes four mechanisms:

1. If an ordinary SmartScreen/reputation warning offers an explicit continue option, explain that option only after source and SHA-256 verification.
2. If Defender reports a suspected false positive, explain Protection History > Actions > Allow only when offered and only after verification; include a false-positive reporting route.
3. If Smart App Control blocks the installer, state that there is no per-app exception. Recommend not disabling a system-wide protection only for this app; if the user independently chooses to change it, identify the Windows Security settings path and risks without automating the change.
4. If enterprise App Control policy blocks execution, stop at the administrator boundary and tell the user to contact their administrator.

Because Smart App Control may block the installer before it starts, this guidance must exist outside the executable on the GitHub page and in downloadable documentation.

## Plaintext credential and privacy contract

ADR-0046 remains active. Before the first saved password or before enabling Automatic Unlock, the Management Window presents a blocking acknowledgement that the password is stored locally in plaintext without Keychain, DPAPI, or Credential Manager protection. Without acknowledgement, the application does not persist the password or enable the behavior. An acknowledgement records awareness only and must never be described as Credential-at-Rest Protection.

README and every Release description repeat the plaintext warning. Diagnostics and Maintenance always exposes the exact data path, an open-directory action, and a clear-credentials action. The password must never enter Last Result, logs, status output, notifications, crash material, copied diagnostics, SBOMs, Release Provenance, screenshots, or release evidence.

The first Stable Release makes no active network request and contains no telemetry, advertising, crash upload, update request, or background timer. User-selected GitHub/help actions may ask the operating system to open a browser. `PRIVACY.md` states precisely that the current version does not initiate network traffic; it does not promise that all future versions remain offline.

The Application layer reserves an `UpdateAvailabilityProvider`-equivalent boundary with a production implementation that reports “not enabled”. It contains no endpoint, request code, timer, hidden traffic, or inactive “检查更新” button. A future decision may add stable GitHub Release detection; even then, the allowed outcome is notification plus opening the release page, never background download or installer execution.

## Localization contract

The first Stable Release has a complete Simplified Chinese UI only. Localization infrastructure is real in the first release:

- macOS user-visible strings use a String Catalog (`.xcstrings`);
- Windows WinUI strings use `.resw` and `x:Uid` where applicable;
- Inno Setup uses a separate installer language resource;
- CLI, warnings, uninstall text, DMG guidance, and dialogs respect the same resource boundary;
- Shared Application Backend and Domain return stable codes plus structured parameters, not Chinese sentences.

Missing resources fall back to Simplified Chinese. Do not ship a partially translated English UI. README provides complete Chinese documentation with a short English overview; Release Notes provide complete Chinese content plus an English summary, system requirements, unsigned status, and plaintext-password warning. Future languages must be addable by supplying resources rather than rewriting product logic.

## Public repository contract

The future `vault-auto-unlock` repository is public and hosts its own Releases. This implementation phase prepares local source only: it does not initialize or publish a remote repository, push history, upload an asset, create a tag, or publish `v1.0.0`.

Before first push, a clean-source audit must exclude at minimum the current `settings.ini`, Last Result/state files, credentials, tokens, signing material, IDE/build caches, generated executables, personal paths, and personal `.scratch/**/evidence` artifacts. The current sensitive Settings File must never be read to prepare the repository. Tracked fixtures must be synthetic and clearly named.

Repository policy files include:

- MIT `LICENSE` with `Copyright (c) 2026 Vault Auto Unlock contributors` and no personal author/company claim;
- `PRIVACY.md`, `SECURITY.md`, `CONTRIBUTING.md`, third-party notices, and issue/PR templates;
- defect and feature-request templates that begin at `needs-triage`;
- explicit prohibition on public uploads of passwords, `settings.ini`, tokens, or unredacted diagnostics;
- GitHub Private vulnerability reporting for security reports, with no personal email, bounty, response-time, CLA, or DCO promise.

Issues and Pull Requests are enabled. Contributions are offered under MIT. The project does not promise free support, a response time, acceptance of a feature, or a merge.

Repository security configuration enables Secret scanning, Push protection, Dependabot alerts and weekly NuGet/Actions updates, and CodeQL for supported C/C++ and Swift surfaces. Partial CodeQL language coverage must be named as partial. Every third-party Action is pinned to a full commit SHA with a version comment. Workflow permissions default to read-only and only the release job receives the minimum `contents`/attestation permissions; no personal token, signing key, or long-lived release secret enters an official build.

The full Release Trust Gate is evaluated as one coverage map:

| Boundary | Required controls |
| --- | --- |
| Before official Draft creation | Public repository owner is explicitly chosen and recorded as `owner/vault-auto-unlock`; clean tracked-source audit; locked dependency inputs; full-SHA-pinned Actions; read-only default and minimum job permissions; same-commit builds; exact five-asset allowlist; SHA-256, two SPDX documents, and five asset attestations; unsigned-distribution disclosure outside each executable. |
| Before Stable Publish | Every Draft prerequisite remains valid; exact-Draft and real-host evidence is committed; Secret scanning and Push protection are enabled; Dependabot alerts and weekly NuGet/Actions updates are enabled; available C/C++ and Swift CodeQL coverage is enabled and its partial scope disclosed; Private Vulnerability Reporting and immutable releases are enabled; every required matrix row is `Pass`. |

These controls may share a matrix row, but every control needs public-safe
evidence and none is implied by a broader successful build.

## Official build and publication flow

GitHub Actions is the only official build origin. A release workflow:

1. validates `release/release.json`, generated projections, clean source, tag, and Publish Date invariants;
2. builds/tests macOS arm64 and Windows x64 from the same commit and metadata on the corresponding GitHub-hosted runners;
3. produces the two Platform Release Artifacts with deterministic manifests and no local-user state;
4. generates platform SPDX SBOMs and `SHA256SUMS.txt`;
5. creates GitHub artifact attestations/Release Provenance for all five official assets, including the externally hashed checksum manifest;
6. creates or updates a GitHub Draft Release only after both build jobs succeed;
7. leaves each unexecuted runtime check `Pending` until exact draft assets are downloaded and accepted on the required real systems, while preserving any already observed failure as `Fail`;
8. publishes one non-prerelease Stable Release only after every required matrix item is `Pass` and separate explicit human authorization is recorded;
9. applies/enforces immutable release behavior after publication.

Internal candidate builds may exist as workflow artifacts or a Draft Release. They are not public GitHub prereleases and must not be described as release candidates. Local builds remain valid for development but cannot replace, patch, or supplement official assets.

## Release Verification Matrix

The release matrix is a versioned document tied to exact artifact hashes, tag,
artifact source commit, its later descendant verification checkout, Release
Metadata, hosts, and Pass Evidence Record paths. The following are mandatory
`Pass` gates:

### Shared and CI

- both clean Release builds consume the same manifest, commit, Semantic Version, and Publish Date;
- unit/contract/integration tests and locked dependency restore pass;
- staged payload and package allowlists contain required files and exclude credentials, local paths, caches, and stale files;
- asset names, embedded versions, architecture, SHA-256 file, SPDX SBOMs, and Release Provenance agree;
- the full Release Trust Gate coverage map, including unsigned disclosure and repository security checks, passes within its declared coverage;
- installation/upgrade preserves only intended user data, and downgrade protection/settings-format guards pass;
- no official artifact is substituted from a local build.
- macOS pre-15 and Windows pre-19045 deterministic Unsupported Platform Gate
  checks pass on the exact official source; neither result is a claim that
  those below-floor systems are compatible.

### macOS 26 Tahoe arm64

Using the exact draft DMG: download, checksum/provenance verification, mount, drag installation, unsigned first-open guidance, new Accessibility authorization, real locked/unlocked 1Password behavior, Login Unlock, Resident Startup/Resident Mode, manual upgrade with data retention, product-identity migration, and both Uninstall Data Choice branches must pass. The Pass Evidence Record names the exact observed stable 1Password version/build as an acceptance sample, not a compatibility guarantee for every 1Password version. TCC removal remains a verified user-guidance step, not an automated capability claim.

### Windows 11 25H2 x64 build 26200 or later

Using the exact draft Setup: download, checksum/provenance verification, current-user install without elevation, shortcuts/default options, normal launch, real locked/unlocked 1Password behavior, Login Unlock, Resident Startup/Resident Mode, second-instance redirection, manual upgrade with data retention, explicit Legacy Portable Settings Import, downgrade rejection, and both Uninstall Data Choice branches must pass. The Pass Evidence Record names the exact observed stable 1Password version/build as an acceptance sample, not a compatibility guarantee for every 1Password version. Unsigned warning/block guidance is verified without programmatic security-policy modification.

All systems at or above the Deployment Floor other than the exact named Validated Baselines remain explicitly `Untested`; they are not required runtime environments and do not block publication, but they receive the Compatibility Advisory. Versions below the Deployment Floors need deterministic Unsupported Platform Gate tests but no product compatibility testing.

The latest checked-in Windows Resident lifecycle evidence is currently `Fail`: the secondary `AppInstance` did not finish activation redirection. That exact failure blocks Windows acceptance and therefore blocks the Atomic Stable Release until a new exact-artifact run passes; any corresponding GitHub Release can only remain Draft. When the active row later becomes `Pass`, it must reference the new Pass Evidence Record and retain the old failure through a histo