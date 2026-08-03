#!/bin/bash

set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd -P)
SWIFT="$ROOT/app/macos/SwiftUI/OnePasswordAutoUnlockApp.swift"
BRIDGE_HEADER="$ROOT/app/macos/SwiftUI/OPAFrontendBridge.h"
BRIDGE_IMPL="$ROOT/app/macos/SwiftUI/OPAFrontendBridge.mm"
LOCALIZATION_HEADER="$ROOT/app/macos/SwiftUI/OPALocalization.h"
HOST="$ROOT/app/macos/SwiftUI/swiftui_application_macos.mm"
APPLICATION="$ROOT/platform/macos/application_macos.mm"
PROJECT="$ROOT/macos/OnePasswordAutoUnlock.xcodeproj/project.pbxproj"
METADATA_XCCONFIG="$ROOT/release/ReleaseMetadata.xcconfig"
METADATA="$ROOT/release/release.json"
METADATA_TOOL="$ROOT/scripts/release_metadata.py"
INFO_PLIST="$ROOT/app/macos/SwiftUI/Info.plist"
STRINGS="$ROOT/app/macos/SwiftUI/Localizable.xcstrings"
LOCALIZATION_CONTRACT="$ROOT/tests/macos_localization_catalog_tests.py"
PACKAGER="$ROOT/packaging/macos/build_dmg.sh"
FIRST_OPEN="$ROOT/packaging/macos/首次打开说明.txt"
SMOKE_MODE="$ROOT/platform/macos/ui_smoke_mode_macos.h"
SMOKE_MODE_IMPL="$ROOT/platform/macos/ui_smoke_mode_macos.cpp"
SETTINGS="$ROOT/platform/macos/settings_macos.cpp"
LAST_RESULT="$ROOT/platform/macos/last_result_store_macos.cpp"
STARTUP="$ROOT/platform/macos/startup_registration_macos.mm"
UNLOCK="$ROOT/platform/macos/unlock_platform_macos.mm"

require_text() {
    local file=$1
    local text=$2
    local description=$3
    if ! grep -Fq "$text" "$file"; then
        printf 'SwiftUI frontend contract is missing %s.\n' "$description" >&2
        exit 1
    fi
}

forbid_text() {
    local file=$1
    local text=$2
    local description=$3
    if grep -Fq "$text" "$file"; then
        printf 'SwiftUI frontend contract still contains %s.\n' "$description" >&2
        exit 1
    fi
}

require_order() {
    local file=$1
    local first=$2
    local second=$3
    local first_line=''
    local second_line=''
    first_line=$(grep -Fn "$first" "$file" | tail -n 1 | cut -d: -f1 || true)
    second_line=$(grep -Fn "$second" "$file" | tail -n 1 | cut -d: -f1 || true)
    if [[ -z "$first_line" || -z "$second_line" || "$first_line" -ge "$second_line" ]]; then
        printf 'SwiftUI frontend contract has invalid order: %s before %s.\n' \
            "$first" "$second" >&2
        exit 1
    fi
}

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
	printf 'Canonical release metadata is missing %s.\n' "$wanted" >&2
	exit 1
}

for file in \
		"$SWIFT" "$BRIDGE_HEADER" "$BRIDGE_IMPL" "$LOCALIZATION_HEADER" \
			"$HOST" "$PROJECT" \
			"$METADATA_XCCONFIG" "$METADATA" "$METADATA_TOOL" \
			"$SMOKE_MODE" "$SMOKE_MODE_IMPL" "$SETTINGS" "$LAST_RESULT" \
			"$STARTUP" "$UNLOCK" "$INFO_PLIST" "$STRINGS" "$PACKAGER" \
			"$FIRST_OPEN" "$LOCALIZATION_CONTRACT"; do
    [[ -f "$file" ]] || { printf 'Missing contract input: %s\n' "$file" >&2; exit 1; }
done

RENDERED_METADATA=$(python3 "$METADATA_TOOL" --metadata "$METADATA") || {
	printf 'Could not render canonical release metadata.\n' >&2
	exit 1
}
SEMANTIC_VERSION=$(metadata_value semanticVersion)
MAC_BUILD_VERSION=$(metadata_value macBuildVersion)
DISPLAY_VERSION=$(metadata_value displayVersion)

require_text "$PROJECT" 'OnePasswordAutoUnlockApp.swift in Sources' 'the SwiftUI view source'
require_text "$PROJECT" 'OPAFrontendBridge.mm in Sources' 'the Objective-C++ Frontend Bridge'
require_text "$PROJECT" 'swiftui_application_macos.mm in Sources' 'the SwiftUI application host'
require_text "$PROJECT" 'ui_smoke_mode_macos.cpp in Sources' 'the process-wide UI smoke configuration'
require_text "$PROJECT" 'MACOSX_DEPLOYMENT_TARGET = 15.0;' 'the macOS 15 Deployment Floor'
require_text "$PROJECT" 'ARCHS = arm64;' 'the ARM64-only architecture contract'
require_text "$PROJECT" 'ReleaseMetadata.xcconfig' 'the generated metadata projection'
require_text "$PROJECT" 'PRODUCT_NAME = "$(OPA_PRODUCT_NAME)";' 'the projected app name'
require_text "$PROJECT" 'EXECUTABLE_NAME = "$(OPA_EXECUTABLE_NAME)";' 'the projected executable name'
require_text "$METADATA_XCCONFIG" "MARKETING_VERSION = $SEMANTIC_VERSION" 'the canonical semantic version'
require_text "$METADATA_XCCONFIG" "CURRENT_PROJECT_VERSION = $MAC_BUILD_VERSION" 'the canonical macOS build version'
require_text "$METADATA_XCCONFIG" "OPA_DISPLAY_VERSION = $DISPLAY_VERSION" 'the canonical display version'
require_text "$PROJECT" 'ENABLE_HARDENED_RUNTIME = YES;' 'Hardened Runtime for Release'
require_text "$PROJECT" 'OPA_ENABLE_UI_SMOKE_TEST_MODE=1' 'the Debug-only UI smoke compile gate'
require_text "$PROJECT" '$(OPA_BUNDLE_IDENTIFIER).debug' 'the isolated Debug bundle identity'
require_text "$PROJECT" 'PRODUCT_BUNDLE_IDENTIFIER = "$(OPA_BUNDLE_IDENTIFIER)";' 'the canonical Release bundle identity'
require_text "$PROJECT" 'Localizable.xcstrings in Resources' 'the String Catalog resource'
if [[ "$(grep -Fc 'SWIFT_EMIT_LOC_STRINGS = YES;' "$PROJECT")" -ne 2 ]]; then
	echo 'Every Xcode project configuration must emit Swift localization keys.' >&2
	exit 1
fi
if [[ "$(grep -Fc 'OPA_ENABLE_UI_SMOKE_TEST_MODE=1' "$PROJECT")" -ne 1 ]]; then
    echo 'UI smoke compile gate must appear only in one Xcode configuration.' >&2
    exit 1
fi

require_text "$SWIFT" 'passwordConfirmation' 'password confirmation state'
require_text "$SWIFT" '@FocusState' 'setup password focus'
require_text "$SWIFT" 'updateDraft(withPassword:' 'live Settings Draft synchronization'
require_text "$SWIFT" 'showPlaintextRiskAcknowledgement' 'the first credential-save acknowledgement'
require_text "$SWIFT" 'prepareUninstall' 'the uninstall preparation flow'
require_text "$SWIFT" 'macOS 不允许应用自行移除辅助功能授权' 'manual Accessibility removal guidance'
require_text "$BRIDGE_HEADER" 'OPAFrontendUnlockDidCompleteHandler' 'typed unlock completion routing'
require_text "$BRIDGE_HEADER" 'acknowledgePlaintextRisk' 'the plaintext acknowledgement seam'
require_text "$BRIDGE_HEADER" 'prepareUninstallRetainingData' 'the uninstall preparation seam'
require_text "$BRIDGE_HEADER" 'openApplicationsFolder' 'the Applications handoff seam'
require_text "$BRIDGE_HEADER" 'OPAFrontendUninstallDidCompleteHandler' \
	'the typed successful-uninstall lifecycle handoff'
require_text "$BRIDGE_HEADER" 'recordShutdownTimeout' \
	'the bounded-shutdown timeout recorder seam'
require_text "$BRIDGE_IMPL" 'session().updateDraft' 'Shared Application Backend draft ownership'
require_text "$BRIDGE_IMPL" 'session().markDraftInvalid' 'confirmation-aware draft validation'
require_text "$BRIDGE_IMPL" 'session().decideClose' 'backend-owned Close Choice decisions'
require_text "$BRIDGE_IMPL" 'RecordPlaintextRiskAcknowledgement' 'the persisted acknowledgement marker'
require_text "$BRIDGE_IMPL" 'RemoveKnownApplicationData' 'known-only app-data removal'
require_text "$BRIDGE_IMPL" 'CanProceedWithUninstallAfterStartupReset(saved)' \
	'the fail-closed uninstall startup-reset decision'
require_text "$BRIDGE_IMPL" 'CanBeginUninstallPreparation' \
	'the fail-closed guard for running management operations'
require_text "$BRIDGE_IMPL" 'state.probeRunning, state.unlockRunning' \
	'the probe and unlock state inputs to the uninstall guard'
require_text "$BRIDGE_IMPL" '请等待当前操作完成' \
	'the localized active-operation uninstall failure'
require_text "$BRIDGE_IMPL" 'session().cancelAll()' \
	'the generation invalidation before known-data removal'
require_text "$BRIDGE_IMPL" 'CanRetainApplicationDataAfterInvalidSettings' \
	'the fail-closed invalid-settings retain guard'
require_text "$BRIDGE_IMPL" '已关闭登录项，但设置文件无法解析' \
	'the startup-disabled invalid-settings retain failure'
require_text "$BRIDGE_IMPL" 'makeShutdownTimeoutRecorder' \
	'the private timeout recorder capture'
require_text "$BRIDGE_IMPL" 'LastResultText(state.lastResult)' 'localized Last Result presentation'
require_text "$BRIDGE_HEADER" 'uiSmokeTestMode' 'visible isolated smoke state'
require_text "$BRIDGE_IMPL" 'IsMacUiSmokeTestMode' 'isolated bridge action guards'
require_text "$SWIFT" '隔离 UI 冒烟模式' 'the visible smoke-mode banner'
require_text "$BRIDGE_HEADER" 'displayVersion' 'the renderable canonical display version'
require_text "$LOCALIZATION_HEADER" 'CFBundleVersion' 'the Bundle build-version input'
require_text "$LOCALIZATION_HEADER" 'CFBundleShortVersionString' 'the Bundle semantic-version input'
require_text "$LOCALIZATION_HEADER" 'OPAReleaseDisplayVersion' 'the generated public display-version input'
require_text "$BRIDGE_IMPL" 'OPACanonicalDisplayVersion()' 'the Bundle-derived display version'
require_text "$SWIFT" 'LabeledContent("版本", value: model.snapshot.displayVersion)' \
	'the visible diagnostics version'
require_text "$HOST" 'NSAboutPanelOptionApplicationVersion: snapshot.displayVersion' \
	'the canonical About-panel version'
require_text "$HOST" '独立的非官方开源工具' 'the About-panel third-party disclosure'
for file in "$LOCALIZATION_HEADER" "$BRIDGE_IMPL" "$SWIFT" "$HOST"; do
	forbid_text "$file" "$DISPLAY_VERSION" 'a hard-coded second display-version source'
done

require_text "$SMOKE_MODE_IMPL" 'OPA_MACOS_UI_SMOKE_ROOT' 'the explicit smoke root'
require_text "$SMOKE_MODE_IMPL" '_CS_DARWIN_USER_TEMP_DIR' 'environment-independent temporary-root containment'
require_text "$SMOKE_MODE_IMPL" 'S_IRWXG | S_IRWXO' 'private-directory enforcement'
require_text "$SMOKE_MODE_IMPL" 'status.st_ino == configuration.inode' 'latched-directory identity revalidation'
require_text "$SMOKE_MODE_IMPL" 'O_DIRECTORY | O_NOFOLLOW' 'non-following smoke-root directory lease'
require_text "$SMOKE_MODE_IMPL" 'MacUiSmokeTestState::Invalid' 'fail-closed invalid smoke state'
require_text "$APPLICATION" 'HasInvalidMacUiSmokeTestConfiguration' 'pre-runtime invalid smoke rejection'
require_text "$SETTINGS" 'MacUiSmokeTestRoot' 'isolated Settings File routing'
require_text "$SETTINGS" 'OpenMacUiSmokeTestRootDirectory' 'descriptor-bound Settings File routing'
require_text "$SETTINGS" '::openat' 'relative Settings File access'
require_text "$SETTINGS" '::renameat' 'relative Settings File replacement'
require_text "$LAST_RESULT" 'OpenMacUiSmokeTestRootDirectory' 'descriptor-bound Last Result routing'
require_text "$LAST_RESULT" '::openat' 'relative Last Result access'
require_text "$LAST_RESULT" '::renameat' 'relative Last Result replacement'
require_text "$STARTUP" 'ui_smoke_isolated' 'isolated startup registration'
require_text "$STARTUP" '@"/Applications/Vault Auto Unlock.app"' 'the canonical installed app path'
require_text "$STARTUP" '@"com.ziruo.vaultautounlock"' 'the canonical startup identity'
require_text "$UNLOCK" 'ui_smoke_isolated' 'blocked credential submission'
require_text "$HOST" 'UNNotificationPresentationOptionNone' 'blocked queued smoke notifications'

require_text "$HOST" 'setEventHandler:self' 'the Open Application Apple Event handler'
require_text "$HOST" 'keyAELaunchedAsLogInItem' 'the Login Item Apple Event marker'
require_text "$HOST" '_options.detectLoginItemLaunch &&' \
	'the implicit-launch detection guard'
require_text "$HOST" '[self configureInitialMode]' \
	'the Apple Event ordering before initial startup planning'
require_text "$HOST" '[delegate installEventHandlers]' \
	'the pre-run Apple Event handler installation'
require_text "$HOST" 'removeEventHandlerForEventClass:kCoreEventClass' \
	'the Open Application Apple Event handler cleanup'
require_text "$HOST" 'PlanStartup(startupSettings)' 'shared four-state startup planning'
require_text "$HOST" 'startLoginUnlockAndExitWhenComplete' 'Login Unlock completion policy'
require_text "$HOST" 'startResidentUnlock' 'Resident Surface unlock origin'
require_text "$SWIFT" 'completeSuccessfulUninstallPreparation' \
	'the successful uninstall result acknowledgement'
require_text "$SWIFT" 'bridge.uninstallDidComplete?()' \
	'the typed successful-uninstall lifecycle request'
require_text "$HOST" '[_bridge openApplicationsFolder]' \
	'the automatic Applications handoff after successful preparation'
require_text "$HOST" '[self stopApplicationWithCode:0]' \
	'the bounded successful-uninstall shutdown path'
require_text "$HOST" 'recordShutdownTimeout();' \
	'the bounded-shutdown timeout write'
require_order "$HOST" '[_bridge openApplicationsFolder];' \
	'[self stopApplicationWithCode:0];'
require_order "$HOST" 'recordShutdownTimeout();' \
	'std::_Exit(forcedExitCode);'
require_order "$BRIDGE_IMPL" \
	'CanProceedWithUninstallAfterStartupReset(saved)' \
	'RemoveKnownApplicationData'
require_order "$BRIDGE_IMPL" \
	'disableStartupForUninstall()' \
	'CanRetainApplicationDataAfterInvalidSettings'
require_text "$HOST" 'saveDraft' 'unsaved-change save handling'
require_text "$HOST" 'discardDraft' 'unsaved-change discard handling'
require_text "$HOST" 'OPAFrontendCloseDisposition' 'typed close disposition handling'
forbid_text "$HOST" '_options.startHidden || _options.startupMode' \
    'the legacy unconditional startup Resident Mode branch'

require_text "$SETTINGS" '"VaultAutoUnlock"' 'the new Application Support directory'
require_text "$SETTINGS" '"OnePasswordAutoUnlock"' 'the explicit legacy migration directory'
forbid_text "$SETTINGS" 'OPA_PROJECT_DIRECTORY' 'repository-root settings bootstrap'
require_text "$STRINGS" '"sourceLanguage" : "zh-Hans"' 'the zh-Hans source language'
forbid_text "$STRINGS" '"en" :' 'a partial English localization'
forbid_text "$PROJECT" $'\t\t\t\ten,' 'an undeclared partial English region'
forbid_text "$PROJECT" $'\t\t\t\tzh_CN,' 'the legacy non-catalog region identifier'
require_text "$INFO_PLIST" '<string>zh-Hans</string>' 'the zh-Hans development region'
require_text "$INFO_PLIST" '<string>$(PRODUCT_NAME)</string>' 'the metadata-projected display name'
python3 "$LOCALIZATION_CONTRACT"

bash -n "$PACKAGER"
require_text "$PACKAGER" 'release_metadata.py' 'canonical release metadata consumption'
require_text "$PACKAGER" 'UDZO' 'read-only compressed DMG conversion'
require_text "$PACKAGER" 'ln -s /Applications' 'the Applications drag target'
require_text "$PACKAGER" 'set position of item' 'the Finder drag layout'
require_text "$PACKAGER" 'audit_macos_release.sh' 'the macOS trust audit gate'
require_text "$FIRST_OPEN" '系统设置 > 隐私与安全性' 'zh-Hans first-open Gatekeeper guidance'
require_text "$FIRST_OPEN" '/Applications/Vault Auto Unlock.app' 'the canonical installed application path'
require_text "$FIRST_OPEN" '@SEMANTIC_VERSION@' 'the canonical Semantic Version placeholder'
require_text "$PACKAGER" 'first-open guide version rendering failed' 'versioned first-open guide rendering'
forbid_text "$FIRST_OPEN" '/应用程序/' 'a translated, invalid POSIX application path'
forbid_text "$FIRST_OPEN" 'Vault Auto Unlock 1.0.0' 'a hard-coded first-open guide version'
RENDERED_FIRST_OPEN=$(sed "s/@SEMANTIC_VERSION@/$SEMANTIC_VERSION/" "$FIRST_OPEN")
if ! grep -Fq "Vault Auto Unlock $SEMANTIC_VERSION" <<<"$RENDERED_FIRST_OPEN"; then
	echo 'Rendered first-open guide is missing the canonical Semantic Version.' >&2
	exit 1
fi
if grep -Fq '@SEMANTIC_VERSION@' <<<"$RENDERED_FIRST_OPEN"; then
	echo 'Rendered first-open guide still contains the Semantic Version placeholder.' >&2
	exit 1
fi

echo 'macOS SwiftUI frontend contract passed.'
