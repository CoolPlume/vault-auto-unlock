# Vault Auto Unlock

This context covers configuring, operating, packaging, and releasing Vault Auto Unlock, an independent third-party tool for automatically unlocking the local 1Password desktop application.

## Language

**Management Window**:
The interactive surface used to configure credentials and startup behavior, inspect status, and manually invoke supported operations.
_Avoid_: Frontend, control panel

**Navigation Sidebar**:
The persistent wayfinding surface of the Management Window. It can appear Expanded with destination names or Compact as an icon rail, but it is never fully hidden.
_Avoid_: Navigation menu, hamburger menu, hidden sidebar

**Sidebar Presentation Preference**:
The saved Expanded or Compact form of the Navigation Sidebar together with its last user-selected Expanded width. A constrained window may temporarily use Compact without replacing either preference.
_Avoid_: Window width, hidden-sidebar setting

**Close Choice**:
The choice presented when the Management Window is closed: exit the application or continue in Resident Mode.
_Avoid_: Close action, minimize setting

**Close Preference**:
The saved default for future Close Choices: ask every time, exit the application, or continue in Resident Mode. It remains visible and changeable from the Management Window.
_Avoid_: Default close action, remember checkbox

**Direct Quit**:
An explicit request to terminate the application, such as the macOS Quit command or the menu-bar status menu's Quit item, that bypasses the Close Preference and Close Choice. Unsaved Management Window changes must still be resolved before termination.
_Avoid_: Close window, Close Choice

**Resident Mode**:
The state in which the Management Window is closed while the application remains available from the platform's persistent status surface, such as the Windows notification area or macOS menu bar.
_Avoid_: Background mode, hidden window

**Resident Surface**:
The platform-owned persistent entry surface that exposes Resident Mode commands independently of the Management Window's lifetime, such as the Windows notification area or macOS menu bar.
_Avoid_: Tray, menu bar, background UI

**Automatic Unlock**:
An unattended attempt to unlock the local 1Password application after the user signs in to the computer.
_Avoid_: Auto login, background login

**Login Unlock**:
The independent startup behavior that performs one Automatic Unlock after operating-system sign-in and then exits unless Resident Startup is also enabled. It can be enabled only while a password is saved.
_Avoid_: Autostart, startup

**Resident Startup**:
The independent startup behavior that enters Resident Mode after operating-system sign-in without implying an Automatic Unlock.
_Avoid_: Autostart, startup

**Startup Drift**:
A mismatch between the startup behavior required by saved Login Unlock or Resident Startup settings and the operating system's actual registration or authorization state.
_Avoid_: Startup error, disabled startup

**Settings File**:
The local plaintext record that holds the password and all saved preferences used by the Management Window and Automatic Unlock.
_Avoid_: Credential file, password database, preferences file

**Settings Draft**:
The editable, unsaved copy of functional settings pending Save and Apply. It excludes window geometry and the Sidebar Presentation Preference.
_Avoid_: Draft, functional Draft

**First Configuration**:
A derived Management Window state that guides the user to satisfy the conditions for first usable readiness. It is not persisted onboarding progress, a first-run flag, or a wizard.
_Avoid_: Onboarding, first-run wizard, first-run flag

**Legacy Password File**:
The former macOS password record that may seed a missing Settings File once but is never authoritative after migration.
_Avoid_: Settings backup, fallback password

**Settings Bootstrap**:
The one-time creation of a missing macOS Settings File from the first valid legacy source. Once created, the Settings File is authoritative and bootstrap sources are never consulted again.
_Avoid_: Settings fallback, ongoing synchronization

**Last Result**:
The most recent reportable outcome produced by a management, launch, startup, detection, or Automatic Unlock operation. It never contains the saved password, continuous logs, temporary presentation state, or native diagnostics.
_Avoid_: Log entry, current state, diagnostic record

**Background Result Notification**:
User-facing feedback for an operation completed without a visible Management Window. Login Unlock success remains silent, while failures and user-initiated Resident Mode operations may notify.
_Avoid_: Last Result, status log

**Current State**:
The latest successful live assessment of 1Password as Not Running, Locked, Unlocked, Unsupported, or Indeterminate. Ambiguity is a reason for Indeterminate; no assessment and a failed assessment are operation conditions, not Current State values.
_Avoid_: Last result, probe output, Ambiguous state, Failed state, Not Observed state

**Manual Unlock Test**:
A user-initiated automatic-unlock attempt that reports its outcome without changing startup behavior.
_Avoid_: Test mode, probe

**Manual Open**:
A user-originated activation that opens the Management Window without performing an Automatic Unlock.
_Avoid_: Default launch, startup

**Permission Guidance**:
The Management Window experience for resolving missing macOS Accessibility authorization, expressed as either First Authorization Guidance or Permission Recovery.
_Avoid_: Permission popup, startup error

**Accessibility Authorization History**:
The fact that valid macOS Accessibility authorization has been observed at least once. It distinguishes first authorization from later recovery.
_Avoid_: First-run flag, authorization-button state

**First Authorization Guidance**:
The form of Permission Guidance used when no Accessibility Authorization History exists.
_Avoid_: First run, Permission Recovery

**Permission Recovery**:
The form of Permission Guidance used when Accessibility Authorization History exists but current authorization is missing.
_Avoid_: First Authorization Guidance, automatic permission reset

**1Password Window Request**:
The single bounded request an Automatic Unlock may make to start or expose the trusted 1Password application when no supported lock window is available.
_Avoid_: Relaunch loop, forced activation

**Trusted 1Password Application**:
An official stable 1Password desktop application whose bundle identifier and code-signing identity match the supported vendor requirement. Only its processes are eligible for Automatic Unlock.
_Avoid_: Named 1Password process, look-alike application

**Supported Lock Window**:
The uniquely identifiable main lock window of a Trusted 1Password Application whose password field and submission action belong to the vault-unlock flow.
_Avoid_: Secure field, sign-in window

**Temporarily Unavailable Lock Target**:
A unique Supported Lock Window whose single password field is temporarily disabled while 1Password is completing its own unlock transition. Automatic Unlock may request one narrowly validated recovery action after repeated observations, but it does not treat the field as unsupported or submit a password while it is disabled.
_Avoid_: Unsupported field, loading window

**Unlock Attempt Cleanup**:
The platform cleanup performed when any acquired Automatic Unlock attempt finishes, whether it succeeds, fails, times out, or is cancelled. On macOS this includes returning focus after a 1Password Window Request.
_Avoid_: Success cleanup, focus workaround

**Functional Parity**:
The product contract that Windows and macOS provide the same Management Window capabilities, Automatic Unlock behaviors, and Resident Mode outcomes while following each platform's native interaction conventions.
_Avoid_: Pixel parity, identical UI

**Deployment Floor**:
The oldest operating-system release on which a Platform Release Artifact permits the application to run. The Unsupported Platform Gate rejects older releases; versions at or above the floor can still remain outside the Validated Baseline.
_Avoid_: Validation baseline, warning version

**Validated macOS Baseline**:
The exact macOS release on which full product acceptance is required. Any other release at or above the Deployment Floor may run after a Compatibility Advisory but remains explicitly untested.
_Avoid_: Deployment Floor, warning version

**Shared Application Backend**:
The in-process, platform-neutral C++ boundary shared by Windows and macOS that owns product rules, use-case orchestration, management state, and contracts for platform capabilities.
_Avoid_: Backend service, daemon, server

**Native Platform Frontend**:
The operating-system-specific user interface that renders Shared Application Backend state and forwards user intent while following that platform's native conventions.
_Avoid_: Cross-platform UI, frontend service

**Frontend Bridge**:
The narrow in-process translation boundary between a Native Platform Frontend and the Shared Application Backend; it forwards typed intents and renderable state without owning product rules or retaining credential material.
_Avoid_: UI business logic, backend service, credential cache

**Platform Release Artifact**:
The official installable Windows Setup executable or macOS disk image containing that platform's Native Platform Frontend, Shared Application Backend, and required resources. A portable directory, bare executable, or bare application bundle is not a Platform Release Artifact.
_Avoid_: Frontend binary, backend binary, build output, portable payload

**Release Metadata**:
The single version-controlled record in `release/release.json` that supplies product identity, Semantic Version, the candidate Publish Date intended to equal the actual Stable publication date, and Build Sequence to every build, package, and release surface. A stale candidate value is invalid for publication, not a historical claim that publication occurred.
_Avoid_: Project version, installer version, marketing version

**Semantic Version**:
The shared `x.y.z` product version used by both Platform Release Artifacts, their application metadata, the Git tag, and the Stable Release. Platform-specific numeric forms may add only the required trailing build component.
_Avoid_: macOS version, Windows version, package version

**Publish Date**:
The `YYYYMMDD` candidate date in `Asia/Shanghai` selected for an intended Atomic Stable Release. It becomes the actual publication date only when that Stable Release is published on the same date; a Draft that crosses the date must be abandoned, rebuilt, and revalidated rather than silently retargeted.
_Avoid_: Build date, draft date, planned release date

**Build Sequence**:
The zero-based internal ordinal for multiple candidate builds of one Publish Date. The first candidate is `0`, the first same-day rebuild is `1`, and each increment changes platform build metadata and invalidates earlier acceptance evidence without changing the Semantic Version or public version text.
_Avoid_: Patch version, Publish Date, release number

**Atomic Stable Release**:
One immutable, non-prerelease GitHub Release that publishes both Platform Release Artifacts from the same commit, Git tag, Semantic Version, and Publish Date only after every required release check is Pass.
_Avoid_: Platform release, release candidate, rolling release

**Official Draft**:
The unpublished, non-prerelease GitHub Draft that contains one candidate's five official assets and is bound to one Release Metadata record, canonical tag, source commit, workflow run, hashes, and provenance. It is not a Stable Release and may be retired only through a Draft Abandonment Record.
_Avoid_: Release Candidate, preview release, local build

**Verification Commit**:
The later clean, pushed descendant commit that contains the redacted Release Verification Matrix and Pass Evidence Records for an Official Draft. It records acceptance evidence but never becomes the artifact source or canonical release target.
_Avoid_: Build commit, release tag, artifact commit

**Repository Identity**:
The human-selected public `owner/vault-auto-unlock` slug required before Official Draft creation and used to bind workflow runs, Drafts, Release Provenance, and attestations.
_Avoid_: Repository name, local checkout, project path

**Local Git Repository**:
The development repository that records the tracked project source, tests, documentation, and release configuration as Git commits. It may exist without a remote and is not itself an official release source.
_Avoid_: Public repository, Official Draft, release checkout

**Clean Git Checkout**:
A checkout of one Git commit whose tracked inputs are free of untracked runtime data, generated outputs, machine-local state, credentials, and local evidence. It is the source boundary required for official audits and builds; a Local Git Repository becomes an official source only through the separately defined public repository and release process.
_Avoid_: Working directory, local build, temporary copy

**Draft Creation Authorization**:
The explicit human approval for public repository initialization, security configuration, canonical tag push, and Official Draft creation. It does not authorize Stable Publish.
_Avoid_: Release approval, Stable Publish Authorization

**Stable Publish Authorization**:
The separate explicit human approval requested only after every required gate is Pass, the exact Draft evidence is committed, and Release Metadata matches the actual Asia/Shanghai publication date.
_Avoid_: Draft approval, build approval

**Draft Abandonment Record**:
The public-safe, redacted audit record made before an explicitly authorized unpublished Draft Release and its canonical tag are retired. It preserves the Draft identity, exact assets, reason, narrow authorization, observed outcome, any authorized tag-text reuse, and clean-rebuild reset without becoming an authorization or replacement release gate.
_Avoid_: Draft rewrite, Release Notes, Release Verification Matrix

**Pass Evidence Record**:
The public-safe, committed record for one passed release gate. It binds the exact Gate ID and target-specific observation to the official Draft, artifact source commit, workflow run, and exact asset hashes; its verification commit is derived from the Git commit containing the record rather than self-declared inside it, and it never replaces historical failure evidence.
_Avoid_: Source evidence, historical evidence, test log, Release Verification Matrix

**Evidence Target**:
The official surface a release gate must directly observe before it can become Pass: the canonical tag and CI run, an exact Draft artifact, or a named real-platform host using that artifact. Local or differently targeted evidence remains Source even when it succeeds.
_Avoid_: Test type, evidence status, host

**Release Provenance**:
The GitHub Actions attestation that connects an official release asset to its exact repository, workflow, commit, and Release Metadata. It applies to both Platform Release Artifacts, both SPDX documents, and the checksum manifest, and establishes build origin rather than publisher identity or operating-system reputation.
_Avoid_: Code signature, notarization, trusted publisher

**Release Trust Gate**:
The evidence-based check that requires locked build inputs, least-privilege workflows, GitHub Actions Release Provenance, SHA-256 integrity metadata, platform SPDX software bills of materials, explicit unsigned-distribution disclosure, required repository security controls, and the release verification matrix before an Atomic Stable Release. It does not establish a verified publisher, Apple notarization, Microsoft reputation, or a promise that security software will allow the artifact.
_Avoid_: Code-signing gate, antivirus guarantee, virus-proof build, trust by filename

**Platform Capability**:
An operating-system service that the Shared Application Backend may request, such as inspecting the trusted 1Password target, registering startup, or publishing a notification; its availability and native semantics vary by platform.
_Avoid_: Backend feature, UI action, OS shortcut

**Platform Capability Adapter**:
The platform-owned boundary that supplies a Platform Capability to the Shared Application Backend without changing shared product rules.
_Avoid_: Frontend service, common backend logic

**Validated Windows Baseline**:
The exact Windows release and minimum build on which full product acceptance is required. Any other release at or above the Deployment Floor may run after a Compatibility Advisory but remains explicitly untested.
_Avoid_: Deployment Floor, warning version

**Compatibility Advisory**:
A non-blocking notice that the running platform is at or above its Deployment Floor but is not the exact Validated Baseline and has not been compatibility-tested. It does not change available workflows or operation outcomes.
_Avoid_: Unsupported Platform, version error

**Unsupported Platform Gate**:
The installer or application boundary that refuses execution below a platform's Deployment Floor and explains the required minimum without attempting product operations.
_Avoid_: Compatibility Advisory, validation failure

**Legacy Portable Settings Import**:
A user-initiated, one-time Windows import that validates a specifically selected former portable `settings.ini` before copying supported settings into a new installed Settings File. Copying a password requires prior plaintext-risk acknowledgement, startup behaviors remain disabled, and the import never scans for, deletes, or keeps synchronizing the source.
_Avoid_: Settings Bootstrap, automatic migration, settings synchronization

**Uninstall Data Choice**:
The explicit uninstall decision that defaults to removing the Settings File, saved password, Last Result, and authorization history while allowing the user to retain those known data records. Startup registrations and saved startup behavior flags are removed in both branches, and the choice never authorizes recursive deletion of unknown files.
_Avoid_: Reset settings, uninstall mode, cleanup all

**Update Availability Provider**:
The disabled-by-default Application-layer boundary reserved for a future stable-release availability check. It exposes structured update information without making the Domain depend on GitHub and does not download or execute an update.
_Avoid_: Auto updater, background installer, GitHub client

**Localization Resource Boundary**:
The platform resource layer that turns stable result codes and structured parameters into user-visible language. Shared product logic does not construct localized sentences.
_Avoid_: Translation helper, localized Domain

**Credential-at-Rest Protection**:
Protection that prevents the saved password from being read directly from persistent storage. It is separate from runtime safeguards that verify the 1Password process and unlock target before submitting the password.
_Avoid_: Security, secure storage
