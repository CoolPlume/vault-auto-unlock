#import "app/macos/SwiftUI/OPAFrontendBridge.h"
#import "app/macos/SwiftUI/OPALocalization.h"

#import "app/macos/application_runtime_macos.h"
#import "application/error.h"
#import "application/lifecycle/uninstall_preparation.h"
#import "domain/settings.h"
#import "domain/unlock_state.h"
#import "entrypoints/cli/cli_contract.h"
#import "management/management_session.h"
#import "platform/macos/accessibility_authorization_macos.h"
#import "platform/macos/macos_compatibility.h"
#import "platform/macos/settings_macos.h"
#import "platform/macos/ui_smoke_mode_macos.h"

#import <AppKit/AppKit.h>

#include <algorithm>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace {

NSString* FromUtf8(const std::string_view value) {
    NSString* result = [[NSString alloc] initWithBytes:value.data()
                                                  length:value.size()
                                                encoding:NSUTF8StringEncoding];
    return result != nil ? result : @"";
}

std::string ToUtf8(NSString* value) {
    if (value == nil) {
        return {};
    }
    const char* text = value.UTF8String;
    return text != nullptr ? std::string(text) : std::string{};
}

void WipeString(std::string& value) noexcept {
    volatile char* data = value.empty() ? nullptr : value.data();
    for (std::size_t index = 0; index < value.size(); ++index) {
        data[index] = '\0';
    }
    value.clear();
}

NSString* ErrorText(const opa::application::ErrorCode code) {
    using opa::application::ErrorCode;
    switch (code) {
        case ErrorCode::StorageUnavailable:
            return OPA_LOCALIZED(@"无法访问应用支持目录");
        case ErrorCode::SettingsMissing:
            return OPA_LOCALIZED(@"尚未创建设置文件");
        case ErrorCode::InvalidSettings:
            return OPA_LOCALIZED(@"settings.ini 内容无效");
        case ErrorCode::SettingsIo:
            return OPA_LOCALIZED(@"无法读取或写入 settings.ini");
        case ErrorCode::StartupRegistration:
            return OPA_LOCALIZED(@"无法更新登录项");
        case ErrorCode::CredentialMissing:
            return OPA_LOCALIZED(@"尚未保存密码");
        case ErrorCode::CredentialRiskAcknowledgementRequired:
            return OPA_LOCALIZED(@"请先确认明文密码存储风险");
        case ErrorCode::AmbiguousTargets:
            return OPA_LOCALIZED(@"检测到多个或歧义密码框，已停止");
        case ErrorCode::UnsupportedPasswordField:
            return OPA_LOCALIZED(@"检测到不受支持的密码窗口");
        case ErrorCode::UnlockTimeout:
            return OPA_LOCALIZED(@"等待主锁定窗口超时");
        case ErrorCode::Cancelled:
            return OPA_LOCALIZED(@"操作已取消");
        case ErrorCode::TargetRevalidationFailed:
        case ErrorCode::TargetChanged:
            return OPA_LOCALIZED(@"目标在写入前发生变化");
        case ErrorCode::CredentialEncoding:
        case ErrorCode::CredentialWrite:
            return OPA_LOCALIZED(@"无法安全写入密码");
        case ErrorCode::SubmitFailed:
            return OPA_LOCALIZED(@"无法安全提交密码");
        case ErrorCode::UnlockNotConfirmed:
            return OPA_LOCALIZED(@"已提交密码，但未确认解锁成功");
        case ErrorCode::PlatformInitialization:
            return OPA_LOCALIZED(@"macOS 平台能力初始化失败");
        case ErrorCode::PermissionRequired:
            return OPA_LOCALIZED(@"需要辅助功能权限");
        case ErrorCode::UnsupportedPlatform:
            return OPA_LOCALIZED(@"当前 macOS 版本不受支持");
        case ErrorCode::Internal:
            return OPA_LOCALIZED(@"内部错误");
    }
    return OPA_LOCALIZED(@"未知错误");
}

NSString* OutcomeText(const opa::domain::UnlockOutcome outcome) {
    switch (outcome) {
        case opa::domain::UnlockOutcome::Unlocked:
            return OPA_LOCALIZED(@"已成功解锁 1Password");
        case opa::domain::UnlockOutcome::AlreadyUnlocked:
            return OPA_LOCALIZED(@"1Password 已经解锁");
        case opa::domain::UnlockOutcome::AlreadyRunning:
            return OPA_LOCALIZED(@"已有一个解锁操作正在运行");
    }
    return OPA_LOCALIZED(@"解锁操作已完成");
}

NSString* LastResultText(const std::string_view status) {
    if (status.empty()) {
        return OPA_LOCALIZED(@"暂无");
    }
    if (status == "unlock_success") {
        return OPA_LOCALIZED(@"已成功解锁 1Password");
    }
    if (status == "already_unlocked") {
        return OPA_LOCALIZED(@"1Password 已经解锁");
    }
    if (status == "already_running") {
        return OPA_LOCALIZED(@"已有一个解锁操作正在运行");
    }
    if (status == "credential_missing") {
        return OPA_LOCALIZED(@"尚未保存密码");
    }
    if (status == "plaintext_risk_acknowledgement_required") {
        return OPA_LOCALIZED(@"请先确认明文密码存储风险");
    }
    if (status == "permission_required") {
        return OPA_LOCALIZED(@"需要辅助功能权限");
    }
    if (status == "ambiguous_password_fields") {
        return OPA_LOCALIZED(@"检测到多个或歧义密码框，已停止");
    }
    if (status == "password_field_unsupported") {
        return OPA_LOCALIZED(@"检测到不受支持的密码窗口");
    }
    if (status == "timeout_no_password_field") {
        return OPA_LOCALIZED(@"等待主锁定窗口超时");
    }
    if (status == "cancelled") {
        return OPA_LOCALIZED(@"操作已取消");
    }
    if (status == "target_revalidation_failed" ||
        status == "target_changed_before_write") {
        return OPA_LOCALIZED(@"目标在写入前发生变化");
    }
    if (status == "set_value_failed_UIAutomation" ||
        status == "set_value_failed_CredentialEncoding") {
        return OPA_LOCALIZED(@"无法安全写入密码");
    }
    if (status == "submit_failed") {
        return OPA_LOCALIZED(@"无法安全提交密码");
    }
    if (status == "unlock_not_confirmed") {
        return OPA_LOCALIZED(@"已提交密码，但未确认解锁成功");
    }
    if (status == "settings_saved") {
        return OPA_LOCALIZED(@"设置已保存");
    }
    if (status == "settings_missing") {
        return OPA_LOCALIZED(@"尚未创建设置文件");
    }
    if (status == "settings_invalid" || status == "settings_unusable") {
        return OPA_LOCALIZED(@"settings.ini 内容无效");
    }
    if (status == "startup_repaired") {
        return OPA_LOCALIZED(@"登录项已修复");
    }
    if (status == "startup_disabled") {
        return OPA_LOCALIZED(@"登录启动已关闭");
    }
    if (status == "startup_settings_unavailable") {
        return OPA_LOCALIZED(@"登录启动设置不可用");
    }
    if (status == "shutdown_timeout") {
        return OPA_LOCALIZED(@"退出时后台操作未在 2 秒内结束");
    }
    if (status == "invalid_command" || status == "setup_requires_gui") {
        return OPA_LOCALIZED(@"命令或设置无效");
    }
    if (status == "probe_not_running") {
        return OPA_LOCALIZED(@"未检测到可信的 1Password");
    }
    if (status == "probe_locked" ||
        status == "probe_locked_temporarily_unavailable") {
        return OPA_LOCALIZED(@"1Password 已锁定");
    }
    if (status == "probe_unlocked") {
        return OPA_LOCALIZED(@"1Password 已解锁");
    }
    if (status == "probe_unsupported") {
        return OPA_LOCALIZED(@"检测到不受支持的窗口");
    }
    if (status.starts_with("probe_indeterminate_")) {
        return OPA_LOCALIZED(@"暂时无法确定 1Password 状态");
    }
    if (status.starts_with("probe_verified_")) {
        return OPA_LOCALIZED(@"状态检测已完成");
    }
    if (status.starts_with("fatal_")) {
        return OPA_LOCALIZED(@"操作失败（可查看诊断详情）");
    }
    return [NSString stringWithFormat:OPA_LOCALIZED(@"未识别的结果：%@"),
                                      FromUtf8(status)];
}

NSString* OverviewTitle(const opa::management::OverviewCondition condition) {
    using opa::management::OverviewCondition;
    switch (condition) {
        case OverviewCondition::SettingsUnavailable:
            return OPA_LOCALIZED(@"设置不可用");
        case OverviewCondition::CredentialMissing:
            return OPA_LOCALIZED(@"请先保存密码");
        case OverviewCondition::FirstAuthorizationRequired:
            return OPA_LOCALIZED(@"需要首次辅助功能授权");
        case OverviewCondition::PermissionRecoveryRequired:
            return OPA_LOCALIZED(@"需要修复辅助功能权限");
        case OverviewCondition::StartupDrift:
            return OPA_LOCALIZED(@"登录项与设置不一致");
        case OverviewCondition::StartupInspectionFailed:
            return OPA_LOCALIZED(@"无法检查登录项");
        case OverviewCondition::UnlockRunning:
            return OPA_LOCALIZED(@"正在尝试解锁");
        case OverviewCondition::UnlockCancelling:
            return OPA_LOCALIZED(@"正在取消解锁");
        case OverviewCondition::UnsupportedTarget:
            return OPA_LOCALIZED(@"当前 1Password 窗口不受支持");
        case OverviewCondition::IndeterminateTarget:
            return OPA_LOCALIZED(@"暂时无法确定 1Password 状态");
        case OverviewCondition::NotRunningOrLocked:
            return OPA_LOCALIZED(@"1Password 尚未就绪");
        case OverviewCondition::Ready:
            return OPA_LOCALIZED(@"自动解锁已就绪");
    }
    return OPA_LOCALIZED(@"自动解锁状态");
}

NSString* OverviewDetail(const opa::management::OverviewCondition condition) {
    using opa::management::OverviewCondition;
    switch (condition) {
        case OverviewCondition::SettingsUnavailable:
            return OPA_LOCALIZED(@"请检查设置文件并重新加载。");
        case OverviewCondition::CredentialMissing:
            return OPA_LOCALIZED(@"保存后才能执行自动解锁。");
        case OverviewCondition::FirstAuthorizationRequired:
            return OPA_LOCALIZED(@"授予辅助功能权限后，应用才会识别 1Password 锁定窗口。");
        case OverviewCondition::PermissionRecoveryRequired:
            return OPA_LOCALIZED(@"请删除旧的授权条目，再从系统设置重新添加此应用。");
        case OverviewCondition::StartupDrift:
            return OPA_LOCALIZED(@"可以按当前设置修复登录项。");
        case OverviewCondition::StartupInspectionFailed:
            return OPA_LOCALIZED(@"系统没有返回可靠的登录项状态。");
        case OverviewCondition::UnlockRunning:
            return OPA_LOCALIZED(@"后台操作完成后会更新结果。");
        case OverviewCondition::UnlockCancelling:
            return OPA_LOCALIZED(@"正在等待后台操作收尾。");
        case OverviewCondition::UnsupportedTarget:
            return OPA_LOCALIZED(@"只会向经过验证的官方主锁定窗口提交密码。");
        case OverviewCondition::IndeterminateTarget:
            return OPA_LOCALIZED(@"应用拒绝在目标不明确时提交密码。");
        case OverviewCondition::NotRunningOrLocked:
            return OPA_LOCALIZED(@"启动并锁定 1Password 后，可以执行手动测试。");
        case OverviewCondition::Ready:
            return OPA_LOCALIZED(@"可以运行手动解锁测试。");
    }
    return OPA_LOCALIZED(@"查看当前就绪状态与下一个可执行操作。");
}

NSString* CurrentStateTitle(const std::optional<opa::domain::CurrentState>& state) {
    if (!state) {
        return OPA_LOCALIZED(@"状态尚未读取");
    }
    switch (*state) {
        case opa::domain::CurrentState::NotRunning:
            return OPA_LOCALIZED(@"未检测到可信的 1Password");
        case opa::domain::CurrentState::Locked:
            return OPA_LOCALIZED(@"1Password 已锁定");
        case opa::domain::CurrentState::Unlocked:
            return OPA_LOCALIZED(@"1Password 已解锁");
        case opa::domain::CurrentState::Unsupported:
            return OPA_LOCALIZED(@"检测到不受支持的窗口");
        case opa::domain::CurrentState::Indeterminate:
            return OPA_LOCALIZED(@"无法确定 1Password 状态");
    }
    return OPA_LOCALIZED(@"状态未知");
}

OPAFrontendDestination DestinationValue(
    const opa::management::ManagementDestination destination) {
    using opa::management::ManagementDestination;
    switch (destination) {
        case ManagementDestination::AutomaticUnlock:
            return OPAFrontendDestinationAutomaticUnlock;
        case ManagementDestination::ResidentMode:
            return OPAFrontendDestinationResidentMode;
        case ManagementDestination::Diagnostics:
            return OPAFrontendDestinationDiagnostics;
        case ManagementDestination::Overview:
            return OPAFrontendDestinationOverview;
    }
    return OPAFrontendDestinationOverview;
}

OPAFrontendDraftPhase DraftPhaseValue(const opa::management::DraftPhase phase) {
    using opa::management::DraftPhase;
    switch (phase) {
        case DraftPhase::Dirty:
            return OPAFrontendDraftPhaseDirty;
        case DraftPhase::Invalid:
            return OPAFrontendDraftPhaseInvalid;
        case DraftPhase::Saving:
            return OPAFrontendDraftPhaseSaving;
        case DraftPhase::Saved:
            return OPAFrontendDraftPhaseSaved;
        case DraftPhase::Clean:
            return OPAFrontendDraftPhaseClean;
    }
    return OPAFrontendDraftPhaseClean;
}

OPAFrontendClosePreference ClosePreferenceValue(
    const opa::domain::ClosePreference preference) {
    switch (preference) {
        case opa::domain::ClosePreference::Exit:
            return OPAFrontendClosePreferenceExit;
        case opa::domain::ClosePreference::Resident:
            return OPAFrontendClosePreferenceResident;
        case opa::domain::ClosePreference::Ask:
            return OPAFrontendClosePreferenceAsk;
    }
    return OPAFrontendClosePreferenceAsk;
}

opa::domain::ClosePreference ClosePreferenceFrom(
    const OPAFrontendClosePreference preference) {
    switch (preference) {
        case OPAFrontendClosePreferenceExit:
            return opa::domain::ClosePreference::Exit;
        case OPAFrontendClosePreferenceResident:
            return opa::domain::ClosePreference::Resident;
        case OPAFrontendClosePreferenceAsk:
            return opa::domain::ClosePreference::Ask;
    }
    return opa::domain::ClosePreference::Ask;
}

OPAFrontendCloseDisposition CloseDispositionValue(
    const opa::management::CloseDisposition disposition) {
    switch (disposition) {
        case opa::management::CloseDisposition::Exit:
            return OPAFrontendCloseDispositionExit;
        case opa::management::CloseDisposition::Resident:
            return OPAFrontendCloseDispositionResident;
        case opa::management::CloseDisposition::Ask:
            return OPAFrontendCloseDispositionAsk;
    }
    return OPAFrontendCloseDispositionAsk;
}

}  // namespace

@implementation OPAFrontendSnapshot

- (instancetype)init {
    self = [super init];
    if (self != nil) {
        _overviewTitle = OPA_LOCALIZED(@"自动解锁状态");
        _overviewDetail = OPA_LOCALIZED(@"查看当前就绪状态与下一个可执行操作。");
        _currentStateTitle = OPA_LOCALIZED(@"状态尚未读取");
        _lastResult = OPA_LOCALIZED(@"暂无");
        _lastError = @"";
        _startupDiagnostic = @"";
        _displayVersion = OPACanonicalDisplayVersion();
        _draftValid = YES;
        _startupAvailable = YES;
        _closePreference = OPAFrontendClosePreferenceAsk;
        _loginDelaySeconds = 20;
        _unlockTimeoutSeconds = 90;
    }
    return self;
}

- (id)copyWithZone:(NSZone*)zone {
    static_cast<void>(zone);
    OPAFrontendSnapshot* copy = [[OPAFrontendSnapshot alloc] init];
    copy.destination = self.destination;
    copy.draftPhase = self.draftPhase;
    copy.closePreference = self.closePreference;
    copy.overviewTitle = self.overviewTitle;
    copy.overviewDetail = self.overviewDetail;
    copy.currentStateTitle = self.currentStateTitle;
    copy.lastResult = self.lastResult;
    copy.lastError = self.lastError;
    copy.startupDiagnostic = self.startupDiagnostic;
    copy.displayVersion = self.displayVersion;
    copy.settingsExist = self.settingsExist;
    copy.settingsUsable = self.settingsUsable;
    copy.savedCredentialPresent = self.savedCredentialPresent;
    copy.dirty = self.dirty;
    copy.draftValid = self.draftValid;
    copy.startupInspected = self.startupInspected;
    copy.startupAvailable = self.startupAvailable;
    copy.startupDesired = self.startupDesired;
    copy.startupPresent = self.startupPresent;
    copy.startupMatches = self.startupMatches;
    copy.accessibilityGranted = self.accessibilityGranted;
    copy.accessibilityRecoveryRequired = self.accessibilityRecoveryRequired;
    copy.accessibilityFirstAuthorizationRequired =
        self.accessibilityFirstAuthorizationRequired;
    copy.probeRunning = self.probeRunning;
    copy.unlockRunning = self.unlockRunning;
    copy.unlockCancelling = self.unlockCancelling;
    copy.compatibilityAdvisoryVisible = self.compatibilityAdvisoryVisible;
    copy.uiSmokeTestMode = self.uiSmokeTestMode;
    copy.plaintextRiskAcknowledged = self.plaintextRiskAcknowledged;
    copy.loginUnlock = self.loginUnlock;
    copy.residentStartup = self.residentStartup;
    copy.loginDelaySeconds = self.loginDelaySeconds;
    copy.unlockTimeoutSeconds = self.unlockTimeoutSeconds;
    return copy;
}

@end

@implementation OPAFrontendUninstallResult

- (instancetype)init {
    self = [super init];
    if (self != nil) {
        _summary = @"";
    }
    return self;
}

@end

@interface OPAFrontendBridge ()

- (BOOL)startUnlockWithOrigin:(opa::management::ManagementUnlockOrigin)origin
             exitWhenComplete:(BOOL)exitWhenComplete;

@end

@implementation OPAFrontendBridge {
    std::unique_ptr<opa::macos::MacApplicationRuntime> _runtime;
    std::function<void()> _shutdownTimeoutRecorder;
    BOOL _draftReplacesCredential;
}

- (instancetype)initWithFocusPassword:(const BOOL)focusPassword {
    self = [super init];
    if (self != nil) {
        _runtime = std::make_unique<opa::macos::MacApplicationRuntime>();
        _shutdownTimeoutRecorder = _runtime->makeShutdownTimeoutRecorder();
        __weak OPAFrontendBridge* weakSelf = self;
        _runtime->session().setEffectSink(
            [weakSelf](opa::management::ManagementEffect effect) {
                OPAFrontendBridge* strongSelf = weakSelf;
                if (strongSelf == nil) {
                    return;
                }
                [strongSelf refreshSnapshot];
                const auto* unlock =
                    std::get_if<opa::management::UnlockCompletedEffect>(&effect);
                if (unlock == nullptr) {
                    return;
                }
                const BOOL succeeded = unlock->result.has_value() ? YES : NO;
                const NSInteger exitCode = unlock->result
                    ? opa::cli::ExitCode(*unlock->result)
                    : opa::cli::ExitCode(unlock->result.error().code);
                NSString* message = unlock->result
                    ? OutcomeText(*unlock->result)
                    : ErrorText(unlock->result.error().code);
                OPAFrontendUnlockDidCompleteHandler handler =
                    strongSelf.unlockDidComplete;
                if (handler != nil) {
                    handler(
                        succeeded,
                        exitCode,
                        unlock->origin ==
                            opa::management::ManagementUnlockOrigin::LoginStartup,
                        unlock->origin ==
                            opa::management::ManagementUnlockOrigin::ResidentSurface,
                        unlock->exitWhenComplete,
                        message);
                }
            });
        static_cast<void>(_runtime->lifecycle().configureHidden());
        _runtime->session().enter(
            focusPassword
                ? opa::management::ManagementEntryIntent::SetupCommand
                : opa::management::ManagementEntryIntent::ManualOpen);
    }
    return self;
}

- (void)dealloc {
    if (_runtime != nullptr) {
        _runtime->beginOperationShutdown({});
    }
}

- (void)emitSnapshot {
    OPAFrontendStateDidChangeHandler handler = self.stateDidChange;
    if (handler != nil) {
        handler([self makeSnapshot]);
    }
}

- (OPAFrontendSnapshot*)snapshot {
    return [self makeSnapshot];
}

- (OPAFrontendSnapshot*)makeSnapshot {
    OPAFrontendSnapshot* result = [[OPAFrontendSnapshot alloc] init];
    if (_runtime == nullptr) {
        result.lastError = OPA_LOCALIZED(@"macOS 平台能力初始化失败");
        return result;
    }

    const opa::management::ManagementSession& session = _runtime->session();
    const opa::management::ManagementPresentation presentation =
        session.presentation();
    const opa::management::ManagementPresentationState& state = session.state();
    const opa::management::ManagementViewState viewState = session.viewState();

    result.destination = DestinationValue(presentation.destination);
    result.draftPhase = DraftPhaseValue(presentation.draftPhase);
    result.closePreference = ClosePreferenceValue(state.savedSettings.closePreference);
    result.overviewTitle = OverviewTitle(presentation.overview);
    result.overviewDetail = OverviewDetail(presentation.overview);
    result.currentStateTitle = CurrentStateTitle(presentation.currentState);
    result.lastResult = LastResultText(state.lastResult);
    result.startupDiagnostic = state.startup.diagnostic.empty()
        ? @""
        : FromUtf8(state.startup.diagnostic);
    result.displayVersion = OPACanonicalDisplayVersion();
    result.settingsExist = viewState.settingsExist;
    result.settingsUsable = viewState.settingsUsable;
    result.savedCredentialPresent = viewState.savedCredentialPresent;
    result.dirty = viewState.dirty;
    result.draftValid = viewState.draftValid;
    result.startupInspected = viewState.startupInspected;
    result.startupAvailable = viewState.startupAvailable;
    result.startupDesired = viewState.startupDesired;
    result.startupPresent = viewState.startupPresent;
    result.startupMatches = viewState.startupMatches;
    result.probeRunning = viewState.probeRunning;
    result.unlockRunning = viewState.unlockRunning;
    result.unlockCancelling = viewState.unlockCancelling;
    result.loginUnlock = state.draftSettings.loginUnlock;
    result.residentStartup = state.draftSettings.residentStartup;
    result.loginDelaySeconds = state.draftSettings.loginDelaySeconds;
    result.unlockTimeoutSeconds = state.draftSettings.unlockTimeoutSeconds;

    switch (state.accessibility) {
        case opa::management::AccessibilityReadiness::Granted:
            result.accessibilityGranted = YES;
            break;
        case opa::management::AccessibilityReadiness::RecoveryRequired:
            result.accessibilityRecoveryRequired = YES;
            break;
        case opa::management::AccessibilityReadiness::FirstAuthorizationRequired:
            result.accessibilityFirstAuthorizationRequired = YES;
            break;
        case opa::management::AccessibilityReadiness::NotApplicable:
            break;
    }

    if (state.lastError) {
        result.lastError = ErrorText(state.lastError->code);
        if (!state.lastError->diagnostic.empty()) {
            result.lastError = [NSString stringWithFormat:
                OPA_LOCALIZED(@"%@ (%@)"), result.lastError,
                FromUtf8(state.lastError->diagnostic)];
        }
    }
    result.compatibilityAdvisoryVisible =
        opa::macos::RequiresMacOSCompatibilityAdvisory();
    result.uiSmokeTestMode = opa::macos::IsMacUiSmokeTestMode();
    const auto plaintextRisk = opa::macos::PlaintextRiskAcknowledged(
        _runtime->storageLocations().plaintextRiskAcknowledgementFile);
    result.plaintextRiskAcknowledged =
        plaintextRisk && *plaintextRisk ? YES : NO;
    if (!plaintextRisk && result.lastError.length == 0) {
        result.lastError = OPA_LOCALIZED(@"无法读取明文存储风险确认状态");
    }
    return result;
}

- (void)refreshSnapshot {
    if (_runtime == nullptr) {
        [self emitSnapshot];
        return;
    }
    [self emitSnapshot];
}

- (void)load {
    if (_runtime != nullptr) {
        static_cast<void>(_runtime->session().load());
        static_cast<void>(_runtime->observeAccessibility());
    }
    [self emitSnapshot];
}

- (void)refresh {
    if (_runtime != nullptr) {
        static_cast<void>(_runtime->observeAccessibility());
        static_cast<void>(_runtime->session().refreshStartup());
    }
    [self emitSnapshot];
}

- (void)selectDestination:(const OPAFrontendDestination)destination {
    if (_runtime == nullptr) {
        return;
    }
    using opa::management::ManagementDestination;
    const ManagementDestination mapped =
        destination == OPAFrontendDestinationAutomaticUnlock
            ? ManagementDestination::AutomaticUnlock
            : destination == OPAFrontendDestinationResidentMode
                ? ManagementDestination::ResidentMode
                : destination == OPAFrontendDestinationDiagnostics
                    ? ManagementDestination::Diagnostics
                    : ManagementDestination::Overview;
    _runtime->session().selectDestination(mapped);
    [self emitSnapshot];
}

- (void)startProbe {
    if (_runtime != nullptr) {
        static_cast<void>(_runtime->session().startProbe());
        [self emitSnapshot];
    }
}

- (void)startUnlock {
    static_cast<void>([self
        startUnlockWithOrigin:
            opa::management::ManagementUnlockOrigin::ManagementWindow
             exitWhenComplete:NO]);
}

- (void)startResidentUnlock {
    static_cast<void>([self
        startUnlockWithOrigin:
            opa::management::ManagementUnlockOrigin::ResidentSurface
             exitWhenComplete:NO]);
}

- (BOOL)startLoginUnlockAndExitWhenComplete:(const BOOL)exitWhenComplete {
    return [self
        startUnlockWithOrigin:
            opa::management::ManagementUnlockOrigin::LoginStartup
             exitWhenComplete:exitWhenComplete];
}

- (BOOL)startUnlockWithOrigin:(const opa::management::ManagementUnlockOrigin)origin
             exitWhenComplete:(const BOOL)exitWhenComplete {
    if (_runtime == nullptr || opa::macos::IsMacUiSmokeTestMode()) {
        return NO;
    }
    const auto acknowledged = opa::macos::PlaintextRiskAcknowledged(
        _runtime->storageLocations().plaintextRiskAcknowledgementFile);
    if (!acknowledged || !*acknowledged) {
        static_cast<void>(_runtime->session().recordLastResult(
            "plaintext_risk_acknowledgement_required"));
        [self emitSnapshot];
        return NO;
    }
    const auto& settings = _runtime->session().state().savedSettings;
    opa::management::ManagementUnlockRequest request;
    request.origin = origin;
    request.exitWhenComplete = exitWhenComplete;
    request.timeoutOverride = std::chrono::seconds(settings.unlockTimeoutSeconds);
    const BOOL started = _runtime->session().startUnlock(request) ? YES : NO;
    [self emitSnapshot];
    return started;
}

- (void)cancelUnlock {
    if (_runtime != nullptr) {
        _runtime->session().cancelUnlock();
        [self emitSnapshot];
    }
}

- (void)updateDraftWithPassword:(NSString*)password
           passwordConfirmation:(NSString*)passwordConfirmation
              replaceCredential:(const BOOL)replaceCredential
                    loginUnlock:(const BOOL)loginUnlock
                residentStartup:(const BOOL)residentStartup
              loginDelaySeconds:(const NSInteger)loginDelaySeconds
           unlockTimeoutSeconds:(const NSInteger)unlockTimeoutSeconds
                closePreference:(const OPAFrontendClosePreference)closePreference {
    if (_runtime == nullptr) {
        return;
    }
    const opa::management::ManagementPresentationState& state =
        _runtime->session().state();
    opa::domain::AppSettings settings = state.savedSettings;
    std::string passwordValue;
    std::string confirmationValue;
    BOOL confirmationValid = YES;
    if (replaceCredential) {
        passwordValue = ToUtf8(password);
        confirmationValue = ToUtf8(passwordConfirmation);
        confirmationValid = !passwordValue.empty() &&
            passwordValue == confirmationValue;
        settings.password = passwordValue;
    }
    settings.loginUnlock = loginUnlock;
    settings.residentStartup = residentStartup;
    settings.loginDelaySeconds = static_cast<int>(std::clamp<NSInteger>(
        loginDelaySeconds,
        opa::domain::kMinimumLoginDelaySeconds,
        opa::domain::kMaximumLoginDelaySeconds));
    settings.unlockTimeoutSeconds = static_cast<int>(std::clamp<NSInteger>(
        unlockTimeoutSeconds,
        opa::domain::kMinimumUnlockTimeoutSeconds,
        opa::domain::kMaximumUnlockTimeoutSeconds));
    settings.closePreference = ClosePreferenceFrom(closePreference);
    _draftReplacesCredential = replaceCredential;
    _runtime->session().updateDraft(std::move(settings));
    if (!confirmationValid) {
        _runtime->session().markDraftInvalid();
    }
    WipeString(passwordValue);
    WipeString(confirmationValue);
    [self emitSnapshot];
}

- (BOOL)saveDraft {
    if (_runtime == nullptr || !_runtime->session().state().draftValid) {
        [self emitSnapshot];
        return NO;
    }
    const auto acknowledged = opa::macos::PlaintextRiskAcknowledged(
        _runtime->storageLocations().plaintextRiskAcknowledgementFile);
    if (!acknowledged || (_draftReplacesCredential && !*acknowledged)) {
        [self emitSnapshot];
        return NO;
    }
    opa::domain::AppSettings settings =
        _runtime->session().state().draftSettings;
    if ((!settings.password.empty() || settings.loginUnlock) &&
        !*acknowledged) {
        WipeString(settings.password);
        [self emitSnapshot];
        return NO;
    }
    settings.plaintextRiskAcknowledged = *acknowledged;
    const BOOL saved = _runtime->session().saveAndApply(settings).has_value()
        ? YES
        : NO;
    WipeString(settings.password);
    if (saved) {
        _draftReplacesCredential = NO;
    }
    [self emitSnapshot];
    return saved;
}

- (void)discardDraft {
    if (_runtime != nullptr) {
        _draftReplacesCredential = NO;
        _runtime->session().discardDraft();
        [self emitSnapshot];
    }
}

- (void)saveWithPassword:(NSString*)password
       replaceCredential:(const BOOL)replaceCredential
             loginUnlock:(const BOOL)loginUnlock
         residentStartup:(const BOOL)residentStartup
       loginDelaySeconds:(const NSInteger)loginDelaySeconds
    unlockTimeoutSeconds:(const NSInteger)unlockTimeoutSeconds
         closePreference:(const OPAFrontendClosePreference)closePreference {
    [self updateDraftWithPassword:password
             passwordConfirmation:password
                replaceCredential:replaceCredential
                      loginUnlock:loginUnlock
                  residentStartup:residentStartup
                loginDelaySeconds:loginDelaySeconds
             unlockTimeoutSeconds:unlockTimeoutSeconds
                  closePreference:closePreference];
    static_cast<void>([self saveDraft]);
}

- (void)clearCredential {
    if (_runtime == nullptr) {
        return;
    }
    opa::domain::AppSettings settings =
        _runtime->session().state().draftSettings;
    WipeString(settings.password);
    settings.loginUnlock = false;
    _draftReplacesCredential = NO;
    _runtime->session().updateDraft(settings);
    static_cast<void>([self saveDraft]);
}

- (void)resetSettings {
    if (_runtime != nullptr) {
        static_cast<void>(_runtime->session().resetSettings());
        [self emitSnapshot];
    }
}

- (void)repairStartup {
    if (_runtime != nullptr) {
        static_cast<void>(_runtime->session().repairStartup());
        [self emitSnapshot];
    }
}

- (BOOL)acknowledgePlaintextRisk {
    if (_runtime == nullptr) {
        return NO;
    }
    const BOOL recorded = opa::macos::RecordPlaintextRiskAcknowledgement(
        _runtime->storageLocations().plaintextRiskAcknowledgementFile)
                                  .has_value()
        ? YES
        : NO;
    if (recorded) {
        const auto state = _runtime->session().state();
        if (state.settingsUsable) {
            opa::domain::AppSettings saved = state.savedSettings;
            opa::domain::AppSettings draft = state.draftSettings;
            const bool draftWasValid = state.draftValid;
            saved.plaintextRiskAcknowledged = true;
            draft.plaintextRiskAcknowledged = true;
            _runtime->session().loadSettings(
                opa::application::StoredSettings{
                    std::move(saved), state.settingsExist});
            _runtime->session().updateDraft(std::move(draft));
            if (!draftWasValid) {
                _runtime->session().markDraftInvalid();
            }
        }
    }
    [self emitSnapshot];
    return recorded;
}

- (OPAFrontendUninstallResult*)prepareUninstallRetainingData:
    (const BOOL)retainData {
    OPAFrontendUninstallResult* result =
        [[OPAFrontendUninstallResult alloc] init];
    if (_runtime == nullptr) {
        result.summary = OPA_LOCALIZED(@"macOS 平台能力初始化失败，未更改任何设置。");
        return result;
    }
    const auto& state = _runtime->session().state();
    if (!opa::application::CanBeginUninstallPreparation(
            state.probeRunning, state.unlockRunning)) {
        result.summary = OPA_LOCALIZED(
            @"请等待当前操作完成，再准备卸载；未删除任何应用数据。");
        [self emitSnapshot];
        return result;
    }
    if (state.dirty) {
        result.summary = OPA_LOCALIZED(@"请先保存或放弃未保存的修改，再准备卸载。");
        return result;
    }

    // Invalidate any completion that races this main-thread boundary. The
    // operation host may finish cancellation later, but its generation is no
    // longer current and therefore cannot write Last Result after removal.
    _runtime->session().cancelAll();

    if (state.settingsExist && state.settingsUsable) {
        opa::domain::AppSettings settings = state.savedSettings;
        settings.loginUnlock = false;
        settings.residentStartup = false;
        _runtime->session().updateDraft(settings);
        const auto saved = _runtime->session().saveAndApply(settings);
        WipeString(settings.password);
        if (!opa::application::CanProceedWithUninstallAfterStartupReset(saved)) {
            result.summary = OPA_LOCALIZED(@"无法关闭登录启动行为；未删除任何应用数据。");
            [self emitSnapshot];
            return result;
        }
    } else {
        const auto disabled = _runtime->disableStartupForUninstall();
        if (!disabled) {
            result.summary = OPA_LOCALIZED(@"无法取消登录项；未删除任何应用数据。");
            [self emitSnapshot];
            return result;
        }
    }

    if (!opa::application::CanRetainApplicationDataAfterInvalidSettings(
            state.settingsExist, state.settingsUsable, retainData != NO)) {
        result.summary = OPA_LOCALIZED(
            @"已关闭登录项，但设置文件无法解析，无法安全保留应用数据；未删除任何应用数据。");
        [self emitSnapshot];
        return result;
    }

    auto removal = opa::macos::RemoveKnownApplicationData(
        _runtime->storageLocations().supportDirectory,
        retainData != NO);
    if (!removal) {
        result.summary = OPA_LOCALIZED(@"登录启动已关闭，但清理已知应用数据时失败；未知文件未被删除。");
        [self emitSnapshot];
        return result;
    }
    result.succeeded = YES;
    result.removedKnownFileCount = removal->removedKnownFiles;
    result.retainedKnownFileCount = removal->retainedKnownFiles;
    result.unknownEntryCount = removal->unknownEntries;
    if (retainData) {
        result.summary = OPA_LOCALIZED(@"已关闭登录后自动解锁与驻留启动，并保留 Vault Auto Unlock 应用数据。");
    } else if (removal->unknownEntries != 0) {
        result.summary = [NSString stringWithFormat:
            OPA_LOCALIZED(@"已关闭登录后自动解锁与驻留启动，并删除 %lu 个已知数据文件；检测到 %lu 个未知条目，已全部保留。"),
            static_cast<unsigned long>(removal->removedKnownFiles),
            static_cast<unsigned long>(removal->unknownEntries)];
    } else {
        result.summary = [NSString stringWithFormat:
            OPA_LOCALIZED(@"已关闭登录后自动解锁与驻留启动，并删除 %lu 个已知数据文件。"),
            static_cast<unsigned long>(removal->removedKnownFiles)];
    }
    _draftReplacesCredential = NO;
    [self emitSnapshot];
    return result;
}

- (void)requestAccessibilityAuthorization {
    if (_runtime != nullptr) {
        static_cast<void>(_runtime->requestInitialAccessibility());
        [self emitSnapshot];
    }
}

- (void)openAccessibilitySettings {
    if (opa::macos::IsMacUiSmokeTestMode()) {
        return;
    }
    NSURL* url = [NSURL URLWithString:
        @"x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility"];
    if (url != nil) {
        [[NSWorkspace sharedWorkspace] openURL:url];
    }
}

- (void)openStartupSettings {
    if (_runtime != nullptr) {
        _runtime->session().openStartupSystemSettings();
    }
}

- (void)openApplicationsFolder {
    if (opa::macos::IsMacUiSmokeTestMode()) {
        return;
    }
    NSURL* applications = [NSURL fileURLWithPath:@"/Applications"
                                      isDirectory:YES];
    [[NSWorkspace sharedWorkspace] openURL:applications];
}

- (void)requestPasswordFocus {
    if (_runtime == nullptr) {
        return;
    }
    _runtime->session().enter(
        opa::management::ManagementEntryIntent::SetupCommand);
    [self emitSnapshot];
    OPAFrontendPasswordFocusHandler handler = self.passwordFocusRequested;
    if (handler != nil) {
        handler();
    }
}

- (BOOL)recordLastResult:(NSString*)value {
    if (_runtime == nullptr) {
        return NO;
    }
    std::string code = ToUtf8(value);
    const BOOL recorded = _runtime->recordLastResult(code).has_value() ? YES : NO;
    WipeString(code);
    [self emitSnapshot];
    return recorded;
}

- (OPAFrontendCloseDisposition)decideCloseForDirectQuit:(const BOOL)directQuit
                                      selectedPreference:(const OPAFrontendClosePreference)selectedPreference
                                            hasSelection:(const BOOL)hasSelection
                                       rememberSelection:(const BOOL)rememberSelection {
    if (_runtime == nullptr) {
        return OPAFrontendCloseDispositionExit;
    }
    const std::optional<opa::domain::ClosePreference> selection = hasSelection
        ? std::optional<opa::domain::ClosePreference>(
              ClosePreferenceFrom(selectedPreference))
        : std::nullopt;
    const opa::management::CloseDecision decision =
        _runtime->session().decideClose(
            directQuit != NO,
            selection,
            rememberSelection != NO);
    [self emitSnapshot];
    return CloseDispositionValue(decision.disposition);
}

- (void)shutdown:(OPAFrontendShutdownCompletion)completion {
    if (_runtime == nullptr) {
        if (completion != nil) {
            completion();
        }
        return;
    }
    OPAFrontendShutdownCompletion completionCopy = [completion copy];
    _runtime->beginOperationShutdown([completionCopy] {
        if (completionCopy != nil) {
            completionCopy();
        }
    });
}

- (void)recordShutdownTimeout {
    if (_shutdownTimeoutRecorder) {
        _shutdownTimeoutRecorder();
    }
}

@end
