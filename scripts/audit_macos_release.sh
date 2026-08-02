#!/bin/bash
# Audit a macOS application bundle before packaging. The current release contract
# is an ARM64-only, ad-hoc signed app with Hardened Runtime inside an unsigned,
# unnotarized DMG. Distribution mode remains only as an explicit future/negative
# control and is not used by the current release path.

set -euo pipefail

usage() {
    cat <<'EOF'
Usage: audit_macos_release.sh --app PATH [options]

Modes:
  --mode local             Validate the local ad-hoc bundle (default).
  --mode distribution      Require Developer ID, hardened runtime and notarization.

Options:
  --app PATH               .app bundle to audit (required).
  --evidence PATH          JSON evidence file (default: ./release-trust-audit.json).
  --expected-bundle-id ID  Expected CFBundleIdentifier.
  --expected-executable N  Expected CFBundleExecutable.
  --expected-architecture A Expected Mach-O architecture.
  --expected-minimum V     Expected LSMinimumSystemVersion.
  --expected-version V     Expected CFBundleShortVersionString.
  --expected-build V       Expected CFBundleVersion.
  --expected-manifest PATH JSON manifest with a files array to verify.
  --notary-profile NAME    notarytool keychain profile (required by distribution mode).
  --help                   Show this help.
EOF
}

die() {
    printf 'release audit failed: %s\n' "$*" >&2
    exit 1
}

APP=''
MODE='local'
EVIDENCE='./release-trust-audit.json'
ROOT=$(cd "$(dirname "$0")/.." && pwd -P)
METADATA="$ROOT/release/release.json"
METADATA_TOOL="$ROOT/scripts/release_metadata.py"
EXPECTED_BUNDLE_ID='com.ziruo.vaultautounlock'
EXPECTED_EXECUTABLE='VaultAutoUnlock'
EXPECTED_ARCHITECTURE='arm64'
EXPECTED_MINIMUM='15.0'
EXPECTED_VERSION=''
EXPECTED_BUILD=''
EXPECTED_MANIFEST=''
NOTARY_PROFILE=''

metadata_value() {
    local wanted=$1
    local key=''
    local value=''
    while IFS='=' read -r key value; do
        if [[ "$key" == "$wanted" ]]; then
            printf '%s\n' "$value"
            return 0
        fi
    done <<<"$RENDERED_METADATA"
    die "canonical release metadata is missing $wanted"
}

while (($# > 0)); do
    case "$1" in
        --app)
            (($# >= 2)) || die '--app requires a path'
            APP=$2
            shift 2
            ;;
        --mode)
            (($# >= 2)) || die '--mode requires local or distribution'
            MODE=$2
            shift 2
            ;;
        --evidence)
            (($# >= 2)) || die '--evidence requires a path'
            EVIDENCE=$2
            shift 2
            ;;
        --expected-bundle-id)
            (($# >= 2)) || die '--expected-bundle-id requires an identifier'
            EXPECTED_BUNDLE_ID=$2
            shift 2
            ;;
        --expected-executable)
            (($# >= 2)) || die '--expected-executable requires a name'
            EXPECTED_EXECUTABLE=$2
            shift 2
            ;;
        --expected-architecture)
            (($# >= 2)) || die '--expected-architecture requires a value'
            EXPECTED_ARCHITECTURE=$2
            shift 2
            ;;
        --expected-minimum)
            (($# >= 2)) || die '--expected-minimum requires a version'
            EXPECTED_MINIMUM=$2
            shift 2
            ;;
        --expected-version)
            (($# >= 2)) || die '--expected-version requires a version'
            EXPECTED_VERSION=$2
            shift 2
            ;;
        --expected-build)
            (($# >= 2)) || die '--expected-build requires a version'
            EXPECTED_BUILD=$2
            shift 2
            ;;
        --expected-manifest)
            (($# >= 2)) || die '--expected-manifest requires a path'
            EXPECTED_MANIFEST=$2
            shift 2
            ;;
        --notary-profile)
            (($# >= 2)) || die '--notary-profile requires a keychain profile'
            NOTARY_PROFILE=$2
            shift 2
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

[[ -n "$APP" ]] || { usage >&2; die '--app is required'; }
[[ "$MODE" == 'local' || "$MODE" == 'distribution' ]] ||
    die "unsupported mode '$MODE'"

if [[ -z "$EXPECTED_VERSION" || -z "$EXPECTED_BUILD" ]]; then
    [[ -f "$METADATA" ]] || die "release metadata was not found: $METADATA"
    command -v python3 >/dev/null 2>&1 || die 'python3 is required to read release metadata'
    RENDERED_METADATA=$(python3 "$METADATA_TOOL" --metadata "$METADATA") ||
        die 'could not render canonical release metadata'
    [[ -n "$EXPECTED_VERSION" ]] || EXPECTED_VERSION=$(metadata_value semanticVersion)
    [[ -n "$EXPECTED_BUILD" ]] || EXPECTED_BUILD=$(metadata_value macBuildVersion)
fi

APP=$(cd "$APP" 2>/dev/null && pwd -P) || die "app bundle was not found: $APP"
[[ "$APP" == *.app ]] || die "--app must point to a .app bundle: $APP"
[[ -d "$APP/Contents" ]] || die "missing Contents directory: $APP"
[[ -f "$APP/Contents/Info.plist" ]] || die 'missing Contents/Info.plist'

command -v codesign >/dev/null 2>&1 || die 'codesign is required on macOS'
command -v plutil >/dev/null 2>&1 || die 'plutil is required on macOS'
command -v otool >/dev/null 2>&1 || die 'otool is required on macOS'
command -v lipo >/dev/null 2>&1 || die 'lipo is required on macOS'
command -v shasum >/dev/null 2>&1 || die 'shasum is required on macOS'
command -v jq >/dev/null 2>&1 || die 'jq is required to write audit evidence'

plutil -lint "$APP/Contents/Info.plist" >/dev/null || die 'Info.plist is invalid'
bundle_id=$(plutil -extract CFBundleIdentifier raw "$APP/Contents/Info.plist") ||
    die 'Info.plist has no CFBundleIdentifier'
[[ "$bundle_id" == "$EXPECTED_BUNDLE_ID" ]] ||
    die "unexpected bundle identifier '$bundle_id' (expected '$EXPECTED_BUNDLE_ID')"
executable=$(plutil -extract CFBundleExecutable raw "$APP/Contents/Info.plist") ||
    die 'Info.plist has no CFBundleExecutable'
[[ "$executable" == "$EXPECTED_EXECUTABLE" ]] ||
    die "unexpected executable '$executable' (expected '$EXPECTED_EXECUTABLE')"
minimum_system_version=$(plutil -extract LSMinimumSystemVersion raw \
    "$APP/Contents/Info.plist") || die 'Info.plist has no LSMinimumSystemVersion'
[[ "$minimum_system_version" == "$EXPECTED_MINIMUM" ]] ||
    die "unexpected minimum system version '$minimum_system_version' (expected '$EXPECTED_MINIMUM')"
semantic_version=$(plutil -extract CFBundleShortVersionString raw \
    "$APP/Contents/Info.plist") || die 'Info.plist has no semantic version'
[[ "$semantic_version" == "$EXPECTED_VERSION" ]] ||
    die "unexpected semantic version '$semantic_version' (expected '$EXPECTED_VERSION')"
build_version=$(plutil -extract CFBundleVersion raw "$APP/Contents/Info.plist") ||
    die 'Info.plist has no build version'
[[ "$build_version" == "$EXPECTED_BUILD" ]] ||
    die "unexpected build version '$build_version' (expected '$EXPECTED_BUILD')"
binary="$APP/Contents/MacOS/$executable"
[[ -f "$binary" ]] || die "bundle executable was not found: $binary"
architectures=$(lipo -archs "$binary") || die 'could not inspect executable architectures'
[[ "$architectures" == "$EXPECTED_ARCHITECTURE" ]] ||
    die "unexpected executable architectures '$architectures' (expected '$EXPECTED_ARCHITECTURE')"

# No nested app, XPC, or writable payload is allowed. A nested helper would be
# a second signed identity and materially changes the trust surface.
if find "$APP/Contents" -type d \( -name '*.app' -o -name '*.xpc' \) -print -quit |
    grep -q .; then
    die 'nested .app or .xpc code is not allowed in the release bundle'
fi
if find "$APP" -type f \( -perm -002 -o -perm -020 \) -print -quit | grep -q .; then
    die 'release bundle contains a group- or world-writable file'
fi

codesign --verify --deep --strict --verbose=2 "$APP" >/dev/null 2>&1 ||
    die 'codesign verification failed'
codesign_details=$(codesign -dv --verbose=4 "$APP" 2>&1) ||
    die 'could not inspect the bundle signature'
signature_kind='unknown'
if grep -q '^Signature=adhoc' <<<"$codesign_details"; then
    signature_kind='ad-hoc'
elif grep -q '^Authority=Developer ID Application:' <<<"$codesign_details"; then
    signature_kind='developer-id'
fi
[[ "$signature_kind" != 'unknown' ]] ||
    die 'bundle signature is neither the documented ad-hoc identity nor Developer ID Application'

runtime_enabled='false'
if grep -Eq 'CodeDirectory .*flags=.*runtime' <<<"$codesign_details"; then
    runtime_enabled='true'
fi
team_id=$(sed -n 's/^TeamIdentifier=//p' <<<"$codesign_details" | head -n 1)

if [[ "$MODE" == 'local' ]]; then
    [[ "$signature_kind" == 'ad-hoc' ]] ||
        die 'local release mode requires the documented ad-hoc signature'
    [[ "$runtime_enabled" == 'true' ]] ||
        die 'local release mode requires Hardened Runtime'
fi

entitlements_file=$(mktemp -t opa-entitlements).plist
files_tsv=''
files_json=''
dependencies_tsv=''
dependencies_json=''
trap 'rm -f "$entitlements_file" "$files_tsv" "$files_json" "$dependencies_tsv" "$dependencies_json"' EXIT
if codesign -d --entitlements - --xml "$APP" >"$entitlements_file" 2>/dev/null; then
    # These entitlements weaken hardened runtime or enable arbitrary code/data
    # injection. The app does not need any of them for Accessibility automation.
    if grep -Eq \
        'com\.apple\.security\.cs\.(allow-jit|disable-library-validation|allow-unsigned-executable-memory|allow-dyld-environment-variables)|com\.apple\.security\.get-task-allow' \
        "$entitlements_file"; then
        die 'bundle contains a disallowed hardened-runtime entitlement'
    fi
fi

if [[ "$MODE" == 'distribution' ]]; then
    [[ "$signature_kind" == 'developer-id' ]] ||
        die 'distribution mode requires a Developer ID Application signature; local ad-hoc signing is not publishable'
    [[ "$runtime_enabled" == 'true' ]] ||
        die 'distribution mode requires the hardened runtime (codesign flag runtime)'
    [[ -n "$NOTARY_PROFILE" ]] ||
        die 'distribution mode requires --notary-profile; configure xcrun notarytool store-credentials first'
    command -v xcrun >/dev/null 2>&1 || die 'xcrun is required for notarization validation'
    command -v spctl >/dev/null 2>&1 || die 'spctl is required for Gatekeeper validation'
    gatekeeper_status=$(spctl --status 2>&1 || true)
    grep -q '^assessments enabled' <<<"$gatekeeper_status" ||
        die 'Gatekeeper assessments are disabled; distribution validation requires an enabled Gatekeeper host'
    xcrun stapler validate "$APP" >/dev/null 2>&1 ||
        die 'no valid stapled notarization ticket; submit/staple the Developer ID artifact before publishing'
    # Querying the configured profile makes missing credentials explicit instead
    # of silently treating a local staple as evidence of a successful release.
    xcrun notarytool history --keychain-profile "$NOTARY_PROFILE" \
        --output-format json >/dev/null 2>&1 ||
        die "notarytool keychain profile '$NOTARY_PROFILE' is unavailable or cannot access Apple notarization"
    spctl --assess --type execute --strict --verbose=4 "$APP" >/dev/null 2>&1 ||
        die 'Gatekeeper assessment failed for the distribution bundle'
fi

# Inspect every Mach-O file in the bundle. Dependencies must be provided by
# the system or by this bundle; an unresolved absolute path is a packaging bug.
files_tsv=$(mktemp -t opa-release-files)
files_json=$(mktemp -t opa-release-files-json)
dependencies_tsv=$(mktemp -t opa-release-dependencies)
dependencies_json=$(mktemp -t opa-release-dependencies-json)
: >"$files_tsv"
: >"$dependencies_tsv"
while IFS= read -r file_path; do
    [[ "$file_path" != *$'\n'* && "$file_path" != *$'\t'* ]] ||
        die 'bundle path contains a newline or tab and cannot be audited safely'
    relative_path=${file_path#"$APP/"}
    hash=$(shasum -a 256 "$file_path" | awk '{print $1}')
    bytes=$(stat -f '%z' "$file_path")
    printf '%s\t%s\t%s\n' "$relative_path" "$hash" "$bytes" >>"$files_tsv"
    if file -b "$file_path" | grep -q 'Mach-O'; then
        file_architectures=$(lipo -archs "$file_path") ||
            die "could not inspect Mach-O architectures: $relative_path"
        [[ "$file_architectures" == "$EXPECTED_ARCHITECTURE" ]] ||
            die "Mach-O file is not $EXPECTED_ARCHITECTURE-only: $relative_path ($file_architectures)"
        dependencies=$(otool -L "$file_path" |
            sed -nE 's/^[[:space:]]+([^ ]+) .*$/\1/p')
        while IFS= read -r dependency; do
            [[ -n "$dependency" ]] || continue
            resolution='bundle'
            case "$dependency" in
                /System/Library/*|/System/Volumes/Preboot/Cryptexes/OS/System/Library/*|/usr/lib/*)
                    resolution='system'
                    ;;
                @rpath/*|@loader_path/*|@executable_path/*)
                    ;;
                *)
                    die "Mach-O dependency is outside the approved system/bundle roots: $dependency (in $relative_path)"
                    ;;
            esac
            printf '%s\t%s\t%s\n' \
                "$relative_path" "$dependency" "$resolution" >>"$dependencies_tsv"
        done <<<"$dependencies"
    fi
done < <(find "$APP" -type f -print | sort)

jq -Rn '[inputs | split("\t") | {path: .[0], sha256: .[1], bytes: (.[2] | tonumber)}]' \
    <"$files_tsv" >"$files_json"
jq -Rn '[inputs | split("\t") | {owner: .[0], dependency: .[1], resolution: .[2]}]' \
    <"$dependencies_tsv" >"$dependencies_json"

if [[ -n "$EXPECTED_MANIFEST" ]]; then
    [[ -f "$EXPECTED_MANIFEST" ]] || die "expected manifest was not found: $EXPECTED_MANIFEST"
    jq -e '.files | type == "array"' "$EXPECTED_MANIFEST" >/dev/null ||
        die 'expected manifest must contain a files array'
    if ! jq -e --slurpfile actual "$files_json" '
        def key: .path + "\u0000" + (.sha256 | ascii_upcase) + "\u0000" + (.bytes | tostring);
        ($actual[0] | sort_by(.path) | map(key)) ==
        (.files | sort_by(.path) | map(key))
    ' "$EXPECTED_MANIFEST" >/dev/null; then
        die 'expected manifest does not match the audited bundle files/hashes'
    fi
fi

mkdir -p "$(dirname "$EVIDENCE")"
jq -n \
    --arg schema_version '1' \
    --arg platform 'macOS' \
    --arg mode "$MODE" \
    --arg app "$APP" \
    --arg bundle_id "$bundle_id" \
    --arg executable "$executable" \
    --arg architectures "$architectures" \
    --arg minimum_system_version "$minimum_system_version" \
    --arg semantic_version "$semantic_version" \
    --arg build_version "$build_version" \
    --arg signature "$signature_kind" \
    --arg team_id "$team_id" \
    --arg runtime "$runtime_enabled" \
    --arg generated_at "$(date -u '+%Y-%m-%dT%H:%M:%SZ')" \
    --slurpfile files "$files_json" \
    --slurpfile dependencies "$dependencies_json" \
    '{schemaVersion: ($schema_version | tonumber), platform: $platform,
      mode: $mode, app: $app, bundleId: $bundle_id, executable: $executable,
      architectures: ($architectures | split(" ")),
      minimumSystemVersion: $minimum_system_version,
      semanticVersion: $semantic_version, buildVersion: $build_version,
      signature: $signature, teamIdentifier: $team_id,
      hardenedRuntime: ($runtime == "true"), notarized: false,
      notarizationRequired: ($mode == "distribution"),
      permissionAudit: {groupOrWorldWritable: false, disallowedEntitlements: false},
      nestedCodeAudit: {appOrXpcPresent: false}, generatedAtUtc: $generated_at,
      files: $files[0], dependencies: $dependencies[0],
      securitySoftwareNote: "Evidence lowers false-positive risk; it is not a universal guarantee that every scanner will allow the artifact."}' \
    >"$EVIDENCE"

printf 'macOS release audit passed (%s): %s\n' "$MODE" "$EVIDENCE"
