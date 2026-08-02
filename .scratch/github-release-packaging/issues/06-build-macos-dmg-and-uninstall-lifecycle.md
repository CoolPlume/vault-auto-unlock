# Build the macOS DMG and application-owned uninstall preparation

Status: ready-for-human

Blocked by: 01, 02, 03, 04

Spec: [../spec.md](../spec.md)

## Work

- Produce an arm64-only Release application with macOS 15 deployment settings, availability-safe code, ad-hoc signing, Hardened Runtime, and no Developer ID/notarization/staple claim.
- Build a read-only compressed unsigned DMG containing `Vault Auto Unlock.app`, an Applications alias, drag guidance, and Simplified Chinese first-open instructions. Exclude PKG, executable script, security-setting helper, bare app asset, and bypass utility.
- Keep the app Settings File under `~/Library/Application Support/VaultAutoUnlock/` so explicit app replacement upgrades preserve data. Document and enforce newer-format preservation rather than supporting in-place downgrade.
- Implement “准备卸载” in Diagnostics and Maintenance. It disables/removes Login Unlock and Resident Startup registration, stops Resident Mode, applies the shared Uninstall Data Choice, exits, opens `/Applications`, and guides the user to Trash the app.
- Open/link the Accessibility settings page and explain manual old/new entry removal; never claim the app can delete TCC authorization.
- Test product-identity migration only with synthetic controlled data: copy non-sensitive preferences, clear any password and startup state, and require a fresh plaintext-risk acknowledgement before saving a new password.
- Generate the ordered unsigned first-open guide, including checksum-first exact-DMG quarantine removal and brief non-executable warnings for global/recursive alternatives.

## Acceptance

- Source/package audits confirm `arm64`, macOS 15 floor, new bundle identity, ad-hoc Hardened Runtime signature, absence of Developer ID/notarization/staple, and the exact DMG allowlist.
- DMG generation is deterministic for fixed inputs and rejects a wrong architecture, unexpected executable/script, stale product identity, or metadata drift.
- Uninstall-preparation tests prove bounded shutdown ordering, exact startup/data targets, both data choices, no broad deletion, and truthful TCC guidance.
- The retain branch still clears saved Login Unlock/Resident Startup flags and application-owned startup registration before retaining allowed data.
- Upgrade/settings-format tests prove bundle replacement cannot overwrite data and an older reader preserves a newer Settings File.
- These checks are `Source`/automated evidence only; macOS installation/runtime acceptance remains issue 10.
- Each package/uninstall gate names `tag/CI`, `exact Draft artifact`, or `real host` as its evidence target; local package/build checks remain `Source`.

## Comments

- The DMG is an installation surface, not an installer process; the application owns runtime floor enforcement and uninstall preparation.
- 2026-08-02 source audit: the arm64 DMG builder, exact-content audit, ad-hoc/Hardened Runtime checks, unsigned first-open guide, external-data upgrade model, and application-owned uninstall preparation are implemented. Local macOS frontend and release-trust fixture contracts pass.
- No official same-commit Draft DMG, hash, attestation, or macOS 26 lifecycle evidence exists. This ticket is `ready-for-human`; issue 10 remains `Pending` and local package/build evidence cannot satisfy it.
- 2026-08-02 documentation-only contract update: macOS migration and uninstall preparation now explicitly cover non-sensitive copy-only behavior, password/startup clearing, fresh acknowledgement, and evidence-target boundaries. No status or runtime evidence changed.
