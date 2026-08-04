#!/bin/bash
# Small integration contract for the macOS release audit. It exercises the
# ARM64 ad-hoc + Hardened Runtime path and proves public-distribution trust is
# intentionally absent from this release candidate.

set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd -P)
AUDIT="$ROOT/scripts/audit_macos_release.sh"
PACKAGER="$ROOT/packaging/macos/build_dmg.sh"
METADATA="$ROOT/release/release.json"
METADATA_TOOL="$ROOT/scripts/release_metadata.py"
[[ -x "$AUDIT" ]] || { echo "audit script is not executable: $AUDIT" >&2; exit 1; }
[[ -x "$PACKAGER" ]] || { echo "packager is not executable: $PACKAGER" >&2; exit 1; }
bash -n "$AUDIT"
grep -q 'spctl --status' "$AUDIT"
grep -q 'assessments enabled' "$AUDIT"

if [[ "$(uname -s)" != 'Darwin' ]]; then
    echo 'macOS release trust integration test skipped on non-macOS host.'
    exit 0
fi

metadata_json=$(python3 "$METADATA_TOOL" --metadata "$METADATA" --json)
semantic_version=$(jq -er '.semanticVersion' <<<"$metadata_json")
mac_build_version=$(jq -er '.macBuildVersion' <<<"$metadata_json")

tmp_root=$(mktemp -d)
trap 'rm -rf "$tmp_root"' EXIT

translated_tools="$tmp_root/translated-tools"
mkdir -p "$translated_tools"
cat >"$translated_tools/uname" <<'EOF'
#!/bin/bash
case "${1:-}" in
    -s) printf 'Darwin\n' ;;
    -m) printf 'x86_64\n' ;;
    *) exit 64 ;;
esac
EOF
chmod +x "$translated_tools/uname"
PATH="$translated_tools:$PATH" "$PACKAGER" --verify-runner-only

app="$tmp_root/Fixture.app"
app="$tmp_root/Vault Auto Unlock.app"
mkdir -p "$app/Contents/MacOS"
fixture_source="$ROOT/tests/fixtures/macos_release_fixture.c"
clang -arch arm64 -mmacosx-version-min=15.0 "$fixture_source" \
    -o "$app/Contents/MacOS/VaultAutoUnlock"
[[ "$(lipo -archs "$app/Contents/MacOS/VaultAutoUnlock")" == 'arm64' ]] || {
    echo 'release audit fixture is not ARM64-only' >&2
    exit 1
}
plutil -create xml1 "$app/Contents/Info.plist"
plutil -insert CFBundleDevelopmentRegion -string zh-Hans "$app/Contents/Info.plist"
plutil -insert CFBundleDisplayName -string 'Vault Auto Unlock' "$app/Contents/Info.plist"
plutil -insert CFBundleName -string VaultAutoUnlock "$app/Contents/Info.plist"
plutil -insert CFBundleIdentifier -string com.ziruo.vaultautounlock \
    "$app/Contents/Info.plist"
plutil -insert CFBundleExecutable -string VaultAutoUnlock "$app/Contents/Info.plist"
plutil -insert CFBundlePackageType -string APPL "$app/Contents/Info.plist"
plutil -insert CFBundleShortVersionString -string "$semantic_version" "$app/Contents/Info.plist"
plutil -insert CFBundleVersion -string "$mac_build_version" "$app/Contents/Info.plist"
plutil -insert LSMinimumSystemVersion -string 15.0 "$app/Contents/Info.plist"
codesign --force --options runtime --sign - "$app" >/dev/null

evidence="$tmp_root/local.json"
"$AUDIT" --app "$app" --mode local --evidence "$evidence"
jq -e --arg semantic_version "$semantic_version" --arg mac_build_version "$mac_build_version" '
       .platform == "macOS" and .mode == "local" and
       .signature == "ad-hoc" and .hardenedRuntime == true and
       .notarized == false and .bundleId == "com.ziruo.vaultautounlock" and
       .executable == "VaultAutoUnlock" and .architectures == ["arm64"] and
       .minimumSystemVersion == "15.0" and .semanticVersion == $semantic_version and
       .buildVersion == $mac_build_version and (.files | length > 0)' \
    "$evidence" >/dev/null
"$AUDIT" --app "$app" --mode local --expected-manifest "$evidence" \
    --evidence "$tmp_root/manifest-verified.json" >/dev/null

jq '(.files[0].sha256) = "0000000000000000000000000000000000000000000000000000000000000000"' \
    "$evidence" >"$tmp_root/tampered-manifest.json"
if "$AUDIT" --app "$app" --mode local \
    --expected-manifest "$tmp_root/tampered-manifest.json" \
    --evidence "$tmp_root/tampered.json" >"$tmp_root/tampered.out" 2>&1; then
    echo 'manifest audit unexpectedly accepted a wrong hash' >&2
    exit 1
fi
grep -q 'manifest does not match' "$tmp_root/tampered.out"

if "$AUDIT" --app "$app" --mode distribution --evidence "$tmp_root/distribution.json" \
    >"$tmp_root/distribution.out" 2>&1; then
    echo 'distribution mode unexpectedly accepted an ad-hoc fixture' >&2
    exit 1
fi
grep -Eq 'Developer ID|notarytool|notary' "$tmp_root/distribution.out"

non_runtime="$tmp_root/non-runtime/Vault Auto Unlock.app"
mkdir -p "$(dirname "$non_runtime")"
cp -R "$app" "$non_runtime"
codesign --force --sign - "$non_runtime" >/dev/null
if "$AUDIT" --app "$non_runtime" --mode local \
    --evidence "$tmp_root/non-runtime.json" >"$tmp_root/non-runtime.out" 2>&1; then
    echo 'local release audit unexpectedly accepted Hardened Runtime disabled' >&2
    exit 1
fi
grep -q 'Hardened Runtime' "$tmp_root/non-runtime.out"

echo 'macOS release trust audit tests passed.'
