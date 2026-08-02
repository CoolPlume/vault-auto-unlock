# macOS Release Build

`release/release.json` is the only editable source for the macOS release
identity and versions. The 1.0.0 release is `Vault Auto Unlock`, bundle ID
`com.ziruo.vaultautounlock`, arm64-only, and has a macOS 15 deployment floor.
`publishDate` is the Shanghai date on which the stable GitHub Release is
actually published. Do not publish assets built for a different date.

GitHub Actions on the macOS 26 arm64 runner is the only official binary source.
The local command below is for development and source-level verification; its
output must never be represented as an official GitHub Release asset.

## Build and Package

The packager builds the Xcode Release target, re-signs the final bundle with an
ad-hoc Hardened Runtime signature, audits it, and creates the exact compressed
read-only DMG. It does not use a Developer ID identity, notarize the app, staple
a ticket, or change any macOS security setting.

```sh
python3 scripts/release_metadata.py --json
bash packaging/macos/build_dmg.sh \
  --expected-publish-date 20260801 \
  --output-dir /tmp/vault-auto-unlock-macos-release
```

The generated package name is derived from the metadata, for example
`VaultAutoUnlock-macOS-arm64-20260801-v1.0.0.dmg`. The output directory contains
the package and a trust-audit JSON record. Use a separate temporary directory
or build cache, never the installed app or real application-data directory.

To package a previously built Release bundle without running Xcode again:

```sh
bash packaging/macos/build_dmg.sh \
  --app "/path/to/Vault Auto Unlock.app" \
  --expected-publish-date 20260801 \
  --output-dir /tmp/vault-auto-unlock-macos-release
```

The packager rejects metadata drift, a non-arm64 executable, a deployment floor
other than macOS 15, version or bundle-identity drift, non-ad-hoc/non-Hardened
Runtime signing, and an unexpected DMG top-level entry. The final image contains
only `Vault Auto Unlock.app`, the `/Applications` alias, and the Simplified
Chinese first-open guide. It has no PKG, bare executable, executable script,
security-setting helper, or bypass utility.

## Local Checks

Run the source contracts before relying on a macOS runner:

```sh
bash tests/macos_swiftui_frontend_contract_tests.sh
bash tests/macos_release_trust_tests.sh
```

The trust test needs a full Xcode/macOS SDK to compile an arm64 fixture. It
skips on non-macOS hosts. A Command Line Tools-only selected developer directory
is insufficient for the production Xcode Release build.

## First Open and Acceptance

The DMG guide and the public README give the supported unsigned first-open
sequence: verify SHA-256, drag to `/Applications`, attempt to open once, then
use **System Settings > Privacy & Security > Open Anyway**. Only after
verifying the exact downloaded DMG may a user choose the narrowly scoped
quarantine-removal route described there. Do not alter an installed app's
quarantine, recursively clear quarantine, disable Gatekeeper, or use a bypass
tool.

The macOS 26 Tahoe arm64 lifecycle remains a human acceptance gate against the
exact downloaded Draft DMG. It must cover installation, first-open disclosure,
Accessibility authorization, unlock/startup behavior, replacement upgrade, and
both application-owned uninstall data choices. macOS 15 is explicitly
untested compatibility-advisory territory, not release acceptance evidence.
