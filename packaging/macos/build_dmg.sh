#!/bin/bash
# Build the official macOS release application and its unsigned DMG.
#
# The DMG is an installation surface, not an installer: it contains only the
# app, an Applications alias, and the first-open guide. The app itself is
# ad-hoc signed with Hardened Runtime because this project deliberately has no
# Developer ID Application identity or notarization credentials.

set -euo pipefail

ROOT=$(cd "$(dirname "$0")/../.." && pwd -P)
METADATA="$ROOT/release/release.json"
METADATA_TOOL="$ROOT/scripts/release_metadata.py"
AUDIT="$ROOT/scripts/audit_macos_release.sh"
GUIDE="$ROOT/packaging/macos/首次打开说明.txt"
OUTPUT_DIR="$ROOT/release/macos"
EXPECTED_PUBLISH_DATE=''
APP_INPUT=''
DERIVED_DATA=''
VERIFY_RUNNER_ONLY=0

usage() {
    cat <<'EOF'
Usage: build_dmg.sh [options]

Build a Release arm64 Vault Auto Unlock.app and an unsigned compressed DMG.

Options:
  --app PATH                 Package an existing Release .app; skip xcodebuild.
  --output-dir PATH          Directory for the DMG and audit evidence.
  --derived-data PATH        Xcode derived-data directory (build mode only).
  --expected-publish-date D  Require release.json publishDate to equal D.
  --verify-runner-only       Verify the macOS ARM64 runner and exit.
  --help                     Show this help.
EOF
}

die() {
    printf 'macOS DMG build failed: %s\n' "$*" >&2
    exit 1
}

while (($# > 0)); do
    case "$1" in
        --app)
            (($# >= 2)) || die '--app requires a path'
            APP_INPUT=$2
            shift 2
            ;;
        --output-dir)
            (($# >= 2)) || die '--output-dir requires a path'
            OUTPUT_DIR=$2
            shift 2
            ;;
        --derived-data)
            (($# >= 2)) || die '--derived-data requires a path'
            DERIVED_DATA=$2
            shift 2
            ;;
        --expected-publish-date)
            (($# >= 2)) || die '--expected-publish-date requires a date'
            EXPECTED_PUBLISH_DATE=$2
            shift 2
            ;;
        --verify-runner-only)
            VERIFY_RUNNER_ONLY=1
            shift
            ;;
        --help|-h)
            usage
            exit 0
            ;;
        *)
            die "unknown argument: $1"
            ;;
    esac
done

[[ "$(uname -s)" == 'Darwin' ]] || die 'the macOS package must be built on a macOS runner'
reported_architecture=$(uname -m)
# CodeQL's C/C++ tracer runs the build shell through Rosetta. Prove the host can
# execute ARM64 directly without letting the tracer select the process slice.
native_arm64_architecture=$(
    /usr/bin/env -u DYLD_INSERT_LIBRARIES \
        /usr/bin/arch -arm64 /usr/bin/uname -m 2>/dev/null || true
)
[[ "$native_arm64_architecture" == 'arm64' ]] ||
    die "the release runner must be arm64 (got $reported_architecture)"
if ((VERIFY_RUNNER_ONLY)); then
    exit 0
fi
[[ -f "$METADATA" ]] || die "release metadata was not found: $METADATA"
[[ -f "$GUIDE" ]] || die "first-open guide was not found: $GUIDE"
[[ -x "$AUDIT" ]] || die "macOS release audit is not executable: $AUDIT"
command -v python3 >/dev/null 2>&1 || die 'python3 is required'
command -v hdiutil >/dev/null 2>&1 || die 'hdiutil is required'
command -v codesign >/dev/null 2>&1 || die 'codesign is required'
command -v plutil >/dev/null 2>&1 || die 'plutil is required'
command -v lipo >/dev/null 2>&1 || die 'lipo is required'

metadata_command=(python3 "$METADATA_TOOL" --metadata "$METADATA")
metadata_command+=(
    --check-xcconfig "$ROOT/release/ReleaseMetadata.xcconfig"
    --check-msbuild-props "$ROOT/release/ReleaseMetadata.props"
)
if [[ -n "$EXPECTED_PUBLISH_DATE" ]]; then
    metadata_command+=(--expected-publish-date "$EXPECTED_PUBLISH_DATE")
fi
metadata_command+=(--json)
metadata_json=$("${metadata_command[@]}") || die 'release metadata validation failed'
metadata_value() {
    python3 -c 'import json,sys; print(json.load(sys.stdin)[sys.argv[1]])' "$1" <<<"$metadata_json"
}
PRODUCT_NAME=$(metadata_value productName)
EXECUTABLE_NAME=$(metadata_value executableName)
BUNDLE_ID=$(metadata_value bundleIdentifier)
SEMANTIC_VERSION=$(metadata_value semanticVersion)
PUBLISH_DATE=$(metadata_value publishDate)
MAC_BUILD_VERSION=$(metadata_value macBuildVersion)
DMG_NAME=$(metadata_value macosAssetName)
VOLUME_NAME="$PRODUCT_NAME $SEMANTIC_VERSION"

[[ "$PRODUCT_NAME" == 'Vault Auto Unlock' ]] || die 'unexpected product identity in metadata'
[[ "$EXECUTABLE_NAME" == 'VaultAutoUnlock' ]] || die 'unexpected executable identity in metadata'
[[ "$BUNDLE_ID" == 'com.ziruo.vaultautounlock' ]] || die 'unexpected bundle identifier in metadata'

mkdir -p "$OUTPUT_DIR"
OUTPUT_DIR=$(cd "$OUTPUT_DIR" && pwd -P)

tmp_root=$(mktemp -d "${TMPDIR:-/tmp}/vault-auto-unlock-dmg.XXXXXX")
trap 'hdiutil detach "$mounted" >/dev/null 2>&1 || true; rm -rf "$tmp_root"' EXIT
mounted=''
if [[ -z "$DERIVED_DATA" ]]; then
    # Keep DerivedData out of the artifact directory: callers may safely
    # allowlist the output directory as the exact release package surface.
    DERIVED_DATA="$tmp_root/xcode-derived-data"
fi

if [[ -n "$APP_INPUT" ]]; then
    APP=$(cd "$APP_INPUT" 2>/dev/null && pwd -P) || die "app was not found: $APP_INPUT"
else
    command -v xcodebuild >/dev/null 2>&1 || die 'xcodebuild is required when --app is omitted'
    xcodebuild \
        -project "$ROOT/macos/OnePasswordAutoUnlock.xcodeproj" \
        -scheme VaultAutoUnlock \
        -configuration Release \
        -destination 'generic/platform=macOS' \
        -derivedDataPath "$DERIVED_DATA" \
        clean build
    APP="$DERIVED_DATA/Build/Products/Release/$PRODUCT_NAME.app"
    [[ -d "$APP" ]] || die "xcodebuild did not produce $APP"
    APP=$(cd "$APP" && pwd -P)
fi

[[ "$APP" == *.app && -d "$APP/Contents" ]] || die '--app must be a .app bundle'
[[ -f "$APP/Contents/Info.plist" ]] || die 'app is missing Contents/Info.plist'

# Re-sign the final bundle with the documented local identity. No timestamp,
# Developer ID, notarization, or staple is introduced by this command.
codesign --force --deep --options runtime --sign - --timestamp=none "$APP" >/dev/null

bundle_id=$(plutil -extract CFBundleIdentifier raw "$APP/Contents/Info.plist") || die 'app has no bundle identifier'
executable=$(plutil -extract CFBundleExecutable raw "$APP/Contents/Info.plist") || die 'app has no executable name'
minimum=$(plutil -extract LSMinimumSystemVersion raw "$APP/Contents/Info.plist") || die 'app has no deployment floor'
version=$(plutil -extract CFBundleShortVersionString raw "$APP/Contents/Info.plist") || die 'app has no semantic version'
build=$(plutil -extract CFBundleVersion raw "$APP/Contents/Info.plist") || die 'app has no build version'
[[ "$bundle_id" == "$BUNDLE_ID" ]] || die "bundle ID drift: $bundle_id"
[[ "$executable" == "$EXECUTABLE_NAME" ]] || die "executable drift: $executable"
[[ "$minimum" == '15.0' ]] || die "macOS deployment floor must be 15.0 (got $minimum)"
[[ "$version" == "$SEMANTIC_VERSION" ]] || die "semantic version drift: $version"
[[ "$build" == "$MAC_BUILD_VERSION" ]] || die "build version drift: $build"
[[ "$(lipo -archs "$APP/Contents/MacOS/$EXECUTABLE_NAME")" == 'arm64' ]] ||
    die 'the packaged executable must be arm64-only'

evidence="$OUTPUT_DIR/$EXECUTABLE_NAME-macOS-arm64-$PUBLISH_DATE-v$SEMANTIC_VERSION-trust-audit.json"
"$AUDIT" --app "$APP" --mode local --evidence "$evidence" \
    --expected-bundle-id "$BUNDLE_ID" \
    --expected-executable "$EXECUTABLE_NAME" \
    --expected-architecture arm64 \
    --expected-minimum 15.0 \
    --expected-version "$SEMANTIC_VERSION" \
    --expected-build "$MAC_BUILD_VERSION"

# Build an exact, read-only DMG allowlist. Keep the source directory separate
# from the app so no build cache, bare app, script, or credentials can leak in.
staging="$tmp_root/staging"
mkdir -p "$staging"
ditto "$APP" "$staging/$PRODUCT_NAME.app"
ln -s /Applications "$staging/Applications"
[[ "$(grep -Fo '@SEMANTIC_VERSION@' "$GUIDE" | wc -l | tr -d ' ')" == '1' ]] ||
    die 'first-open guide must contain exactly one Semantic Version placeholder'
sed "s/@SEMANTIC_VERSION@/$SEMANTIC_VERSION/" \
    "$GUIDE" >"$staging/首次打开说明.txt"
grep -Fq "$PRODUCT_NAME $SEMANTIC_VERSION" "$staging/首次打开说明.txt" ||
    die 'first-open guide version rendering failed'
if grep -Fq '@SEMANTIC_VERSION@' "$staging/首次打开说明.txt"; then
    die 'first-open guide still contains a version placeholder'
fi
# The converted UDZO image is read-only. Keep the staging tree owner-writable:
# DiskImages needs to add its own transient metadata while creating the image.
chmod -R go-w "$staging"

# The Finder layout is presentation only; it does not add a script to the DMG.
if command -v osascript >/dev/null 2>&1; then
    osascript <<OSA || true
tell application "Finder"
    set dmgWindow to make new Finder window to POSIX file "$staging"
    set position of dmgWindow to {200, 120}
    set bounds of dmgWindow to {200, 120, 850, 570}
    set position of item "$PRODUCT_NAME.app" of dmgWindow to {180, 210}
    set position of item "Applications" of dmgWindow to {520, 210}
    set position of item "首次打开说明.txt" of dmgWindow to {350, 390}
    close dmgWindow
end tell
OSA
fi

for entry in "$staging/$PRODUCT_NAME.app" "$staging/Applications" "$staging/首次打开说明.txt"; do
    [[ -e "$entry" || -L "$entry" ]] || die "staging allowlist entry missing: $entry"
done
entry_count=$(find "$staging" -mindepth 1 -maxdepth 1 -print | wc -l | tr -d ' ')
[[ "$entry_count" == '3' ]] || die "staging contains unexpected top-level entries ($entry_count)"
[[ "$(readlink "$staging/Applications")" == '/Applications' ]] || die 'Applications alias must target /Applications'
find "$staging" -path "$staging/$PRODUCT_NAME.app" -prune -o -type f -perm -111 -print -quit | grep -q . &&
    die 'staging contains an executable outside the app bundle'

uncompressed="$tmp_root/$DMG_NAME.udrw.dmg"
final_dmg="$OUTPUT_DIR/$DMG_NAME"
rm -f "$final_dmg"
COPYFILE_DISABLE=1 hdiutil create -srcfolder "$staging" -volname "$VOLUME_NAME" \
    -format UDRW -ov "$uncompressed" >/dev/null
COPYFILE_DISABLE=1 hdiutil convert "$uncompressed" -format UDZO \
    -imagekey zlib-level=9 -ov -o "$final_dmg" >/dev/null
chmod a-w "$final_dmg"

# Verify the filesystem presented by the final image, not just its source.
mount_dir="$tmp_root/mounted"
mkdir -p "$mount_dir"
mounted=$(hdiutil attach "$final_dmg" -readonly -nobrowse -mountpoint "$mount_dir" | awk 'END {print $3}')
[[ -n "$mounted" && -d "$mount_dir" ]] || die 'could not mount the generated DMG'
mounted_entries=$(find "$mount_dir" -mindepth 1 -maxdepth 1 -print | wc -l | tr -d ' ')
[[ "$mounted_entries" == '3' ]] || die "DMG contains unexpected top-level entries ($mounted_entries)"
[[ -L "$mount_dir/Applications" && "$(readlink "$mount_dir/Applications")" == '/Applications' ]] ||
    die 'DMG Applications alias is invalid'
[[ -f "$mount_dir/首次打开说明.txt" ]] || die 'DMG first-open guide is missing'
[[ -d "$mount_dir/$PRODUCT_NAME.app/Contents" ]] || die 'DMG app bundle is missing'
hdiutil detach "$mounted" >/dev/null
mounted=''

printf 'macOS DMG build passed: %s\n' "$final_dmg"
