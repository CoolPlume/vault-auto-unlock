# Implement plaintext-risk, privacy, and lifecycle data contracts

Status: ready-for-human

Blocked by: 01, 03

Spec: [../spec.md](../spec.md)

## Work

- Before the first saved password or enabling Automatic Unlock, require a blocking acknowledgement that the password is stored in the local Settings File as plaintext without Keychain, DPAPI, or Credential Manager protection.
- Refuse the persistence/enable action when acknowledgement is absent. Store only the acknowledgement fact and never describe it as Credential-at-Rest Protection.
- Keep macOS legacy migration copy-only for non-sensitive preferences: clear any migrated password and Login Unlock/Resident Startup state, and require a fresh plaintext-risk acknowledgement before a new password can be saved or Automatic Unlock enabled.
- Add Diagnostics and Maintenance actions for showing the exact data path, opening its directory, and clearing the saved credential. Keep the password out of Last Result, logs, notifications, copied diagnostics, screenshots/evidence fixtures, SBOM input, and release metadata.
- Add a Settings File format version. An older app that observes a newer format preserves it read-only and refuses to overwrite it; downgrade remains an explicit uninstall-and-remove-data workflow with no automatic plaintext backup.
- Define one manifest-driven Uninstall Data Choice model used by platform adapters: default removal of Settings File/password, Last Result, and authorization-history marker, or explicit retention. Both remove and retain branches clear Login Unlock/Resident Startup flags before data retention. Reject recursive removal of unknown content.
- Keep `1.0.0` free of telemetry, analytics, crash upload, advertising, active update requests, and background network timers; browser opening remains user initiated.

## Acceptance

- Tests prove no password is saved and Login Unlock cannot be enabled before acknowledgement; acknowledgement does not change storage protection or permission claims.
- Secret-sentinel tests exercise Last Result, diagnostics, errors, notifications, uninstall manifests, and generated release metadata without leaking the sentinel.
- Newer-format Settings Files are byte-preserved and not rewritten by an older format reader.
- Uninstall manifests enumerate exact known targets, handle remove/retain deterministically, and refuse broad or unknown-directory deletion.
- Migration and uninstall tests prove non-sensitive macOS copy-only behavior, fresh acknowledgement before new credential persistence, and startup-flag cleanup even when data is retained.
- Each data/lifecycle gate names `tag/CI`, `exact Draft artifact`, or `real host` as its evidence target; local contract tests remain `Source`.
- Network-surface audit records the current offline behavior as `Source`, not as a future permanent promise.

## Comments

- ADR-0046 remains accepted; this issue makes its user acknowledgement and release disclosures enforceable.
- 2026-08-02 source audit: the plaintext-risk acknowledgement gate, newer-format read-only guard, allowlisted Uninstall Data Choice support, disabled update provider, and password-redaction boundaries are implemented with local contract coverage. Legacy macOS migration now preserves non-sensitive preferences while clearing the password, disabling Login Unlock, and requiring a fresh acknowledgement.
- These facts remain `Source`. Exact installed data-retention/removal behavior and credential-sentinel evidence must be collected through the official build and issues 10/11; no real Settings File was read.
- 2026-08-02 documentation-only contract update: the issue now makes macOS non-sensitive migration, password/startup clearing, fresh acknowledgement, and startup cleanup in the retain branch explicit. No status or runtime evidence changed.
