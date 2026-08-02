#include "platform/macos/management_window_macos.h"
#include "platform/macos/management_layout_macos.h"
#include "platform/macos/navigation_sidebar_macos.h"
#include "app/macos/application_runtime_macos.h"
#include "platform/macos/resident_surface_macos.h"

#include "application/launch/launch_plan.h"
#include "entrypoints/cli/cli_contract.h"
#include "management/management_session.h"
#include "platform/macos/accessibility_authorization_macos.h"
#include "platform/macos/settings_macos.h"

#import <AppKit/AppKit.h>
#import <CoreServices/CoreServices.h>
#import <UserNotifications/UserNotifications.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

namespace {

NSString* const kBundleIdentifier =
    @"com.ziruo.vaultautounlock";
NSString* const kShowNotification =
    @"com.ziruo.vaultautounlock.show";
NSString* const kResidentNotification =
    @"com.ziruo.vaultautounlock.resident";
NSString* const kStartupNotification =
    @"com.ziruo.vaultautounlock.startup";
NSString* const kFocusPasswordKey = @"focusPassword";

namespace text {

NSString* const kAppName = @"Vault Auto Unlock";
NSString* const kWindowTitle = @"Vault Auto Unlock";
NSString* const kMenuQuit = @"退出 Vault Auto Unlock";
NSString* const kMenuAbout = @"关于 Vault Auto Unlock";
NSString* const kMenuHide = @"隐藏 Vault Auto Unlock";
NSString* const kMenuWindow = @"窗口";
NSString* const kMenuClose = @"关闭窗口";
NSString* const kMenuMinimize = @"最小化";
NSString* const kMenuZoom = @"缩放";
NSString* const kMenuEnterFullScreen = @"进入全屏幕";

NSString* const kDestinationOverview = @"概览";
NSString* const kDestinationAutomaticUnlock = @"自动解锁";
NSString* const kDestinationResidentMode = @"驻留模式";
NSString* const kDestinationDiagnostics = @"诊断与维护";
NSString* const kOverviewSubtitle =
    @"查看当前就绪状态与下一个可执行操作。";
NSString* const kAutomaticSubtitle =
    @"管理 Automatic Unlock 使用的凭据与等待时间。";
NSString* const kResidentSubtitle =
    @"控制登录后的常驻方式与关闭 Management Window 的结果。";
NSString* const kDiagnosticsSubtitle =
    @"用于排查和恢复；普通使用不需要留在此页。";
NSString* const kThirdPartyNotice =
    @"独立第三方工具，与 1Password / AgileBits 无隶属关系。";
NSString* const kSettingsCurrent = @"设置已是最新";
NSString* const kUnsavedChanges = @"有未保存修改";
NSString* const kSavingSettings = @"正在保存设置…";
NSString* const kSettingsApplied = @"设置已保存并应用";
NSString* const kInvalidDraft = @"请先修正标记的设置";
NSString* const kDiscardChanges = @"放弃修改";
NSString* const kCredentialStatus = @"凭据与权限";
NSString* const kLoginBehaviorStatus = @"登录行为";
NSString* const kOnePasswordStatus = @"1Password";
NSString* const kAboutTool = @"关于此工具";
NSString* const kFirstConfiguration = @"完成自动解锁设置";
NSString* const kFirstConfigurationDetail =
    @"进度由真实保存状态决定，可以随时离开并返回。";

NSString* const kSectionState = @"当前状态";
NSString* const kSectionCredential = @"密码";
NSString* const kSectionStartup = @"登录与常驻";
NSString* const kSectionPreferences = @"窗口偏好";
NSString* const kSectionActions = @"操作";
NSString* const kStateReading = @"正在读取状态…";
NSString* const kStateRunning = @"正在尝试解锁 1Password…";
NSString* const kStateCancelling = @"正在取消操作…";
NSString* const kStateNotRunning = @"未检测到可信的 1Password";
NSString* const kStateUnlocked = @"1Password 已运行，当前已解锁";
NSString* const kStateSupported =
    @"发现受支持的主锁定窗口，可以尝试解锁";
NSString* const kStateUnsupported =
    @"检测到密码框，但当前窗口不受支持";
NSString* const kStateAmbiguous =
    @"检测到多个或歧义窗口，已拒绝提交密码";
NSString* const kStateIndeterminate =
    @"1Password 已运行，当前状态无法确定";
NSString* const kStatePermission =
    @"需要“辅助功能”权限才能识别 1Password 锁定窗口。";
NSString* const kFirstAuthorizationButton =
    @"授予辅助功能权限并打开系统设置…";
NSString* const kPermissionRecoveryButton =
    @"修复辅助功能权限并打开系统设置…";
NSString* const kPermissionGranted = @"辅助功能权限已授予。";
NSString* const kFirstAuthorizationMissing =
    @"尚未授予辅助功能权限；自动解锁不会提交密码。";
NSString* const kPermissionRecoveryInstructions =
    @"辅助功能权限已失效。请在“系统设置 → 隐私与安全性 → "
     "辅助功能”中：\n"
     "1. 若列表中存在旧的 OnePasswordAutoUnlock，先删除；\n"
     "2. 点击“+”，重新添加 "
     "/Applications/Vault Auto Unlock.app。";
NSString* const kLastResultPrefix = @"最近结果：%@";
NSString* const kLastResultNone = @"暂无";
NSString* const kLastResultUnavailable = @"暂不可用（读取或保存失败）";
NSString* const kStartupPrefix = @"登录项：%@";
NSString* const kStartupEnabled = @"已启用";
NSString* const kStartupDisabled = @"未注册";
NSString* const kStartupApproval = @"等待用户批准";
NSString* const kStartupDrift = @"与当前设置不一致";
NSString* const kTechnicalShow = @"显示诊断详情";
NSString* const kTechnicalHide = @"隐藏诊断详情";
NSString* const kTechnicalFormat =
    @"可信进程：%d\n可见窗口：%d\n密码框：%d\n受支持锁定窗口：%d\n"
     "提交控件：%d\n登录项诊断：%@\n辅助功能历史诊断：%@\n"
     "最近错误：%@";
NSString* const kNoDiagnostic = @"无";

NSString* const kPassword = @"1Password 账户密码";
NSString* const kPasswordConfirm = @"再次输入";
NSString* const kShowPassword = @"显示密码";
NSString* const kClearPassword = @"清除";
NSString* const kPlaintextNotice =
    @"已保存的密码位于本地 Settings File，当前没有 "
     "Credential-at-Rest Protection。";
NSString* const kLoginUnlock = @"登录后自动解锁";
NSString* const kResidentStartup = @"登录后驻留菜单栏";
NSString* const kLoginDelay = @"登录延迟（秒）";
NSString* const kUnlockTimeout = @"解锁超时（秒）";
NSString* const kCloseBehavior = @"关闭管理窗口时";
NSString* const kCloseAsk = @"每次询问";
NSString* const kCloseExit = @"退出程序";
NSString* const kCloseResident = @"驻留菜单栏";

NSString* const kRefresh = @"刷新状态";
NSString* const kSaveApply = @"保存并应用";
NSString* const kUnlockNow = @"手动解锁测试";
NSString* const kCancel = @"取消";
NSString* const kRepairStartup = @"修复登录项";
NSString* const kOpenLoginSettings = @"打开“登录项”设置";
NSString* const kReload = @"重新加载设置";
NSString* const kOpenFolder = @"打开设置目录";
NSString* const kReset = @"重置损坏设置";

NSString* const kErrorTitle = @"操作未完成";
NSString* const kInfoTitle = @"Vault Auto Unlock";
NSString* const kSettingsSaved = @"设置已保存并应用。";
NSString* const kSettingsSavedStartupFailed =
    @"设置已保存，但登录项未能同步：%@";
NSString* const kPasswordMismatch = @"两次输入的密码不一致。";
NSString* const kInvalidSettings = @"当前设置无效：%@";
NSString* const kReloadQuestion =
    @"重新加载会放弃尚未保存的修改。是否继续？";
NSString* const kResetQuestion =
    @"这会重建 settings.ini，并清除密码和所有偏好。是否继续？";
NSString* const kResetDone = @"设置已重置。";
NSString* const kStartupRepaired = @"登录项已按当前设置修复。";
NSString* const kUnsavedTitle = @"有尚未保存的修改";
NSString* const kUnsavedMessage = @"退出或隐藏窗口前要如何处理？";
NSString* const kSave = @"保存并应用";
NSString* const kDiscard = @"放弃修改";
NSString* const kDoNotClose = @"取消";
NSString* const kCloseChoiceTitle = @"关闭管理窗口";
NSString* const kCloseChoiceMessage =
    @"请选择退出程序或只驻留在菜单栏。";
NSString* const kExit = @"退出程序";
NSString* const kResident = @"驻留菜单栏";
NSString* const kRememberChoice = @"记住我的选择";
NSString* const kNeedSaveFirst =
    @"请先保存并应用当前修改，再尝试解锁。";
NSString* const kNeedPassword = @"请先保存密码。";
NSString* const kCancelled = @"操作已取消";

NSString* const kNotificationUnlockDone = @"解锁操作完成";
NSString* const kNotificationUnlockFailed = @"自动解锁失败";
NSString* const kNotificationStartupUnavailable = @"自动解锁未启动";
NSString* const kNotificationNoSettings =
    @"设置不可用，请打开管理窗口检查。";
NSString* const kNotificationFirstAuthorization =
    @"请打开管理窗口完成首次辅助功能授权。";
NSString* const kNotificationPermissionRecovery =
    @"辅助功能权限已失效。请打开管理窗口，按提示删除旧条目并"
     "重新添加应用。";

}  // namespace text

void WipeString(std::string& value) noexcept {
    volatile char* data = value.empty() ? nullptr : value.data();
    for (std::size_t index = 0; index < value.size(); ++index) {
        data[index] = '\0';
    }
    value.clear();
}

[[nodiscard]] NSString* FromUtf8(const std::string_view value) {
    NSString* converted = [[NSString alloc]
        initWithBytes:value.data()
               length:value.size()
             encoding:NSUTF8StringEncoding];
    return converted != nil ? converted : @"";
}

[[nodiscard]] std::string ToUtf8(NSString* value) {
    if (value == nil) {
        return {};
    }
    const char* converted = value.UTF8String;
    return converted != nullptr ? std::string(converted) : std::string{};
}

[[nodiscard]] NSString* ErrorDescription(
    const opa::application::Error& error) {
    using opa::application::ErrorCode;
    switch (error.code) {
        case ErrorCode::StorageUnavailable:
            return @"无法访问应用支持目录";
        case ErrorCode::SettingsMissing:
            return @"尚未创建设置文件";
        case ErrorCode::InvalidSettings:
            return @"settings.ini 内容无效";
        case ErrorCode::SettingsIo:
            return @"无法读取或写入 settings.ini";
        case ErrorCode::StartupRegistration:
            return @"无法更新登录项";
        case ErrorCode::CredentialMissing:
            return @"尚未保存密码";
        case ErrorCode::CredentialRiskAcknowledgementRequired:
            return @"请先确认明文密码存储风险";
        case ErrorCode::AmbiguousTargets:
            return @"检测到多个或歧义密码框，已停止";
        case ErrorCode::UnsupportedPasswordField:
            return @"检测到不受支持的密码窗口";
        case ErrorCode::UnlockTimeout:
            return @"等待主锁定窗口超时";
        case ErrorCode::Cancelled:
            return text::kCancelled;
        case ErrorCode::TargetRevalidationFailed:
        case ErrorCode::TargetChanged:
            return @"密码框在输入前发生变化";
        case ErrorCode::CredentialEncoding:
        case ErrorCode::CredentialWrite:
            return @"无法安全写入密码";
        case ErrorCode::SubmitFailed:
            return @"无法安全提交密码";
        case ErrorCode::UnlockNotConfirmed:
            return @"已提交密码，但未确认解锁成功";
        case ErrorCode::PlatformInitialization:
            return @"macOS 平台能力初始化失败";
        case ErrorCode::PermissionRequired:
            return text::kStatePermission;
        case ErrorCode::UnsupportedPlatform:
            return @"当前 macOS 版本不受支持";
        case ErrorCode::Internal:
            return @"内部错误";
    }
    return @"未知错误";
}

[[nodiscard]] NSString* OutcomeDescription(
    const opa::domain::UnlockOutcome outcome) {
    switch (outcome) {
        case opa::domain::UnlockOutcome::Unlocked:
            return @"已成功解锁 1Password";
        case opa::domain::UnlockOutcome::AlreadyUnlocked:
            return @"1Password 已经解锁";
        case opa::domain::UnlockOutcome::AlreadyRunning:
            return @"已有一个解锁操作正在运行";
    }
    return @"解锁操作已完成";
}

[[nodiscard]] NSString* ProbeDescription(
    const opa::domain::UnlockObservation& observation) {
    using opa::domain::CurrentState;
    switch (observation.state) {
        case CurrentState::NotRunning:
            return text::kStateNotRunning;
        case CurrentState::Locked:
            return text::kStateSupported;
        case CurrentState::Unlocked:
            return text::kStateUnlocked;
        case CurrentState::Unsupported:
            return text::kStateUnsupported;
        case CurrentState::Indeterminate:
            return observation.indeterminateReason ==
                    opa::domain::IndeterminateReason::Ambiguous
                ? text::kStateAmbiguous
                : text::kStateIndeterminate;
    }
    return text::kStateIndeterminate;
}

[[nodiscard]] NSString* LocalizedStatus(
    const std::string_view status) {
    if (status.empty()) {
        return text::kLastResultNone;
    }
    if (status == "unlock_success") {
        return @"解锁成功";
    }
    if (status == "already_unlocked") {
        return @"1Password 已经解锁";
    }
    if (status == "already_running") {
        return @"已有解锁操作正在运行";
    }
    if (status == "credential_missing") {
        return @"尚未保存密码";
    }
    if (status == "permission_required") {
        return @"需要辅助功能权限";
    }
    if (status == "ambiguous_password_fields") {
        return @"检测到歧义密码框，已停止";
    }
    if (status == "password_field_unsupported") {
        return @"当前密码窗口不受支持";
    }
    if (status == "timeout_no_password_field") {
        return @"等待锁定窗口超时";
    }
    if (status == "cancelled") {
        return text::kCancelled;
    }
    if (status == "target_revalidation_failed" ||
        status == "target_changed_before_write") {
        return @"目标在写入前发生变化";
    }
    if (status == "set_value_failed_UIAutomation" ||
        status == "set_value_failed_CredentialEncoding") {
        return @"无法写入密码";
    }
    if (status == "submit_failed") {
        return @"无法安全提交密码";
    }
    if (status == "unlock_not_confirmed") {
        return @"未确认解锁成功";
    }
    if (status == "settings_saved") {
        return @"设置已保存";
    }
    if (status == "settings_missing") {
        return @"尚未创建 Settings File";
    }
    if (status == "startup_repaired") {
        return @"登录项已修复";
    }
    if (status == "startup_disabled") {
        return @"登录启动已关闭";
    }
    if (status == "startup_settings_unavailable") {
        return @"登录启动设置不可用";
    }
    if (status == "shutdown_timeout") {
        return @"退出时后台操作未在 2 秒内结束";
    }
    if (status == "invalid_command" ||
        status == "setup_requires_gui") {
        return @"命令或设置无效";
    }
    if (status == "probe_not_running") {
        return @"未检测到可信的 1Password";
    }
    if (status == "probe_locked" ||
        status == "probe_locked_temporarily_unavailable") {
        return @"1Password 当前已锁定";
    }
    if (status == "probe_unlocked") {
        return @"1Password 当前已解锁";
    }
    if (status == "probe_unsupported") {
        return @"当前 1Password 界面不受支持";
    }
    if (status.starts_with("probe_indeterminate_")) {
        return @"暂时无法确定 1Password 状态";
    }
    if (status.starts_with("probe_verified_")) {
        return @"状态检测已完成";
    }
    if (status.starts_with("fatal_") ||
        status == "settings_invalid") {
        return @"操作失败（可查看诊断详情）";
    }
    return FromUtf8(status);
}

[[nodiscard]] NSTextField* Label(
    NSString* value,
    const bool secondary = false) {
    NSTextField* label = [NSTextField labelWithString:value];
    label.lineBreakMode = NSLineBreakByWordWrapping;
    label.maximumNumberOfLines = 0;
    if (secondary) {
        label.textColor = NSColor.secondaryLabelColor;
        label.font = [NSFont systemFontOfSize:
            [NSFont smallSystemFontSize]];
    }
    return label;
}

[[nodiscard]] NSButton* Button(
    NSString* title,
    id target,
    SEL action) {
    NSButton* button = [NSButton buttonWithTitle:title
                                         target:target
                                         action:action];
    button.bezelStyle = NSBezelStyleRounded;
    return button;
}

[[nodiscard]] NSColor* BrandAccentColor() {
    return NSColor.systemTealColor;
}

[[nodiscard]] NSImage* SymbolImage(
    NSString* name,
    NSString* fallback,
    NSString* accessibilityDescription) {
    NSImage* image = [NSImage
        imageWithSystemSymbolName:name
        accessibilityDescription:accessibilityDescription];
    if (image == nil && fallback.length > 0) {
        image = [NSImage
            imageWithSystemSymbolName:fallback
            accessibilityDescription:accessibilityDescription];
    }
    return image;
}

[[nodiscard]] NSImageView* StatusIcon(NSString* description) {
    NSImageView* icon = [[NSImageView alloc] initWithFrame:NSZeroRect];
    icon.image = SymbolImage(@"circle", @"info.circle", description);
    icon.imageScaling = NSImageScaleProportionallyDown;
    icon.accessibilityLabel = description;
    [icon.widthAnchor constraintEqualToConstant:18].active = YES;
    [icon.heightAnchor constraintEqualToConstant:18].active = YES;
    return icon;
}

void UpdateStatusIcon(
    NSImageView* icon,
    NSString* symbol,
    NSString* fallback,
    NSString* description,
    NSColor* color) {
    if (icon == nil) {
        return;
    }
    icon.image = SymbolImage(symbol, fallback, description);
    icon.contentTintColor = color;
    icon.accessibilityLabel = description;
}

[[nodiscard]] NSButton* Checkbox(
    NSString* title,
    id target,
    SEL action) {
    NSButton* button = [NSButton checkboxWithTitle:title
                                           target:target
                                           action:action];
    return button;
}

[[nodiscard]] NSButton* Switch(
    NSString* title,
    id target,
    SEL action) {
    NSButton* button = Checkbox(title, target, action);
    button.buttonType = NSButtonTypeSwitch;
    return button;
}

[[nodiscard]] NSStackView* Horizontal(
    NSArray<NSView*>* views,
    const CGFloat spacing = 8.0) {
    NSStackView* stack = [NSStackView
        stackViewWithViews:views];
    stack.orientation = NSUserInterfaceLayoutOrientationHorizontal;
    stack.alignment = NSLayoutAttributeCenterY;
    stack.spacing = spacing;
    return stack;
}

[[nodiscard]] NSStackView* Vertical(
    NSArray<NSView*>* views,
    const CGFloat spacing = 10.0) {
    NSStackView* stack = [NSStackView
        stackViewWithViews:views];
    stack.orientation = NSUserInterfaceLayoutOrientationVertical;
    stack.alignment = NSLayoutAttributeLeading;
    stack.spacing = spacing;
    return stack;
}

[[nodiscard]] NSBox* Section(
    NSString* title,
    NSStackView* content) {
    NSBox* box = [[NSBox alloc] initWithFrame:NSZeroRect];
    box.boxType = NSBoxCustom;
    box.transparent = YES;
    box.titlePosition = NSNoTitle;
    box.fillColor = NSColor.clearColor;
    box.contentViewMargins = NSZeroSize;
    NSTextField* heading = Label(title);
    heading.font = [NSFont systemFontOfSize:13
                                     weight:NSFontWeightSemibold];
    NSBox* divider = [[NSBox alloc] initWithFrame:NSZeroRect];
    divider.boxType = NSBoxSeparator;
    NSStackView* section = Vertical(@[heading, content, divider], 10);
    section.translatesAutoresizingMaskIntoConstraints = NO;
    [box.contentView addSubview:section];
    [NSLayoutConstraint activateConstraints:@[
        [section.leadingAnchor
            constraintEqualToAnchor:box.contentView.leadingAnchor
                           constant:0],
        [section.trailingAnchor
            constraintEqualToAnchor:box.contentView.trailingAnchor
                           constant:0],
        [section.topAnchor
            constraintEqualToAnchor:box.contentView.topAnchor
                           constant:0],
        [section.bottomAnchor
            constraintEqualToAnchor:box.contentView.bottomAnchor
                           constant:0],
    ]];
    return box;
}

[[nodiscard]] NSStackView* LabeledRow(
    NSString* title,
    NSView* control) {
    NSTextField* label = Label(title);
    [label.widthAnchor constraintEqualToConstant:170].active = YES;
    [control setContentHuggingPriority:NSLayoutPriorityDefaultLow
                       forOrientation:
                           NSLayoutConstraintOrientationHorizontal];
    NSStackView* row = Horizontal(@[label, control]);
    row.identifier = @"responsive-labeled-row";
    return row;
}

[[nodiscard]] NSStackView* SettingRow(
    NSString* title,
    NSString* detail,
    NSView* control) {
    NSTextField* titleLabel = Label(title);
    titleLabel.font = [NSFont systemFontOfSize:[NSFont systemFontSize]
                                       weight:NSFontWeightMedium];
    NSTextField* detailLabel = Label(detail, true);
    NSStackView* textStack = Vertical(@[titleLabel, detailLabel], 3);
    [textStack setContentHuggingPriority:NSLayoutPriorityDefaultLow
                         forOrientation:
                             NSLayoutConstraintOrientationHorizontal];
    [control setContentHuggingPriority:NSLayoutPriorityDefaultHigh
                        forOrientation:
                            NSLayoutConstraintOrientationHorizontal];
    NSStackView* row = Horizontal(@[textStack, control], 16);
    row.identifier = @"responsive-labeled-row";
    return row;
}

[[nodiscard]] NSString* OverviewTitle(
    const opa::management::OverviewCondition condition) {
    using opa::management::OverviewCondition;
    switch (condition) {
        case OverviewCondition::SettingsUnavailable:
            return @"设置需要恢复";
        case OverviewCondition::CredentialMissing:
            return text::kFirstConfiguration;
        case OverviewCondition::FirstAuthorizationRequired:
            return @"需要授予辅助功能权限";
        case OverviewCondition::PermissionRecoveryRequired:
            return @"辅助功能权限需要修复";
        case OverviewCondition::StartupDrift:
            return @"登录项需要修复";
        case OverviewCondition::StartupInspectionFailed:
            return @"无法检查登录项";
        case OverviewCondition::UnlockRunning:
            return @"正在尝试解锁";
        case OverviewCondition::UnlockCancelling:
            return @"正在取消解锁";
        case OverviewCondition::UnsupportedTarget:
            return @"当前锁定窗口不受支持";
        case OverviewCondition::IndeterminateTarget:
            return @"无法确定 1Password 状态";
        case OverviewCondition::NotRunningOrLocked:
            return @"1Password 尚未就绪";
        case OverviewCondition::Ready:
            return @"自动解锁已就绪";
    }
    return @"自动解锁状态";
}

[[nodiscard]] NSString* OverviewDetail(
    const opa::management::OverviewCondition condition) {
    using opa::management::OverviewCondition;
    switch (condition) {
        case OverviewCondition::SettingsUnavailable:
            return @"Settings File 不可用，已停止覆盖原文件。";
        case OverviewCondition::CredentialMissing:
            return text::kFirstConfigurationDetail;
        case OverviewCondition::FirstAuthorizationRequired:
            return @"完成授权后才能识别受支持的锁定窗口。";
        case OverviewCondition::PermissionRecoveryRequired:
            return @"已有授权历史，但当前授权已失效。";
        case OverviewCondition::StartupDrift:
            return @"已保存设置与系统登录项不一致。";
        case OverviewCondition::StartupInspectionFailed:
            return @"打开诊断详情查看系统返回的原因。";
        case OverviewCondition::UnlockRunning:
            return @"正在使用已保存的设置等待受支持的锁定窗口。";
        case OverviewCondition::UnlockCancelling:
            return @"已请求取消，当前安全清理完成前不会启动新操作。";
        case OverviewCondition::UnsupportedTarget:
            return @"不会向无法唯一确认的密码字段提交凭据。";
        case OverviewCondition::IndeterminateTarget:
            return @"已保持安全停止，可以刷新状态重新检查。";
        case OverviewCondition::NotRunningOrLocked:
            return @"可以使用已保存的设置执行一次手动解锁测试。";
        case OverviewCondition::Ready:
            return @"登录后将按当前设置处理 1Password。";
    }
    return @"";
}

[[nodiscard]] NSString* ActionTitle(
    const opa::management::PresentationAction action) {
    using opa::management::PresentationAction;
    switch (action) {
        case PresentationAction::None:
            return @"";
        case PresentationAction::InspectDamagedSettings:
            return @"检查损坏设置";
        case PresentationAction::FocusPassword:
            return @"设置密码";
        case PresentationAction::RequestFirstAuthorization:
            return @"授予辅助功能权限";
        case PresentationAction::RecoverPermission:
            return @"修复辅助功能权限";
        case PresentationAction::RepairStartup:
            return @"修复登录项";
        case PresentationAction::InspectStartup:
            return @"查看登录项详情";
        case PresentationAction::CancelUnlock:
            return @"取消解锁";
        case PresentationAction::InspectTarget:
            return @"查看识别详情";
        case PresentationAction::ManualUnlockTest:
            return text::kUnlockNow;
        case PresentationAction::SaveAndApply:
            return text::kSaveApply;
    }
    return @"";
}

void UpdateResponsiveStacks(NSView* view, const bool compact) {
    if ([view isKindOfClass:NSStackView.class]) {
        NSStackView* stack = static_cast<NSStackView*>(view);
        if ([stack.identifier isEqualToString:@"responsive-labeled-row"] ||
            [stack.identifier isEqualToString:@"responsive-actions"]) {
            stack.orientation = compact
                ? NSUserInterfaceLayoutOrientationVertical
                : NSUserInterfaceLayoutOrientationHorizontal;
            stack.alignment = compact
                ? NSLayoutAttributeLeading
                : NSLayoutAttributeCenterY;
        }
    }
    for (NSView* child in view.subviews) {
        UpdateResponsiveStacks(child, compact);
    }
}

[[nodiscard]] NSString* StartupDescription(
    const opa::application::StartupState& state) {
    if (state.diagnostic == "requires_approval") {
        return text::kStartupApproval;
    }
    if (!state.matches) {
        return text::kStartupDrift;
    }
    return state.present
        ? text::kStartupEnabled
        : text::kStartupDisabled;
}

enum class UnlockOrigin {
    Window,
    StatusItem,
    Startup,
};

enum class CloseIntent {
    None,
    WindowClose,
    DirectQuit,
};

enum class ClosePhase {
    Idle,
    UnsavedSheet,
    CloseChoiceSheet,
    ExitConfirmed,
};

opa::management::ManagementUnlockOrigin ToManagementOrigin(
    const UnlockOrigin origin) noexcept {
    switch (origin) {
        case UnlockOrigin::Window:
            return opa::management::ManagementUnlockOrigin::
                ManagementWindow;
        case UnlockOrigin::StatusItem:
            return opa::management::ManagementUnlockOrigin::
                ResidentSurface;
        case UnlockOrigin::Startup:
            return opa::management::ManagementUnlockOrigin::
                LoginStartup;
    }
    return opa::management::ManagementUnlockOrigin::ManagementWindow;
}

}  // namespace

@interface OPAColorFillView : NSView {
    NSColor* _fillColor;
}

- (instancetype)initWithColor:(NSColor*)color;

@end

@implementation OPAColorFillView

- (instancetype)initWithColor:(NSColor*)color {
    self = [super initWithFrame:NSZeroRect];
    if (self != nil) {
        _fillColor = color;
    }
    return self;
}

- (void)drawRect:(NSRect)dirtyRect {
    static_cast<void>(dirtyRect);
    [_fillColor setFill];
    NSRectFill(self.bounds);
}

- (void)viewDidChangeEffectiveAppearance {
    [super viewDidChangeEffectiveAppearance];
    [self setNeedsDisplay:YES];
}

@end


@interface OPAAdaptiveMaterialView : NSView {
    NSVisualEffectMaterial _fallbackMaterial;
    NSView* _materialView;
    NSView* _hostedContentView;
}

@property(nonatomic, readonly) NSView* materialContentView;

- (instancetype)initWithMaterial:(NSVisualEffectMaterial)material;
- (void)updateMaterialForAccessibility;

@end


@implementation OPAAdaptiveMaterialView

- (instancetype)initWithMaterial:(NSVisualEffectMaterial)material {
    self = [super initWithFrame:NSZeroRect];
    if (self != nil) {
        _fallbackMaterial = material;
        _hostedContentView = [[NSView alloc] initWithFrame:NSZeroRect];
        [self updateMaterialForAccessibility];
    }
    return self;
}

- (NSView*)materialContentView {
    return _hostedContentView;
}

- (NSVisualEffectView*)fallbackEffectView {
    NSVisualEffectView* effect =
        [[NSVisualEffectView alloc] initWithFrame:self.bounds];
    effect.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    effect.material = _fallbackMaterial;
    effect.blendingMode = NSVisualEffectBlendingModeBehindWindow;
    effect.state = NSVisualEffectStateActive;
    return effect;
}

- (void)updateMaterialForAccessibility {
    [_hostedContentView removeFromSuperview];
    [_materialView removeFromSuperview];

    NSView* contentContainer = nil;
    NSWorkspace* workspace = NSWorkspace.sharedWorkspace;
    const BOOL useSolidSurface =
        workspace.accessibilityDisplayShouldReduceTransparency ||
        workspace.accessibilityDisplayShouldIncreaseContrast;
    if (useSolidSurface) {
        _materialView = [[OPAColorFillView alloc]
            initWithColor:NSColor.windowBackgroundColor];
        contentContainer = _materialView;
    } else if (@available(macOS 26.0, *)) {
        Class glassClass = NSClassFromString(@"NSGlassEffectView");
        if (glassClass != Nil) {
            NSView* glass = [[glassClass alloc] initWithFrame:self.bounds];
            @try {
                id candidate = [glass valueForKey:@"contentView"];
                if ([candidate isKindOfClass:NSView.class]) {
                    contentContainer = static_cast<NSView*>(candidate);
                    _materialView = glass;
                }
            } @catch (NSException* exception) {
                static_cast<void>(exception);
            }
        }
    }

    if (_materialView == nil || contentContainer == nil) {
        _materialView = [self fallbackEffectView];
        contentContainer = _materialView;
    }

    _materialView.frame = self.bounds;
    _materialView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    [self addSubview:_materialView];
    _hostedContentView.frame = contentContainer.bounds;
    _hostedContentView.autoresizingMask =
        NSViewWidthSizable | NSViewHeightSizable;
    [contentContainer addSubview:_hostedContentView];
}

- (void)viewDidChangeEffectiveAppearance {
    [super viewDidChangeEffectiveAppearance];
    [_materialView setNeedsDisplay:YES];
}

- (BOOL)mouseDownCanMoveWindow {
    return YES;
}

@end


@class OPAResizableSplitView;

@protocol OPAResizableSplitViewTracking <NSObject>

- (void)splitViewWillBeginDividerTracking:(OPAResizableSplitView*)splitView;
- (void)splitViewDidEndDividerTracking:(OPAResizableSplitView*)splitView
                              cancelled:(BOOL)cancelled;

@end


@interface OPAResizableSplitView : NSSplitView {
    __weak id<OPAResizableSplitViewTracking> _trackingDelegate;
    BOOL _dividerTrackingEnabled;
}

@property(nonatomic, weak) id<OPAResizableSplitViewTracking>
    trackingDelegate;
@property(nonatomic) BOOL dividerTrackingEnabled;

- (NSRect)trackedDividerRect;

@end


@implementation OPAResizableSplitView

@synthesize trackingDelegate = _trackingDelegate;
@synthesize dividerTrackingEnabled = _dividerTrackingEnabled;

- (NSRect)trackedDividerRect {
    if (self.subviews.count < 2) {
        return NSZeroRect;
    }
    const NSRect leadingFrame = self.subviews.firstObject.frame;
    if (self.isVertical) {
        return NSMakeRect(
            NSMaxX(leadingFrame),
            NSMinY(self.bounds),
            self.dividerThickness,
            NSHeight(self.bounds));
    }
    return NSMakeRect(
        NSMinX(self.bounds),
        NSMaxY(leadingFrame),
        NSWidth(self.bounds),
        self.dividerThickness);
}

- (void)setDividerTrackingEnabled:(BOOL)dividerTrackingEnabled {
    _dividerTrackingEnabled = dividerTrackingEnabled;
    [self.window invalidateCursorRectsForView:self];
}

- (void)resetCursorRects {
    [super resetCursorRects];
    if (self.dividerTrackingEnabled && self.subviews.count > 1) {
        [self addCursorRect:[self trackedDividerRect]
                     cursor:NSCursor.resizeLeftRightCursor];
    }
}

- (void)mouseDown:(NSEvent*)event {
    const NSPoint location = [self convertPoint:event.locationInWindow
                                        fromView:nil];
    const BOOL onDivider = self.subviews.count > 1 &&
        NSPointInRect(location, [self trackedDividerRect]);
    if (!onDivider) {
        [super mouseDown:event];
        return;
    }
    if (!self.dividerTrackingEnabled) {
        return;
    }

    __block BOOL cancelled = NO;
    id monitor = [NSEvent
        addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown
                                     handler:^NSEvent*(NSEvent* keyEvent) {
        if (keyEvent.keyCode == 53) {
            cancelled = YES;
        }
        return keyEvent;
    }];
    [self.trackingDelegate splitViewWillBeginDividerTracking:self];
    @try {
        [super mouseDown:event];
    } @finally {
        if (monitor != nil) {
            [NSEvent removeMonitor:monitor];
        }
        [self.trackingDelegate splitViewDidEndDividerTracking:self
                                                   cancelled:cancelled];
    }
}

@end

@interface OPAFlippedView : NSView
@end

@implementation OPAFlippedView
- (BOOL)isFlipped {
    return YES;
}
@end

@interface OPAAppDelegate
    : NSObject <
          NSApplicationDelegate,
          NSWindowDelegate,
          NSSplitViewDelegate,
          OPAResizableSplitViewTracking,
          NSTextFieldDelegate,
          UNUserNotificationCenterDelegate>

- (instancetype)initWithOptions:
    (opa::macos::ManagementWindowOptions)options;
- (void)installEventHandlers;
- (void)handleManagementEffect:
    (opa::management::ManagementEffect)effect;
- (void)completeProbe:
    (const opa::management::ProbeCompletedEffect&)effect;
- (void)completeUnlock:
    (const opa::management::UnlockCompletedEffect&)effect;
- (void)beginCloseFlowForIntent:(CloseIntent)intent;
- (void)continueCloseFlow;
- (void)abortCloseFlow;
- (void)confirmExitWithCode:(int)code;
- (int)exitCode;
- (int)logicalWindowWidth;
- (int)logicalWindowHeight;
- (opa::domain::WindowPlacement)capturedWindowPlacement;
- (void)captureWindowPlacement:(opa::domain::AppSettings&)settings;
- (void)applySidebarPresentationAnimated:(BOOL)animated;
- (void)refreshAccessibilityDisplayOptions;
- (void)announceStatusIfChanged:(NSString*)message;
- (void)updateActionBarFeedbackForDraftPhase:
    (opa::management::DraftPhase)phase;
- (void)updateResidentSurfacePresentation;
- (NSStackView*)createPageWithTitle:(NSString*)title
                           subtitle:(NSString*)subtitle
                        destination:
                            (opa::management::ManagementDestination)destination;

@end

@implementation OPAAppDelegate {
    opa::macos::ManagementWindowOptions _options;
    std::unique_ptr<opa::macos::MacApplicationRuntime> _runtime;
    std::unique_ptr<opa::macos::MacResidentSurface> _residentSurface;

    NSWindow* _window;
    OPAResizableSplitView* _splitView;
    OPANavigationSidebarAnimator* _sidebarAnimator;
    OPAAdaptiveMaterialView* _sidebarMaterial;
    NSView* _contentHost;
    OPAAdaptiveMaterialView* _titlebarMaterial;
    OPAAdaptiveMaterialView* _actionBarMaterial;
    NSLayoutConstraint* _paneToggleTopConstraint;
    NSLayoutConstraint* _paneToggleTrailingConstraint;
    NSLayoutConstraint* _paneToggleCenterConstraint;
    NSLayoutConstraint* _sidebarStackTopConstraint;
    NSStackView* _sidebarStack;
    NSStackView* _actionBarStack;
    NSMutableArray<NSButton*>* _navigationButtons;
    NSMutableArray<NSScrollView*>* _pageScrollViews;
    NSButton* _paneToggle;
    NSTextField* _sidebarBrandLabel;
    NSTextField* _sidebarGroupLabel;
    NSTextField* _actionBarLabel;
    NSButton* _discardDraft;
    NSStackView* _overviewStack;
    NSStackView* _automaticStack;
    NSStackView* _residentStack;
    NSStackView* _diagnosticsStack;
    NSTextField* _overviewTitleLabel;
    NSTextField* _overviewDetailLabel;
    NSTextField* _overviewChecklistLabel;
    NSImageView* _overviewStatusIcon;
    NSImageView* _onePasswordStatusIcon;
    NSImageView* _loginBehaviorStatusIcon;
    NSImageView* _credentialStatusIcon;
    NSImageView* _lastResultStatusIcon;
    NSView* _onePasswordSection;
    NSView* _loginBehaviorSection;
    NSView* _credentialSection;
    NSView* _lastResultSection;
    NSView* _firstConfigurationSection;
    NSView* _aboutToolSection;
    NSButton* _overviewPrimary;
    NSButton* _refreshButton;
    NSTextField* _stateLabel;
    NSTextField* _lastResultLabel;
    NSTextField* _startupLabel;
    NSTextField* _permissionLabel;
    NSButton* _permissionButton;
    NSButton* _technicalToggle;
    NSTextField* _technicalLabel;

    NSSecureTextField* _passwordField;
    NSSecureTextField* _passwordConfirmField;
    NSTextField* _passwordConfirmLabel;
    NSButton* _showPassword;
    NSButton* _clearPassword;
    NSTextField* _passwordValidation;
    NSButton* _loginUnlock;
    NSButton* _residentStartup;
    NSTextField* _loginDelay;
    NSTextField* _unlockTimeout;
    NSPopUpButton* _closePreference;
    NSStepper* _loginDelayStepper;
    NSStepper* _unlockTimeoutStepper;

    NSButton* _saveApply;
    NSButton* _unlockNow;
    NSButton* _cancelUnlock;
    NSButton* _repairStartup;
    NSButton* _reloadSettings;
    NSButton* _resetSettings;
    NSButton* _copyDiagnostics;

    NSTimer* _probeTimer;

    std::optional<opa::application::Error> _loadError;
    std::optional<opa::application::Error> _presentationSaveError;
    bool _loadingControls;
    bool _startupSequenceActive;
    bool _compactSidebar;
    bool _reducedMotion;
    bool _increasedContrast;
    bool _applyingSidebarLayout;
    bool _dividerTracking;
    bool _terminationReplyPending;
    bool _shutdownDrained;
    CloseIntent _closeIntent;
    ClosePhase _closePhase;
    NSString* _lastAccessibilityAnnouncement;
    NSAlert* _activeCloseAlert;
    NSAlert* _activeUtilityAlert;
    std::shared_ptr<std::atomic_bool> _shutdownDeadline;
    CGFloat _dividerStartWidth;
    NSInteger _selectedDestinationIndex;
    int _exitCode;
}

- (instancetype)initWithOptions:
    (opa::macos::ManagementWindowOptions)options {
    self = [super init];
    if (self != nil) {
        _options = options;
        _runtime =
            std::make_unique<opa::macos::MacApplicationRuntime>();
        __weak OPAAppDelegate* weakSelf = self;
        _runtime->session().setEffectSink(
            [weakSelf](opa::management::ManagementEffect effect) {
                OPAAppDelegate* strongSelf = weakSelf;
                if (strongSelf != nil) {
                    [strongSelf handleManagementEffect:
                        std::move(effect)];
                }
            });
        opa::macos::ResidentSurfaceActions actions;
        actions.refresh = [weakSelf] {
            OPAAppDelegate* strongSelf = weakSelf;
            if (strongSelf != nil) {
                [strongSelf refreshLastResult];
                [strongSelf updateControlState];
            }
        };
        actions.openManagementWindow = [weakSelf] {
            [weakSelf showManagementWindow:nil];
        };
        actions.unlockNow = [weakSelf] {
            [weakSelf unlockFromStatusItem:nil];
        };
        actions.directQuit = [weakSelf] {
            [weakSelf beginCloseFlowForIntent:CloseIntent::DirectQuit];
        };
        _residentSurface =
            std::make_unique<opa::macos::MacResidentSurface>(
                std::move(actions));
        _exitCode = 0;
        _closeIntent = CloseIntent::None;
        _closePhase = ClosePhase::Idle;
        _selectedDestinationIndex = NSNotFound;
    }
    return self;
}

- (void)dealloc {
    [[NSDistributedNotificationCenter defaultCenter]
        removeObserver:self];
    [NSWorkspace.sharedWorkspace.notificationCenter
        removeObserver:self];
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    [[NSAppleEventManager sharedAppleEventManager]
        removeEventHandlerForEventClass:kCoreEventClass
                              andEventID:kAEOpenApplication];
    [_probeTimer invalidate];
    if (_runtime != nullptr) {
        _runtime->beginOperationShutdown({});
    }
}

- (int)exitCode {
    return _exitCode;
}

- (void)installEventHandlers {
    [[NSAppleEventManager sharedAppleEventManager]
        setEventHandler:self
            andSelector:@selector(
                handleOpenApplication:withReplyEvent:)
          forEventClass:kCoreEventClass
             andEventID:kAEOpenApplication];
}

- (void)applicationWillFinishLaunching:
    (NSNotification*)notification {
    static_cast<void>(notification);
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    NSString* iconPath = [NSBundle.mainBundle
        pathForResource:@"AppIcon"
                 ofType:@"icns"];
    if (iconPath != nil) {
        NSApp.applicationIconImage =
            [[NSImage alloc] initWithContentsOfFile:iconPath];
    }
    [self createApplicationMenu];
    UNUserNotificationCenter.currentNotificationCenter.delegate = self;

    NSDistributedNotificationCenter* center =
        NSDistributedNotificationCenter.defaultCenter;
    [center addObserver:self
               selector:@selector(showFromExternalRequest:)
                   name:kShowNotification
                 object:nil];
    [center addObserver:self
               selector:@selector(residentFromExternalRequest:)
                   name:kResidentNotification
                 object:nil];
    [center addObserver:self
               selector:@selector(startupFromExternalRequest:)
                   name:kStartupNotification
                 object:nil];
    [[NSNotificationCenter defaultCenter]
        addObserver:self
           selector:@selector(applicationBecameActive:)
               name:NSApplicationDidBecomeActiveNotification
             object:nil];
    [NSWorkspace.sharedWorkspace.notificationCenter
        addObserver:self
           selector:@selector(accessibilityDisplayOptionsChanged:)
               name:NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification
             object:nil];
    [self refreshAccessibilityDisplayOptions];
}

- (void)applicationDidFinishLaunching:
    (NSNotification*)notification {
    static_cast<void>(notification);
    __weak OPAAppDelegate* weakSelf = self;
    dispatch_after(
        dispatch_time(
            DISPATCH_TIME_NOW,
            static_cast<int64_t>(150 * NSEC_PER_MSEC)),
        dispatch_get_main_queue(), ^{
            OPAAppDelegate* strongSelf = weakSelf;
            if (strongSelf != nil &&
                !strongSelf->_runtime->lifecycle().configured() &&
                !strongSelf->_runtime->lifecycle().stopping()) {
                [strongSelf configureInitialMode];
            }
        });
}

- (void)applicationWillTerminate:
    (NSNotification*)notification {
    static_cast<void>(notification);
    if (_runtime != nullptr) {
        _runtime->beginOperationShutdown({});
    }
}

- (BOOL)applicationShouldHandleReopen:
            (NSApplication*)sender
                    hasVisibleWindows:(BOOL)flag {
    static_cast<void>(sender);
    static_cast<void>(flag);
    if (_runtime->lifecycle().stopping()) {
        return NO;
    }
    [self showManagementWindow:nil];
    return YES;
}

- (NSApplicationTerminateReply)applicationShouldTerminate:
    (NSApplication*)sender {
    static_cast<void>(sender);
    if (_shutdownDrained) {
        return NSTerminateNow;
    }
    _terminationReplyPending = true;
    if (!_runtime->lifecycle().stopping()) {
        [self beginCloseFlowForIntent:CloseIntent::DirectQuit];
    }
    return NSTerminateLater;
}

- (void)handleOpenApplication:
            (NSAppleEventDescriptor*)event
                 withReplyEvent:
            (NSAppleEventDescriptor*)reply {
    static_cast<void>(reply);
    if (_runtime->lifecycle().stopping()) {
        return;
    }
    const bool loginItem =
        [event paramDescriptorForKeyword:
            keyAELaunchedAsLogInItem] != nil;
    if (_options.detectLoginItemLaunch && loginItem) {
        _options.startupMode = true;
    }
    if (!_runtime->lifecycle().configured()) {
        [self configureInitialMode];
    } else if (loginItem) {
        [self beginStartupSequence];
    } else if (!loginItem) {
        [self showManagementWindow:nil];
    }
}

- (void)configureInitialMode {
    if (!_runtime->lifecycle().configureHidden()) {
        return;
    }
    _runtime->session().enter(
        _options.focusPassword
            ? opa::management::ManagementEntryIntent::SetupCommand
            : opa::management::ManagementEntryIntent::ManualOpen);
    [self loadInitialState];

    if (_options.startupMode) {
        [self beginStartupSequence];
        return;
    }
    if (_options.startHidden) {
        [self enterResidentMode];
        return;
    }
    [self showManagementWindow:nil];
}

- (void)loadInitialState {
    _loadError.reset();
    _presentationSaveError.reset();
    auto loaded = _runtime->session().load();
    if (!loaded) {
        _loadError = loaded.error();
        return;
    }
    if (loaded->startupError) {
        _loadError = *loaded->startupError;
    }
}

- (void)createApplicationMenu {
    NSMenu* mainMenu = [[NSMenu alloc] initWithTitle:@""];
    NSMenuItem* appRoot = [[NSMenuItem alloc] initWithTitle:@""
                                                    action:nil
                                             keyEquivalent:@""];
    [mainMenu addItem:appRoot];
    NSMenu* appMenu =
        [[NSMenu alloc] initWithTitle:text::kAppName];
    NSMenuItem* about =
        [appMenu addItemWithTitle:text::kMenuAbout
                           action:@selector(showAboutPanel:)
                    keyEquivalent:@""];
    about.target = self;
    [appMenu addItem:NSMenuItem.separatorItem];
    NSMenuItem* hide =
        [appMenu addItemWithTitle:text::kMenuHide
                          action:@selector(hide:)
                   keyEquivalent:@"h"];
    hide.target = NSApp;
    [appMenu addItem:NSMenuItem.separatorItem];
    NSMenuItem* quit =
        [appMenu addItemWithTitle:text::kMenuQuit
                          action:@selector(terminate:)
                   keyEquivalent:@"q"];
    quit.target = NSApp;
    appRoot.submenu = appMenu;

    NSMenuItem* windowRoot =
        [[NSMenuItem alloc] initWithTitle:text::kMenuWindow
                                  action:nil
                           keyEquivalent:@""];
    [mainMenu addItem:windowRoot];
    NSMenu* windowMenu =
        [[NSMenu alloc] initWithTitle:text::kMenuWindow];
    NSMenuItem* minimize =
        [windowMenu addItemWithTitle:text::kMenuMinimize
                              action:@selector(performMiniaturize:)
                       keyEquivalent:@"m"];
    minimize.target = nil;
    NSMenuItem* zoom =
        [windowMenu addItemWithTitle:text::kMenuZoom
                              action:@selector(performZoom:)
                       keyEquivalent:@""];
    zoom.target = nil;
    NSMenuItem* fullScreen =
        [windowMenu addItemWithTitle:text::kMenuEnterFullScreen
                              action:@selector(toggleFullScreen:)
                       keyEquivalent:@"f"];
    fullScreen.keyEquivalentModifierMask =
        NSEventModifierFlagControl | NSEventModifierFlagCommand;
    fullScreen.target = nil;
    [windowMenu addItem:NSMenuItem.separatorItem];
    NSMenuItem* close =
        [windowMenu addItemWithTitle:text::kMenuClose
                              action:@selector(performClose:)
                       keyEquivalent:@"w"];
    close.target = nil;
    windowRoot.submenu = windowMenu;
    NSApp.windowsMenu = windowMenu;
    NSApp.mainMenu = mainMenu;
}

- (void)showAboutPanel:(id)sender {
    static_cast<void>(sender);
    NSAttributedString* credits = [[NSAttributedString alloc]
        initWithString:[NSString stringWithFormat:
            @"%@\n\n已保存的密码位于本地 Settings File，"
             "当前没有 Credential-at-Rest Protection。",
            text::kThirdPartyNotice]];
    [NSApp orderFrontStandardAboutPanelWithOptions:@{
        NSAboutPanelOptionApplicationName : text::kAppName,
        NSAboutPanelOptionApplicationIcon : NSApp.applicationIconImage,
        NSAboutPanelOptionCredits : credits,
    }];
}

- (NSStackView*)createPageWithTitle:(NSString*)title
                           subtitle:(NSString*)subtitle
                        destination:
                            (opa::management::ManagementDestination)destination {
    NSScrollView* scroll = [[NSScrollView alloc] initWithFrame:NSZeroRect];
    scroll.translatesAutoresizingMaskIntoConstraints = NO;
    scroll.hasVerticalScroller = YES;
    scroll.hasHorizontalScroller = NO;
    scroll.autohidesScrollers = YES;
    scroll.drawsBackground = NO;
    scroll.automaticallyAdjustsContentInsets = NO;
    scroll.wantsLayer = YES;

    OPAFlippedView* document =
        [[OPAFlippedView alloc] initWithFrame:NSMakeRect(0, 0, 680, 760)];
    document.autoresizingMask = NSViewWidthSizable;
    scroll.documentView = document;

    NSTextField* titleLabel = Label(title);
    titleLabel.font = [NSFont systemFontOfSize:20
                                         weight:NSFontWeightSemibold];
    NSTextField* subtitleLabel = Label(subtitle, true);
    NSStackView* stack = Vertical(@[titleLabel, subtitleLabel], 8);
    stack.translatesAutoresizingMaskIntoConstraints = NO;
    [stack setCustomSpacing:24 afterView:subtitleLabel];
    [document addSubview:stack];
    [NSLayoutConstraint activateConstraints:@[
        [stack.leadingAnchor
            constraintGreaterThanOrEqualToAnchor:document.leadingAnchor
                           constant:28],
        [stack.trailingAnchor
            constraintLessThanOrEqualToAnchor:document.trailingAnchor
                           constant:-28],
        [stack.centerXAnchor constraintEqualToAnchor:document.centerXAnchor],
        [stack.widthAnchor constraintLessThanOrEqualToConstant:880],
        [stack.topAnchor
            constraintEqualToAnchor:document.topAnchor
                           constant:52],
        [stack.bottomAnchor
            constraintLessThanOrEqualToAnchor:document.bottomAnchor
                           constant:-28],
    ]];
    NSLayoutConstraint* preferredWidth = [stack.widthAnchor
        constraintEqualToAnchor:document.widthAnchor
                       constant:-56];
    preferredWidth.priority = NSLayoutPriorityRequired - 1;
    preferredWidth.active = YES;

    [_contentHost addSubview:scroll];
    [NSLayoutConstraint activateConstraints:@[
        [scroll.leadingAnchor
            constraintEqualToAnchor:_contentHost.leadingAnchor],
        [scroll.trailingAnchor
            constraintEqualToAnchor:_contentHost.trailingAnchor],
        [scroll.topAnchor
            constraintEqualToAnchor:_contentHost.topAnchor],
        [scroll.bottomAnchor
            constraintEqualToAnchor:_contentHost.bottomAnchor],
    ]];
    scroll.hidden = destination !=
        opa::management::ManagementDestination::Overview;
    [_pageScrollViews addObject:scroll];
    return stack;
}

- (void)ensureWindow {
    if (_window != nil) {
        return;
    }

    NSArray<NSScreen*>* screens = NSScreen.screens;
    NSScreen* fallbackScreen = NSScreen.mainScreen;
    if (fallbackScreen == nil) {
        fallbackScreen = screens.firstObject;
    }
    bool positionedFrame = false;
    NSRect frame = NSMakeRect(0, 0, 960, 680);
    if (fallbackScreen != nil) {
        const NSRect available = fallbackScreen.visibleFrame;
        frame.size.width = std::min<CGFloat>(
            960,
            std::max<CGFloat>(640, available.size.width * 0.85));
        frame.size.height = std::min<CGFloat>(
            680,
            std::max<CGFloat>(480, available.size.height * 0.85));
        frame.origin.x = NSMidX(available) - frame.size.width / 2;
        frame.origin.y = NSMidY(available) - frame.size.height / 2;
        positionedFrame = true;
    }
    const opa::domain::WindowPlacement placement =
        _runtime->session().state().savedSettings.window;
    if (placement.valid) {
        NSRect requested = NSMakeRect(
            placement.x,
            placement.y,
            placement.width,
            placement.height);
        NSScreen* targetScreen = nil;
        CGFloat largestIntersection = 0;
        for (NSScreen* screen in screens) {
            const NSRect intersection =
                NSIntersectionRect(requested, screen.visibleFrame);
            const CGFloat intersectionArea =
                intersection.size.width *
                intersection.size.height;
            if (intersectionArea > largestIntersection) {
                largestIntersection = intersectionArea;
                targetScreen = screen;
            }
        }
        if (targetScreen == nil) {
            targetScreen = fallbackScreen;
        }
        if (targetScreen != nil) {
            const NSRect available = targetScreen.visibleFrame;
            const CGFloat maximumWidth =
                std::max<CGFloat>(1, available.size.width);
            const CGFloat maximumHeight =
                std::max<CGFloat>(1, available.size.height);
            const CGFloat minimumWidth =
                std::min<CGFloat>(640, maximumWidth);
            const CGFloat minimumHeight =
                std::min<CGFloat>(480, maximumHeight);
            frame.size.width = std::clamp<CGFloat>(
                requested.size.width, minimumWidth, maximumWidth);
            frame.size.height = std::clamp<CGFloat>(
                requested.size.height, minimumHeight, maximumHeight);
            frame.origin.x = std::clamp<CGFloat>(
                requested.origin.x,
                NSMinX(available),
                NSMaxX(available) - frame.size.width);
            frame.origin.y = std::clamp<CGFloat>(
                requested.origin.y,
                NSMinY(available),
                NSMaxY(available) - frame.size.height);
            positionedFrame = true;
        }
    }

    _window = [[NSWindow alloc]
        initWithContentRect:frame
                  styleMask:
                      NSWindowStyleMaskTitled |
                      NSWindowStyleMaskClosable |
                      NSWindowStyleMaskMiniaturizable |
                      NSWindowStyleMaskResizable |
                      NSWindowStyleMaskFullSizeContentView
                    backing:NSBackingStoreBuffered
                      defer:NO];
    _window.title = text::kWindowTitle;
    _window.delegate = self;
    _window.minSize = NSMakeSize(640, 480);
    _window.releasedWhenClosed = NO;
    _window.titlebarAppearsTransparent = YES;
    _window.titleVisibility = NSWindowTitleHidden;
    _window.toolbarStyle = NSWindowToolbarStyleUnified;
    _window.titlebarSeparatorStyle = NSTitlebarSeparatorStyleNone;
    _window.movableByWindowBackground = YES;
    if (!positionedFrame) {
        [_window center];
    }

    OPAColorFillView* root = [[OPAColorFillView alloc]
        initWithColor:NSColor.windowBackgroundColor];
    root.frame = _window.contentView.bounds;
    root.translatesAutoresizingMaskIntoConstraints = NO;
    _window.contentView = root;

    _splitView = [[OPAResizableSplitView alloc] initWithFrame:NSZeroRect];
    _splitView.translatesAutoresizingMaskIntoConstraints = NO;
    _splitView.vertical = YES;
    _splitView.dividerStyle = NSSplitViewDividerStyleThin;
    _splitView.delegate = self;
    _splitView.trackingDelegate = self;
    _sidebarAnimator = [[OPANavigationSidebarAnimator alloc] init];
    _splitView.accessibilityLabel = @"导航侧栏与页面分隔线";
    _splitView.accessibilityHelp =
        @"展开时可拖动分隔线调整导航侧栏宽度";
    [root addSubview:_splitView];

    _sidebarMaterial = [[OPAAdaptiveMaterialView alloc]
        initWithMaterial:NSVisualEffectMaterialSidebar];
    _sidebarMaterial.translatesAutoresizingMaskIntoConstraints = NO;
    _contentHost = [[OPAColorFillView alloc]
        initWithColor:NSColor.windowBackgroundColor];
    _contentHost.translatesAutoresizingMaskIntoConstraints = NO;
    [_splitView addArrangedSubview:_sidebarMaterial];
    [_splitView addArrangedSubview:_contentHost];
    [_splitView setHoldingPriority:NSLayoutPriorityRequired
               forSubviewAtIndex:0];

    _actionBarMaterial = [[OPAAdaptiveMaterialView alloc]
        initWithMaterial:NSVisualEffectMaterialHeaderView];
    _actionBarMaterial.translatesAutoresizingMaskIntoConstraints = NO;
    [root addSubview:_actionBarMaterial];
    [NSLayoutConstraint activateConstraints:@[
        [_splitView.leadingAnchor constraintEqualToAnchor:root.leadingAnchor],
        [_splitView.trailingAnchor constraintEqualToAnchor:root.trailingAnchor],
        [_splitView.topAnchor constraintEqualToAnchor:root.topAnchor],
        [_splitView.bottomAnchor
            constraintEqualToAnchor:_actionBarMaterial.topAnchor],
        [_actionBarMaterial.leadingAnchor
            constraintEqualToAnchor:root.leadingAnchor],
        [_actionBarMaterial.trailingAnchor
            constraintEqualToAnchor:root.trailingAnchor],
        [_actionBarMaterial.bottomAnchor
            constraintEqualToAnchor:root.bottomAnchor],
        [_actionBarMaterial.heightAnchor constraintEqualToConstant:64],
    ]];

    _navigationButtons = [NSMutableArray arrayWithCapacity:4];
    _pageScrollViews = [NSMutableArray arrayWithCapacity:4];
    NSView* sidebarContent = _sidebarMaterial.materialContentView;

    NSImage* paneImage = [NSImage
        imageWithSystemSymbolName:@"sidebar.left"
        accessibilityDescription:@"切换导航侧栏"];
    if (paneImage == nil) {
        paneImage = [NSImage
            imageWithSystemSymbolName:@"rectangle.split.2x1"
            accessibilityDescription:@"切换导航侧栏"];
    }
    _paneToggle = [NSButton buttonWithImage:paneImage
                                     target:self
                                     action:@selector(toggleSidebar:)];
    _paneToggle.bezelStyle = NSBezelStyleTexturedRounded;
    _paneToggle.imagePosition = NSImageOnly;
    [_paneToggle.widthAnchor constraintEqualToConstant:32].active = YES;
    [_paneToggle.heightAnchor constraintEqualToConstant:32].active = YES;
    _paneToggle.translatesAutoresizingMaskIntoConstraints = NO;
    [sidebarContent addSubview:_paneToggle];
    _paneToggleTopConstraint = [_paneToggle.topAnchor
        constraintEqualToAnchor:sidebarContent.topAnchor
                       constant:10];
    _paneToggleTrailingConstraint = [_paneToggle.trailingAnchor
        constraintEqualToAnchor:sidebarContent.trailingAnchor
                       constant:-12];
    _paneToggleCenterConstraint = [_paneToggle.centerXAnchor
        constraintEqualToAnchor:sidebarContent.centerXAnchor];
    _paneToggleTopConstraint.active = YES;
    _paneToggleTrailingConstraint.active = YES;

    NSImageView* icon = [[NSImageView alloc] initWithFrame:NSZeroRect];
    icon.image = NSApp.applicationIconImage;
    icon.imageScaling = NSImageScaleProportionallyUpOrDown;
    [icon.widthAnchor constraintEqualToConstant:32].active = YES;
    [icon.heightAnchor constraintEqualToConstant:32].active = YES;
    _sidebarBrandLabel = Label(text::kAppName);
    _sidebarBrandLabel.font = [NSFont systemFontOfSize:14
                                               weight:NSFontWeightSemibold];
    NSStackView* brand = Horizontal(@[icon, _sidebarBrandLabel], 10);

    NSArray<NSString*>* titles = @[
        text::kDestinationOverview,
        text::kDestinationAutomaticUnlock,
        text::kDestinationResidentMode,
        text::kDestinationDiagnostics,
    ];
    NSArray<NSString*>* symbols = @[
        @"checkmark.circle",
        @"key.horizontal",
        @"menubar.rectangle",
        @"wrench.and.screwdriver",
    ];
    NSMutableArray<NSView*>* navViews = [NSMutableArray array];
    for (NSInteger index = 0; index < 3; ++index) {
        NSButton* button = Button(
            titles[static_cast<NSUInteger>(index)],
            self,
            @selector(navigationSelected:));
        button.tag = index;
        button.buttonType = NSButtonTypeToggle;
        button.image = [NSImage
            imageWithSystemSymbolName:symbols[static_cast<NSUInteger>(index)]
            accessibilityDescription:titles[static_cast<NSUInteger>(index)]];
        button.imagePosition = NSImageLeading;
        button.alignment = NSTextAlignmentLeft;
        button.bezelStyle = NSBezelStyleRecessed;
        button.toolTip = titles[static_cast<NSUInteger>(index)];
        button.accessibilityLabel = titles[static_cast<NSUInteger>(index)];
        [button.heightAnchor constraintGreaterThanOrEqualToConstant:36].active = YES;
        [_navigationButtons addObject:button];
    }
    [navViews addObject:_navigationButtons[0]];
    _sidebarGroupLabel = Label(@"设置", true);
    _sidebarGroupLabel.font = [NSFont systemFontOfSize:11
                                             weight:NSFontWeightSemibold];
    [navViews addObject:_sidebarGroupLabel];
    [navViews addObject:_navigationButtons[1]];
    [navViews addObject:_navigationButtons[2]];
    NSView* flexibleSpace = [[NSView alloc] initWithFrame:NSZeroRect];
    [flexibleSpace setContentHuggingPriority:1
                             forOrientation:
                                 NSLayoutConstraintOrientationVertical];
    [flexibleSpace setContentCompressionResistancePriority:1
                                            forOrientation:
                                                NSLayoutConstraintOrientationVertical];
    [navViews addObject:flexibleSpace];
    NSButton* diagnostics = Button(
        titles[3], self, @selector(navigationSelected:));
    diagnostics.tag = 3;
    diagnostics.buttonType = NSButtonTypeToggle;
    diagnostics.image = [NSImage
        imageWithSystemSymbolName:symbols[3]
        accessibilityDescription:titles[3]];
    diagnostics.imagePosition = NSImageLeading;
    diagnostics.alignment = NSTextAlignmentLeft;
    diagnostics.bezelStyle = NSBezelStyleRecessed;
    diagnostics.toolTip = titles[3];
    diagnostics.accessibilityLabel = titles[3];
    [diagnostics.heightAnchor
        constraintGreaterThanOrEqualToConstant:36].active = YES;
    [_navigationButtons addObject:diagnostics];
    [navViews addObject:diagnostics];

    _sidebarStack = Vertical(@[], 8);
    [_sidebarStack addArrangedSubview:brand];
    [_sidebarStack setCustomSpacing:20 afterView:brand];
    for (NSView* view in navViews) {
        [_sidebarStack addArrangedSubview:view];
    }
    for (NSButton* button in _navigationButtons) {
        [button.widthAnchor
            constraintEqualToAnchor:_sidebarStack.widthAnchor].active = YES;
    }
    _sidebarStack.translatesAutoresizingMaskIntoConstraints = NO;
    [sidebarContent addSubview:_sidebarStack];
    _sidebarStackTopConstraint = [_sidebarStack.topAnchor
        constraintEqualToAnchor:sidebarContent.topAnchor
                       constant:56];
    [NSLayoutConstraint activateConstraints:@[
        [_sidebarStack.leadingAnchor
            constraintEqualToAnchor:sidebarContent.leadingAnchor
                           constant:12],
        [_sidebarStack.trailingAnchor
            constraintEqualToAnchor:sidebarContent.trailingAnchor
                           constant:-12],
        _sidebarStackTopConstraint,
        [_sidebarStack.bottomAnchor
            constraintEqualToAnchor:sidebarContent.bottomAnchor
                           constant:-14],
    ]];

    _overviewStack = [self createPageWithTitle:text::kDestinationOverview
                                      subtitle:text::kOverviewSubtitle
                                   destination:
                                       opa::management::ManagementDestination::Overview];
    _automaticStack = [self
        createPageWithTitle:text::kDestinationAutomaticUnlock
                   subtitle:text::kAutomaticSubtitle
                destination:
                    opa::management::ManagementDestination::AutomaticUnlock];
    _residentStack = [self
        createPageWithTitle:text::kDestinationResidentMode
                   subtitle:text::kResidentSubtitle
                destination:
                    opa::management::ManagementDestination::ResidentMode];
    _diagnosticsStack = [self
        createPageWithTitle:text::kDestinationDiagnostics
                   subtitle:text::kDiagnosticsSubtitle
                destination:
                    opa::management::ManagementDestination::Diagnostics];

    _titlebarMaterial = [[OPAAdaptiveMaterialView alloc]
        initWithMaterial:NSVisualEffectMaterialHeaderView];
    _titlebarMaterial.translatesAutoresizingMaskIntoConstraints = NO;
    [_contentHost addSubview:_titlebarMaterial
                  positioned:NSWindowAbove
                  relativeTo:nil];
    [NSLayoutConstraint activateConstraints:@[
        [_titlebarMaterial.leadingAnchor
            constraintEqualToAnchor:_contentHost.leadingAnchor],
        [_titlebarMaterial.trailingAnchor
            constraintEqualToAnchor:_contentHost.trailingAnchor],
        [_titlebarMaterial.topAnchor
            constraintEqualToAnchor:_contentHost.topAnchor],
        [_titlebarMaterial.heightAnchor constraintEqualToConstant:48],
    ]];

    [self buildStateSection];
    [self buildCredentialSection];
    [self buildStartupSection];
    [self buildPreferencesSection];
    [self buildActionsSection];

    for (NSStackView* stack in @[
             _overviewStack,
             _automaticStack,
             _residentStack,
             _diagnosticsStack,
         ]) {
        for (NSView* view in stack.arrangedSubviews) {
            [view.widthAnchor
                constraintEqualToAnchor:stack.widthAnchor].active = YES;
        }
        [stack.superview layoutSubtreeIfNeeded];
        const CGFloat height = std::max<CGFloat>(
            620, stack.fittingSize.height + 96);
        stack.superview.frame = NSMakeRect(
            0, 0, 680, height);
    }

    [self selectDestination:
        _runtime->session().presentation().destination];
    [self updateAdaptiveLayout];

    [self loadControlsFromPresentation];
    [self refreshPermissionState];
    [self refreshLastResult];
    [self updateStartupLabel];
    [self updateTechnicalDetails];
    [self updateControlState];
}

- (void)buildStateSection {
    _overviewTitleLabel = Label(text::kFirstConfiguration);
    _overviewTitleLabel.font =
        [NSFont systemFontOfSize:18 weight:NSFontWeightSemibold];
    _overviewStatusIcon = StatusIcon(@"总体状态");
    _overviewDetailLabel = Label(text::kFirstConfigurationDetail, true);
    _overviewPrimary =
        Button(@"设置密码", self, @selector(performOverviewAction:));
    _overviewPrimary.bezelColor = BrandAccentColor();
    _refreshButton = [NSButton
        buttonWithImage:[NSImage
            imageWithSystemSymbolName:@"arrow.clockwise"
            accessibilityDescription:text::kRefresh]
                 target:self
                 action:@selector(refreshState:)];
    _refreshButton.bezelStyle = NSBezelStyleTexturedRounded;
    _refreshButton.toolTip = text::kRefresh;
    _refreshButton.accessibilityLabel = text::kRefresh;
    _refreshButton.translatesAutoresizingMaskIntoConstraints = NO;
    [_refreshButton.widthAnchor constraintEqualToConstant:32].active = YES;
    [_refreshButton.heightAnchor constraintEqualToConstant:32].active = YES;
    [_titlebarMaterial.materialContentView addSubview:_refreshButton];
    [NSLayoutConstraint activateConstraints:@[
        [_refreshButton.trailingAnchor
            constraintEqualToAnchor:
                _titlebarMaterial.materialContentView.trailingAnchor
                           constant:-12],
        [_refreshButton.centerYAnchor
            constraintEqualToAnchor:
                _titlebarMaterial.materialContentView.centerYAnchor],
    ]];
    NSStackView* summary = Vertical(@[
        Horizontal(@[_overviewStatusIcon, _overviewTitleLabel], 8),
        _overviewDetailLabel,
        _overviewPrimary,
    ], 10);
    [_overviewStack addArrangedSubview:summary];

    _stateLabel = Label(text::kStateReading);
    _stateLabel.font =
        [NSFont systemFontOfSize:14 weight:NSFontWeightSemibold];
    _lastResultLabel =
        Label([NSString stringWithFormat:
            text::kLastResultPrefix, text::kLastResultNone]);
    _startupLabel =
        Label([NSString stringWithFormat:
            text::kStartupPrefix, text::kStartupDisabled]);
    _permissionLabel = Label(text::kFirstAuthorizationMissing, true);
    _permissionButton =
        Button(text::kFirstAuthorizationButton,
               self,
               @selector(requestAccessibility:));
    _onePasswordStatusIcon = StatusIcon(text::kOnePasswordStatus);
    _loginBehaviorStatusIcon = StatusIcon(text::kLoginBehaviorStatus);
    _credentialStatusIcon = StatusIcon(text::kCredentialStatus);
    _lastResultStatusIcon = StatusIcon(@"最近结果");
    _onePasswordSection =
        Section(text::kOnePasswordStatus, Vertical(@[
            Horizontal(@[_onePasswordStatusIcon, _stateLabel], 8),
        ]));
    _loginBehaviorSection =
        Section(text::kLoginBehaviorStatus, Vertical(@[
            Horizontal(@[_loginBehaviorStatusIcon, _startupLabel], 8),
        ]));
    _credentialSection = Section(
        text::kCredentialStatus,
        Vertical(@[
            Horizontal(@[_credentialStatusIcon, _permissionLabel], 8),
            _permissionButton,
        ]));
    _lastResultSection =
        Section(@"最近结果", Vertical(@[
            Horizontal(@[_lastResultStatusIcon, _lastResultLabel], 8),
        ]));
    [_overviewStack addArrangedSubview:_onePasswordSection];
    [_overviewStack addArrangedSubview:_loginBehaviorSection];
    [_overviewStack addArrangedSubview:_credentialSection];
    [_overviewStack addArrangedSubview:_lastResultSection];

    _overviewChecklistLabel = Label(@"", true);
    _firstConfigurationSection = Section(
        @"就绪清单", Vertical(@[_overviewChecklistLabel]));
    [_overviewStack addArrangedSubview:_firstConfigurationSection];
    NSTextField* independent = Label(text::kThirdPartyNotice, true);
    _aboutToolSection =
        Section(text::kAboutTool, Vertical(@[independent]));
    [_overviewStack addArrangedSubview:_aboutToolSection];
}

- (void)buildCredentialSection {
    _passwordField =
        [[NSSecureTextField alloc] initWithFrame:NSZeroRect];
    _passwordField.placeholderString = text::kPassword;
    _passwordField.contentType = NSTextContentTypePassword;
    _passwordField.delegate = self;
    _passwordField.accessibilityLabel = text::kPassword;
    [_passwordField.widthAnchor
        constraintGreaterThanOrEqualToConstant:280].active = YES;

    _passwordConfirmField =
        [[NSSecureTextField alloc] initWithFrame:NSZeroRect];
    _passwordConfirmField.placeholderString =
        text::kPasswordConfirm;
    _passwordConfirmField.contentType = NSTextContentTypePassword;
    _passwordConfirmField.delegate = self;
    _passwordConfirmField.accessibilityLabel = text::kPasswordConfirm;
    _passwordConfirmLabel = Label(text::kPasswordConfirm);
    _passwordConfirmLabel.hidden = YES;
    _passwordConfirmField.hidden = YES;

    _showPassword = [NSButton
        buttonWithImage:[NSImage
            imageWithSystemSymbolName:@"eye"
            accessibilityDescription:text::kShowPassword]
                 target:self
                 action:@selector(togglePasswordVisibility:)];
    _showPassword.buttonType = NSButtonTypePushOnPushOff;
    _showPassword.bezelStyle = NSBezelStyleTexturedRounded;
    _showPassword.toolTip = text::kShowPassword;
    _showPassword.accessibilityLabel = text::kShowPassword;
    _showPassword.translatesAutoresizingMaskIntoConstraints = NO;
    [_showPassword.widthAnchor constraintEqualToConstant:28].active = YES;
    [_showPassword.heightAnchor constraintEqualToConstant:28].active = YES;
    _clearPassword =
        Button(text::kClearPassword,
               self,
               @selector(clearPassword:));
    _passwordValidation = Label(text::kPasswordMismatch, true);
    _passwordValidation.textColor = NSColor.systemRedColor;
    _passwordValidation.hidden = YES;
    [_passwordField setContentHuggingPriority:NSLayoutPriorityDefaultLow
                               forOrientation:
                                   NSLayoutConstraintOrientationHorizontal];
    NSView* passwordFieldContainer =
        [[NSView alloc] initWithFrame:NSZeroRect];
    _passwordField.translatesAutoresizingMaskIntoConstraints = NO;
    [passwordFieldContainer addSubview:_passwordField];
    [passwordFieldContainer addSubview:_showPassword];
    [NSLayoutConstraint activateConstraints:@[
        [passwordFieldContainer.heightAnchor constraintEqualToConstant:32],
        [_passwordField.leadingAnchor
            constraintEqualToAnchor:passwordFieldContainer.leadingAnchor],
        [_passwordField.trailingAnchor
            constraintEqualToAnchor:passwordFieldContainer.trailingAnchor],
        [_passwordField.topAnchor
            constraintEqualToAnchor:passwordFieldContainer.topAnchor],
        [_passwordField.bottomAnchor
            constraintEqualToAnchor:passwordFieldContainer.bottomAnchor],
        [_showPassword.trailingAnchor
            constraintEqualToAnchor:passwordFieldContainer.trailingAnchor
                           constant:-2],
        [_showPassword.centerYAnchor
            constraintEqualToAnchor:passwordFieldContainer.centerYAnchor],
    ]];
    NSStackView* passwordActions = Horizontal(@[_clearPassword]);
    passwordActions.identifier = @"responsive-actions";
    NSStackView* content = Vertical(@[
        Label(text::kPassword),
        passwordFieldContainer,
        _passwordConfirmLabel,
        _passwordConfirmField,
        _passwordValidation,
        passwordActions,
        Label(text::kPlaintextNotice, true),
        Label(text::kThirdPartyNotice, true),
    ]);
    [_automaticStack addArrangedSubview:
        Section(text::kSectionCredential, content)];
}

- (void)buildStartupSection {
    _loginUnlock = Switch(
        @"", self, @selector(controlValueChanged:));
    _loginUnlock.accessibilityLabel = text::kLoginUnlock;
    _residentStartup = Switch(
        @"", self, @selector(controlValueChanged:));
    _residentStartup.accessibilityLabel = text::kResidentStartup;
    _loginDelay = [[NSTextField alloc] initWithFrame:NSZeroRect];
    _loginDelay.delegate = self;
    _loginDelay.alignment = NSTextAlignmentRight;
    _loginDelay.accessibilityLabel = text::kLoginDelay;
    [_loginDelay.widthAnchor
        constraintEqualToConstant:72].active = YES;
    _loginDelayStepper = [[NSStepper alloc] initWithFrame:NSZeroRect];
    _loginDelayStepper.minValue = 0;
    _loginDelayStepper.maxValue = 600;
    _loginDelayStepper.increment = 1;
    _loginDelayStepper.tag = 0;
    _loginDelayStepper.target = self;
    _loginDelayStepper.action = @selector(stepperChanged:);
    _loginDelayStepper.accessibilityLabel = @"调整登录延迟";
    _unlockTimeout =
        [[NSTextField alloc] initWithFrame:NSZeroRect];
    _unlockTimeout.delegate = self;
    _unlockTimeout.alignment = NSTextAlignmentRight;
    _unlockTimeout.accessibilityLabel = text::kUnlockTimeout;
    [_unlockTimeout.widthAnchor
        constraintEqualToConstant:72].active = YES;
    _unlockTimeoutStepper = [[NSStepper alloc] initWithFrame:NSZeroRect];
    _unlockTimeoutStepper.minValue = 10;
    _unlockTimeoutStepper.maxValue = 180;
    _unlockTimeoutStepper.increment = 1;
    _unlockTimeoutStepper.tag = 1;
    _unlockTimeoutStepper.target = self;
    _unlockTimeoutStepper.action = @selector(stepperChanged:);
    _unlockTimeoutStepper.accessibilityLabel = @"调整解锁超时";
    NSStackView* delayControl = Horizontal(@[
        _loginDelay,
        _loginDelayStepper,
        Label(@"秒", true),
    ]);
    NSStackView* timeoutControl = Horizontal(@[
        _unlockTimeout,
        _unlockTimeoutStepper,
        Label(@"秒", true),
    ]);
    NSStackView* automaticContent = Vertical(@[
        SettingRow(
            text::kLoginUnlock,
            @"使用已保存密码在登录后执行一次 Automatic Unlock。",
            _loginUnlock),
        SettingRow(
            text::kLoginDelay,
            @"关闭登录解锁时保留该数值。",
            delayControl),
        SettingRow(
            text::kUnlockTimeout,
            @"等待受支持锁定窗口的最长时间。",
            timeoutControl),
    ]);
    [_automaticStack addArrangedSubview:
        Section(@"登录解锁", automaticContent)];
    [_residentStack addArrangedSubview:
        Section(@"登录后驻留", Vertical(@[
            SettingRow(
                text::kResidentStartup,
                @"这不会自动启用 Login Unlock。",
                _residentStartup),
        ]))];
}

- (void)buildPreferencesSection {
    _closePreference =
        [[NSPopUpButton alloc] initWithFrame:NSZeroRect
                                  pullsDown:NO];
    [_closePreference addItemsWithTitles:@[
        text::kCloseAsk,
        text::kCloseExit,
        text::kCloseResident,
    ]];
    _closePreference.target = self;
    _closePreference.action =
        @selector(controlValueChanged:);
    _closePreference.accessibilityLabel = text::kCloseBehavior;
    NSStackView* content = Vertical(@[
        SettingRow(
            text::kCloseBehavior,
            @"选择退出、每次询问或继续 Resident Mode。",
            _closePreference),
    ]);
    [_residentStack addArrangedSubview:
        Section(text::kSectionPreferences, content)];
    [_residentStack addArrangedSubview:
        Section(@"当前状态", Vertical(@[
            Label(@"Resident Mode 可从 macOS 菜单栏进入。", true),
        ]))];
}

- (void)buildActionsSection {
    _saveApply =
        Button(text::kSaveApply, self, @selector(saveApply:));
    _saveApply.keyEquivalent = @"\r";
    _saveApply.bezelColor = BrandAccentColor();
    _discardDraft =
        Button(text::kDiscardChanges, self, @selector(discardDraft:));
    _actionBarLabel = Label(text::kSettingsCurrent, true);
    NSView* spacer = [[NSView alloc] initWithFrame:NSZeroRect];
    [spacer setContentHuggingPriority:1
                      forOrientation:
                          NSLayoutConstraintOrientationHorizontal];
    _actionBarStack = Horizontal(@[
        _actionBarLabel,
        spacer,
        _discardDraft,
        _saveApply,
    ], 10);
    _actionBarStack.translatesAutoresizingMaskIntoConstraints = NO;
    [_actionBarMaterial.materialContentView addSubview:_actionBarStack];
    [NSLayoutConstraint activateConstraints:@[
        [_actionBarStack.leadingAnchor
            constraintEqualToAnchor:
                _actionBarMaterial.materialContentView.leadingAnchor
                           constant:20],
        [_actionBarStack.trailingAnchor
            constraintEqualToAnchor:
                _actionBarMaterial.materialContentView.trailingAnchor
                           constant:-20],
        [_actionBarStack.centerYAnchor
            constraintEqualToAnchor:
                _actionBarMaterial.materialContentView.centerYAnchor],
    ]];
    _unlockNow =
        Button(text::kUnlockNow, self, @selector(unlockFromWindow:));
    _cancelUnlock =
        Button(text::kCancel, self, @selector(cancelUnlock:));
    _repairStartup =
        Button(text::kRepairStartup, self, @selector(repairStartup:));
    NSButton* openLogin =
        Button(text::kOpenLoginSettings,
               self,
               @selector(openLoginItemsSettings:));
    _reloadSettings =
        Button(text::kReload, self, @selector(reloadSettings:));
    NSButton* openFolder =
        Button(text::kOpenFolder, self, @selector(openSettingsFolder:));
    _resetSettings =
        Button(text::kReset, self, @selector(resetSettings:));
    _resetSettings.contentTintColor = NSColor.systemRedColor;
    _copyDiagnostics =
        Button(@"复制诊断", self, @selector(copyDiagnostics:));
    [_automaticStack addArrangedSubview:
        Section(@"测试", Vertical(@[
            Horizontal(@[_unlockNow, _cancelUnlock]),
            Label(@"使用已保存的设置，不会改变登录行为。", true),
        ]))];

    _technicalToggle = Checkbox(
        text::kTechnicalShow,
        self,
        @selector(toggleTechnicalDetails:));
    _technicalLabel = Label(@"", true);
    _technicalLabel.hidden = YES;
    NSStackView* rowOne = Horizontal(@[_copyDiagnostics, _technicalToggle]);
    NSStackView* rowTwo =
        Horizontal(@[_repairStartup, openLogin]);
    NSStackView* rowThree =
        Horizontal(@[_reloadSettings, openFolder]);
    rowTwo.identifier = @"responsive-actions";
    rowThree.identifier = @"responsive-actions";
    rowOne.identifier = @"responsive-actions";
    const auto& locations = _runtime->storageLocations();
    NSTextField* settingsPath = Label(
        FromUtf8(locations.settingsFile.string()), true);
    NSTextField* resultPath = Label(
        FromUtf8(locations.statusFile.string()), true);
    [_diagnosticsStack addArrangedSubview:
        Section(@"诊断摘要", Vertical(@[rowOne, _technicalLabel]))];
    [_diagnosticsStack addArrangedSubview:
        Section(@"本地文件与登录项", Vertical(@[
            LabeledRow(@"Settings File", settingsPath),
            LabeledRow(@"Last Result", resultPath),
            rowTwo,
            rowThree,
        ]))];
    [_diagnosticsStack addArrangedSubview:
        Section(@"重置损坏设置", Vertical(@[
            Label(@"清除密码和全部偏好，不删除辅助功能授权历史。", true),
            _resetSettings,
        ]))];
}

- (void)navigationSelected:(NSButton*)sender {
    [self selectDestination:
        static_cast<opa::management::ManagementDestination>(sender.tag)];
}

- (void)selectDestination:
    (opa::management::ManagementDestination)destination {
    _runtime->session().selectDestination(destination);
    const NSInteger selected = static_cast<NSInteger>(destination);
    const NSInteger previous = _selectedDestinationIndex;
    _selectedDestinationIndex = selected;
    for (NSInteger index = 0;
         index < static_cast<NSInteger>(_pageScrollViews.count);
         ++index) {
        NSButton* button =
            _navigationButtons[static_cast<NSUInteger>(index)];
        button.state = index == selected
            ? NSControlStateValueOn
            : NSControlStateValueOff;
        button.bezelColor = index == selected
            ? [BrandAccentColor() colorWithAlphaComponent:
                  _increasedContrast ? 0.34 : 0.22]
            : nil;
        button.contentTintColor = index == selected
            ? BrandAccentColor()
            : NSColor.labelColor;
    }

    NSScrollView* selectedPage =
        _pageScrollViews[static_cast<NSUInteger>(selected)];
    NSScrollView* previousPage =
        previous != NSNotFound && previous >= 0 &&
            previous < static_cast<NSInteger>(_pageScrollViews.count)
        ? _pageScrollViews[static_cast<NSUInteger>(previous)]
        : nil;
    const BOOL selectedPageWasHidden = selectedPage.hidden;
    for (NSInteger index = 0;
         index < static_cast<NSInteger>(_pageScrollViews.count);
         ++index) {
        NSScrollView* page =
            _pageScrollViews[static_cast<NSUInteger>(index)];
        if (page != selectedPage && page != previousPage) {
            page.hidden = YES;
            page.alphaValue = 1.0;
        }
    }
    selectedPage.hidden = NO;
    [_contentHost addSubview:selectedPage
                  positioned:NSWindowBelow
                  relativeTo:_titlebarMaterial];
    if (previousPage == nil || previousPage == selectedPage ||
        _reducedMotion || !_window.visible) {
        if (previousPage != nil && previousPage != selectedPage) {
            previousPage.hidden = YES;
            previousPage.alphaValue = 1.0;
        }
        selectedPage.alphaValue = 1.0;
        return;
    }

    previousPage.hidden = NO;
    if (selectedPageWasHidden) {
        selectedPage.alphaValue = 0.0;
    }
    __weak OPAAppDelegate* weakSelf = self;
    [NSAnimationContext runAnimationGroup:^(NSAnimationContext* context) {
        context.duration = 0.14;
        context.allowsImplicitAnimation = YES;
        previousPage.animator.alphaValue = 0.0;
        selectedPage.animator.alphaValue = 1.0;
    } completionHandler:^{
        OPAAppDelegate* strongSelf = weakSelf;
        if (strongSelf == nil ||
            strongSelf->_selectedDestinationIndex != selected) {
            return;
        }
        previousPage.alphaValue = 1.0;
        previousPage.hidden = YES;
        selectedPage.alphaValue = 1.0;
    }];
}

- (int)logicalWindowWidth {
    return _window == nil
        ? 960
        : std::max(1, static_cast<int>(
              std::lround(_window.frame.size.width)));
}

- (int)logicalWindowHeight {
    return _window == nil
        ? 680
        : std::max(1, static_cast<int>(
              std::lround(_window.frame.size.height)));
}

- (opa::domain::WindowPlacement)capturedWindowPlacement {
    opa::domain::AppSettings snapshot;
    snapshot.window = _runtime->session().state().currentWindowPlacement;
    [self captureWindowPlacement:snapshot];
    return snapshot.window;
}

- (void)updatePaneCommandForSidebar:
    (const opa::domain::SidebarPresentationState&)sidebar {
    const bool preferenceExpanded =
        sidebar.preference.form == opa::domain::SidebarForm::Expanded;
    const bool constrained =
        [self logicalWindowWidth] <
        opa::domain::kSidebarForcedCompactBreakpoint;
    NSString* action = nil;
    if (constrained) {
        action = preferenceExpanded
            ? @"在较宽窗口中保持紧凑导航侧栏"
            : @"在较宽窗口中展开导航侧栏";
    } else {
        action = preferenceExpanded
            ? @"收起导航侧栏"
            : @"展开导航侧栏";
    }
    _paneToggle.toolTip = action;
    _paneToggle.accessibilityLabel = action;
    _paneToggle.accessibilityValue = constrained
        ? (preferenceExpanded
               ? @"因窗口宽度临时收起；偏好为展开"
               : @"已收起；偏好为紧凑")
        : (sidebar.effectiveForm == opa::domain::SidebarForm::Compact
               ? @"已收起"
               : @"已展开");
    _paneToggle.image = SymbolImage(
        preferenceExpanded ? @"chevron.left" : @"chevron.right",
        @"sidebar.left",
        action);
}

- (void)applySidebarPresentationAnimated:(BOOL)animated {
    if (_window == nil || _splitView == nil || _sidebarMaterial == nil) {
        return;
    }
    const int windowWidth = [self logicalWindowWidth];
    const int windowHeight = [self logicalWindowHeight];
    const auto presentation =
        _runtime->session().presentation(windowWidth);
    const auto layout = opa::macos::ResolveMacManagementLayout({
        windowWidth,
        windowHeight,
        presentation.destination,
        presentation.sidebar,
    });
    _compactSidebar = layout.compact;
    _sidebarStack.alignment = layout.compact
        ? NSLayoutAttributeCenterX
        : NSLayoutAttributeLeading;
    _sidebarBrandLabel.hidden = layout.compact;
    _sidebarGroupLabel.hidden = layout.compact;
    _paneToggleTopConstraint.constant = layout.paneCommandTop;
    _sidebarStackTopConstraint.constant = layout.sidebarContentTop;
    if (layout.compact) {
        _paneToggleTrailingConstraint.active = NO;
        _paneToggleCenterConstraint.active = YES;
    } else {
        _paneToggleCenterConstraint.active = NO;
        _paneToggleTrailingConstraint.active = YES;
    }
    [self updatePaneCommandForSidebar:presentation.sidebar];

    NSArray<NSString*>* titles = @[
        text::kDestinationOverview,
        text::kDestinationAutomaticUnlock,
        text::kDestinationResidentMode,
        text::kDestinationDiagnostics,
    ];
    for (NSUInteger index = 0;
         index < _navigationButtons.count;
         ++index) {
        NSButton* button = _navigationButtons[index];
        button.title = layout.compact ? @"" : titles[index];
        button.imagePosition = layout.compact
            ? NSImageOnly
            : NSImageLeading;
        button.alignment = layout.compact
            ? NSTextAlignmentCenter
            : NSTextAlignmentLeft;
    }

    _splitView.dividerTrackingEnabled = layout.dividerVisible;
    _applyingSidebarLayout = true;
    if (!_dividerTracking) {
        const CGFloat targetWidth = layout.sidebarWidth;
        [_window.contentView layoutSubtreeIfNeeded];
        [_sidebarAnimator
            setWidth:targetWidth
        forSplitView:_splitView
            animated:animated && !_reducedMotion && _window.visible];
    }
    _applyingSidebarLayout = false;

    for (NSUInteger index = 0;
         index < _pageScrollViews.count;
         ++index) {
        NSScrollView* page = _pageScrollViews[index];
        const auto pageLayout = opa::macos::ResolveMacManagementLayout({
            windowWidth,
            windowHeight,
            static_cast<opa::management::ManagementDestination>(index),
            presentation.sidebar,
        });
        UpdateResponsiveStacks(
            page.documentView, pageLayout.stackSettingRows);
        NSStackView* stack = static_cast<NSStackView*>(
            page.documentView.subviews.firstObject);
        [page.documentView layoutSubtreeIfNeeded];
        if ([stack isKindOfClass:NSStackView.class]) {
            const CGFloat height = std::max<CGFloat>({
                page.contentSize.height,
                stack.fittingSize.height + 80,
                static_cast<CGFloat>(pageLayout.minimumDocumentHeight),
            });
            page.documentView.frame = NSMakeRect(
                0, 0, page.contentSize.width, height);
        }
    }
}

- (void)updateAdaptiveLayout {
    [self applySidebarPresentationAnimated:NO];
}

- (void)toggleSidebar:(id)sender {
    static_cast<void>(sender);
    auto sidebar =
        _runtime->session().state().currentSidebarPresentation;
    sidebar.form = sidebar.form == opa::domain::SidebarForm::Expanded
        ? opa::domain::SidebarForm::Compact
        : opa::domain::SidebarForm::Expanded;
    const auto current = _runtime->session().presentation(
        [self logicalWindowWidth]).sidebar;
    if (sidebar.form == opa::domain::SidebarForm::Expanded &&
        !sidebar.expandedWidth) {
        sidebar.expandedWidth = current.effectiveExpandedWidth;
    }
    const opa::domain::WindowPlacement window =
        [self capturedWindowPlacement];
    _runtime->session().updatePresentationSettings(window, sidebar);
    [self applySidebarPresentationAnimated:YES];
    auto saved = _runtime->session().savePresentationSettings(window, sidebar);
    _presentationSaveError = !saved
        ? std::optional<opa::application::Error>(saved.error())
        : std::nullopt;
    [self updateTechnicalDetails];
    [self updateActionBarFeedbackForDraftPhase:
        _runtime->session().presentation().draftPhase];
    NSAccessibilityPostNotification(
        _paneToggle, NSAccessibilityValueChangedNotification);
}

- (void)splitViewWillBeginDividerTracking:
    (OPAResizableSplitView*)splitView {
    static_cast<void>(splitView);
    const auto sidebar = _runtime->session().presentation(
        [self logicalWindowWidth]).sidebar;
    if (sidebar.effectiveForm != opa::domain::SidebarForm::Expanded ||
        sidebar.forcedCompact) {
        return;
    }
    _dividerTracking = true;
    [_sidebarAnimator stopAnimation];
    _dividerStartWidth = std::clamp<CGFloat>(
        _sidebarMaterial.frame.size.width,
        opa::domain::kSidebarMinimumExpandedWidth,
        opa::domain::kSidebarMaximumExpandedWidth);
}

- (void)splitViewDidEndDividerTracking:
            (OPAResizableSplitView*)splitView
                              cancelled:(BOOL)cancelled {
    static_cast<void>(splitView);
    if (!_dividerTracking) {
        return;
    }
    CGFloat width = cancelled
        ? _dividerStartWidth
        : _sidebarMaterial.frame.size.width;
    width = std::clamp<CGFloat>(
        width,
        opa::domain::kSidebarMinimumExpandedWidth,
        opa::domain::kSidebarMaximumExpandedWidth);
    auto sidebar =
        _runtime->session().state().currentSidebarPresentation;
    sidebar.expandedWidth = static_cast<int>(std::lround(width));
    _dividerTracking = false;
    [_sidebarAnimator setWidth:width
                  forSplitView:_splitView
                      animated:NO];
    const opa::domain::WindowPlacement window =
        [self capturedWindowPlacement];
    _runtime->session().updatePresentationSettings(window, sidebar);
    if (!cancelled) {
        auto saved =
            _runtime->session().savePresentationSettings(window, sidebar);
        _presentationSaveError = !saved
            ? std::optional<opa::application::Error>(saved.error())
            : std::nullopt;
    }
    [self updateTechnicalDetails];
    [self updateControlState];
}

- (CGFloat)splitView:(NSSplitView*)splitView
    constrainMinCoordinate:(CGFloat)proposedMinimumPosition
           ofSubviewAt:(NSInteger)dividerIndex {
    static_cast<void>(splitView);
    static_cast<void>(proposedMinimumPosition);
    static_cast<void>(dividerIndex);
    if (_sidebarAnimator.isAnimating) {
        return opa::domain::kSidebarCompactWidth;
    }
    return _splitView.dividerTrackingEnabled
        ? opa::domain::kSidebarMinimumExpandedWidth
        : opa::domain::kSidebarCompactWidth;
}

- (CGFloat)splitView:(NSSplitView*)splitView
    constrainMaxCoordinate:(CGFloat)proposedMaximumPosition
           ofSubviewAt:(NSInteger)dividerIndex {
    static_cast<void>(splitView);
    static_cast<void>(proposedMaximumPosition);
    static_cast<void>(dividerIndex);
    if (_sidebarAnimator.isAnimating) {
        return opa::domain::kSidebarMaximumExpandedWidth;
    }
    return _splitView.dividerTrackingEnabled
        ? opa::domain::kSidebarMaximumExpandedWidth
        : opa::domain::kSidebarCompactWidth;
}

- (BOOL)splitView:(NSSplitView*)splitView
    canCollapseSubview:(NSView*)subview {
    static_cast<void>(splitView);
    static_cast<void>(subview);
    return NO;
}

- (BOOL)splitView:(NSSplitView*)splitView
    shouldAdjustSizeOfSubview:(NSView*)view {
    static_cast<void>(splitView);
    return view != _sidebarMaterial;
}

- (void)splitViewDidResizeSubviews:(NSNotification*)notification {
    static_cast<void>(notification);
    if (!_dividerTracking || _applyingSidebarLayout) {
        return;
    }
    const int width = static_cast<int>(std::lround(
        std::clamp<CGFloat>(
            _sidebarMaterial.frame.size.width,
            opa::domain::kSidebarMinimumExpandedWidth,
            opa::domain::kSidebarMaximumExpandedWidth)));
    auto sidebar =
        _runtime->session().state().currentSidebarPresentation;
    sidebar.expandedWidth = width;
    _runtime->session().updatePresentationSettings(
        [self capturedWindowPlacement], sidebar);
    [self applySidebarPresentationAnimated:NO];
}

- (void)refreshAccessibilityDisplayOptions {
    NSWorkspace* workspace = NSWorkspace.sharedWorkspace;
    _reducedMotion = workspace.accessibilityDisplayShouldReduceMotion;
    _increasedContrast =
        workspace.accessibilityDisplayShouldIncreaseContrast;
    [_sidebarMaterial updateMaterialForAccessibility];
    [_titlebarMaterial updateMaterialForAccessibility];
    [_actionBarMaterial updateMaterialForAccessibility];
    if (_window != nil) {
        [self applySidebarPresentationAnimated:NO];
        [self selectDestination:
            _runtime->session().presentation().destination];
    }
}

- (void)announceStatusIfChanged:(NSString*)message {
    if (_window == nil || !_window.visible || message.length == 0 ||
        [_lastAccessibilityAnnouncement isEqualToString:message]) {
        return;
    }
    _lastAccessibilityAnnouncement = [message copy];
    NSAccessibilityPostNotificationWithUserInfo(
        _window,
        NSAccessibilityAnnouncementRequestedNotification,
        @{
            NSAccessibilityAnnouncementKey : message,
            NSAccessibilityPriorityKey : @(NSAccessibilityPriorityMedium),
        });
}

- (void)accessibilityDisplayOptionsChanged:
    (NSNotification*)notification {
    static_cast<void>(notification);
    [self refreshAccessibilityDisplayOptions];
}

- (void)windowDidResize:(NSNotification*)notification {
    static_cast<void>(notification);
    [self updateAdaptiveLayout];
}

- (void)stepperChanged:(NSStepper*)sender {
    if (sender.tag == 0) {
        _loginDelay.integerValue = sender.integerValue;
    } else {
        _unlockTimeout.integerValue = sender.integerValue;
    }
    [self syncDraft];
}

- (void)discardDraft:(id)sender {
    static_cast<void>(sender);
    [self loadControlsFromPresentation];
    _runtime->session().updateDraft(
        _runtime->session().state().savedSettings);
    _passwordValidation.hidden = YES;
    [self updateControlState];
}

- (void)performOverviewAction:(id)sender {
    static_cast<void>(sender);
    using opa::management::ManagementDestination;
    using opa::management::PresentationAction;
    switch (_runtime->session().presentation().contextualAction) {
        case PresentationAction::InspectDamagedSettings:
        case PresentationAction::InspectStartup:
        case PresentationAction::InspectTarget:
            [self selectDestination:ManagementDestination::Diagnostics];
            return;
        case PresentationAction::FocusPassword:
            [self selectDestination:ManagementDestination::AutomaticUnlock];
            [_window makeFirstResponder:_passwordField];
            return;
        case PresentationAction::RequestFirstAuthorization:
        case PresentationAction::RecoverPermission:
            [self requestAccessibility:nil];
            return;
        case PresentationAction::RepairStartup:
            [self repairStartup:nil];
            return;
        case PresentationAction::CancelUnlock:
            [self cancelUnlock:nil];
            return;
        case PresentationAction::ManualUnlockTest:
            [self unlockFromWindow:nil];
            return;
        case PresentationAction::SaveAndApply:
            [self saveApply:nil];
            return;
        case PresentationAction::None:
            return;
    }
}

- (void)loadControlsFromPresentation {
    if (_window == nil) {
        return;
    }
    _loadingControls = true;
    const auto& state = _runtime->session().state();
    const opa::domain::AppSettings& settings =
        state.settingsUsable
        ? state.savedSettings
        : opa::domain::AppSettings{};
    NSString* password = FromUtf8(settings.password);
    _passwordField.stringValue = password;
    _passwordConfirmField.stringValue = password;
    _passwordConfirmLabel.hidden = YES;
    _passwordConfirmField.hidden = YES;
    _loginUnlock.state =
        settings.loginUnlock ? NSControlStateValueOn
                             : NSControlStateValueOff;
    _residentStartup.state =
        settings.residentStartup ? NSControlStateValueOn
                                 : NSControlStateValueOff;
    _loginDelay.integerValue = settings.loginDelaySeconds;
    _loginDelayStepper.integerValue = settings.loginDelaySeconds;
    _unlockTimeout.integerValue =
        settings.unlockTimeoutSeconds;
    _unlockTimeoutStepper.integerValue = settings.unlockTimeoutSeconds;
    [_closePreference selectItemAtIndex:
        static_cast<NSInteger>(settings.closePreference)];
    _passwordValidation.hidden = YES;
    _loadingControls = false;
}

- (std::optional<opa::domain::AppSettings>)
    settingsFromControlsShowingError:(BOOL)showError {
    if (_window == nil) {
        return std::nullopt;
    }
    std::string password = ToUtf8(_passwordField.stringValue);
    std::string confirmation =
        ToUtf8(_passwordConfirmField.stringValue);
    if (password != confirmation) {
        WipeString(password);
        WipeString(confirmation);
        _passwordValidation.stringValue = text::kPasswordMismatch;
        _passwordValidation.hidden = NO;
        if (showError) {
            [self selectDestination:
                opa::management::ManagementDestination::AutomaticUnlock];
            [_window makeFirstResponder:_passwordConfirmField];
        }
        return std::nullopt;
    }
    WipeString(confirmation);

    opa::domain::AppSettings settings =
        _runtime->session().state().settingsUsable
        ? _runtime->session().state().savedSettings
        : opa::domain::AppSettings{};
    settings.password = std::move(password);
    settings.loginUnlock =
        _loginUnlock.state == NSControlStateValueOn;
    settings.residentStartup =
        _residentStartup.state == NSControlStateValueOn;
    settings.loginDelaySeconds =
        std::clamp<int>(
            static_cast<int>(_loginDelay.integerValue),
            0,
            600);
    settings.unlockTimeoutSeconds =
        std::clamp<int>(
            static_cast<int>(_unlockTimeout.integerValue),
            10,
            180);
    settings.closePreference =
        static_cast<opa::domain::ClosePreference>(
            _closePreference.indexOfSelectedItem);

    if (auto validation =
            opa::domain::ValidateSettings(settings);
        !validation) {
        if (showError) {
            NSString* detail = [NSString stringWithFormat:
                @"设置校验代码 %d",
                static_cast<int>(validation.error().code)];
            _passwordValidation.stringValue = [NSString stringWithFormat:
                text::kInvalidSettings, detail];
            _passwordValidation.hidden = NO;
            [self selectDestination:
                opa::management::ManagementDestination::AutomaticUnlock];
        }
        WipeString(settings.password);
        return std::nullopt;
    }
    return settings;
}

- (void)syncDraft {
    if (_loadingControls || _window == nil) {
        return;
    }
    auto settings =
        [self settingsFromControlsShowingError:NO];
    if (settings) {
        _passwordValidation.hidden = YES;
        _runtime->session().updateDraft(std::move(*settings));
    } else {
        _runtime->session().markDraftInvalid();
    }
    [self updateControlState];
}

- (void)controlTextDidChange:(NSNotification*)notification {
    if (notification.object == _passwordField) {
        _passwordConfirmLabel.hidden = NO;
        _passwordConfirmField.hidden = NO;
    }
    [self syncDraft];
}

- (void)controlValueChanged:(id)sender {
    static_cast<void>(sender);
    [self syncDraft];
}

- (void)togglePasswordVisibility:(id)sender {
    static_cast<void>(sender);
    const BOOL visible =
        _showPassword.state == NSControlStateValueOn;
    [(NSSecureTextFieldCell*)_passwordField.cell
        setEchosBullets:!visible];
    [(NSSecureTextFieldCell*)_passwordConfirmField.cell
        setEchosBullets:!visible];
    _showPassword.image = [NSImage
        imageWithSystemSymbolName:(visible ? @"eye.slash" : @"eye")
        accessibilityDescription:text::kShowPassword];
}

- (void)maskPassword {
    if (_showPassword == nil) {
        return;
    }
    _showPassword.state = NSControlStateValueOff;
    [(NSSecureTextFieldCell*)_passwordField.cell
        setEchosBullets:YES];
    [(NSSecureTextFieldCell*)_passwordConfirmField.cell
        setEchosBullets:YES];
    _showPassword.image = [NSImage
        imageWithSystemSymbolName:@"eye"
        accessibilityDescription:text::kShowPassword];
}

- (void)clearPassword:(id)sender {
    static_cast<void>(sender);
    _passwordField.stringValue = @"";
    _passwordConfirmField.stringValue = @"";
    [self maskPassword];
    [self syncDraft];
    [_window makeFirstResponder:_passwordField];
}

- (void)toggleTechnicalDetails:(id)sender {
    static_cast<void>(sender);
    const BOOL visible =
        _technicalToggle.state == NSControlStateValueOn;
    _technicalLabel.hidden = !visible;
    _technicalToggle.title =
        visible ? text::kTechnicalHide : text::kTechnicalShow;
}

- (void)copyDiagnostics:(id)sender {
    static_cast<void>(sender);
    [self updateTechnicalDetails];
    NSPasteboard* pasteboard = NSPasteboard.generalPasteboard;
    [pasteboard clearContents];
    [pasteboard setString:_technicalLabel.stringValue
                  forType:NSPasteboardTypeString];
}

- (void)updateCredentialStatus {
    if (_permissionLabel == nil) {
        return;
    }
    const bool passwordSaved =
        _runtime->session().state().settingsExist &&
        !_runtime->session().state().savedSettings.password.empty();
    NSString* credential = passwordSaved
        ? @"密码已保存，本地未受静态保护。"
        : @"尚未保存密码。";
    const auto guidance = opa::macos::AccessibilityGuidanceFor(
        _runtime->accessibility());
    NSString* permission = nil;
    switch (guidance) {
        case opa::macos::AccessibilityGuidance::Granted:
            permission = text::kPermissionGranted;
            _permissionLabel.textColor = NSColor.secondaryLabelColor;
            _permissionButton.hidden = YES;
            break;
        case opa::macos::AccessibilityGuidance::FirstAuthorization:
            permission = text::kFirstAuthorizationMissing;
            _permissionLabel.textColor = NSColor.systemOrangeColor;
            _permissionButton.title = text::kFirstAuthorizationButton;
            _permissionButton.hidden = NO;
            break;
        case opa::macos::AccessibilityGuidance::PermissionRecovery:
            permission = text::kPermissionRecoveryInstructions;
            _permissionLabel.textColor = NSColor.systemOrangeColor;
            _permissionButton.title = text::kPermissionRecoveryButton;
            _permissionButton.hidden = NO;
            break;
    }
    _permissionLabel.stringValue = [NSString stringWithFormat:
        @"%@\n%@", credential, permission];
    const bool ready = passwordSaved &&
        guidance == opa::macos::AccessibilityGuidance::Granted;
    UpdateStatusIcon(
        _credentialStatusIcon,
        ready ? @"checkmark.circle.fill" : @"exclamationmark.circle.fill",
        @"info.circle",
        ready ? @"凭据与权限已就绪" : @"凭据或权限需要处理",
        ready ? BrandAccentColor() : NSColor.systemOrangeColor);
}

- (void)applyAccessibilityState:
    (opa::macos::AccessibilityAuthorizationState)state {
    static_cast<void>(_runtime->applyAccessibility(std::move(state)));
    if (_permissionLabel == nil) {
        return;
    }
    [self updateCredentialStatus];
    [self updateTechnicalDetails];
    [self updateControlState];
}

- (void)refreshPermissionState {
    if (_runtime->lifecycle().stopping()) {
        return;
    }
    [self applyAccessibilityState:
        opa::macos::ObserveAccessibilityAuthorization()];
}

- (void)requestAccessibility:(id)sender {
    static_cast<void>(sender);
    [self refreshPermissionState];
    const auto guidance = opa::macos::AccessibilityGuidanceFor(
        _runtime->accessibility());
    if (guidance == opa::macos::AccessibilityGuidance::Granted) {
        [self startProbe];
        return;
    }
    if (opa::macos::AccessibilityGuidanceMayRequestAuthorization(
            guidance)) {
        [self applyAccessibilityState:
            opa::macos::RequestInitialAccessibilityAuthorization()];
    }
    NSURL* url = [NSURL URLWithString:
        @"x-apple.systempreferences:"
         "com.apple.preference.security?Privacy_Accessibility"];
    if (url != nil) {
        [NSWorkspace.sharedWorkspace openURL:url];
    }
    __weak OPAAppDelegate* weakSelf = self;
    dispatch_after(
        dispatch_time(
            DISPATCH_TIME_NOW,
            static_cast<int64_t>(1 * NSEC_PER_SEC)),
        dispatch_get_main_queue(), ^{
            [weakSelf refreshPermissionState];
        });
}

- (void)applicationBecameActive:(NSNotification*)notification {
    static_cast<void>(notification);
    if (_runtime->lifecycle().stopping()) {
        return;
    }
    [self refreshPermissionState];
    if (_runtime->accessibility().trusted &&
        _window != nil && _window.visible && !_window.miniaturized) {
        [self startProbe];
    }
}

- (void)refreshLastResult {
    const opa::management::ManagementPresentationState& state =
        _runtime->session().state();
    NSString* localized = state.lastResultError
        ? text::kLastResultUnavailable
        : LocalizedStatus(state.lastResult);
    if (_lastResultLabel != nil) {
        _lastResultLabel.stringValue =
            [NSString stringWithFormat:
                text::kLastResultPrefix, localized];
        const bool failed = state.lastResultError.has_value() ||
            state.lastResult.starts_with("fatal_") ||
            state.lastResult == "settings_invalid";
        const bool succeeded =
            state.lastResult == "unlock_success" ||
            state.lastResult == "already_unlocked" ||
            state.lastResult == "settings_saved" ||
            state.lastResult == "startup_repaired";
        UpdateStatusIcon(
            _lastResultStatusIcon,
            failed ? @"exclamationmark.circle.fill"
                   : (succeeded ? @"checkmark.circle.fill" : @"info.circle.fill"),
            @"info.circle",
            failed ? @"最近操作失败"
                   : (succeeded ? @"最近操作成功" : @"最近操作结果"),
            failed ? NSColor.systemOrangeColor
                   : (succeeded ? BrandAccentColor()
                                : NSColor.secondaryLabelColor));
    }
    [self updateResidentSurfacePresentation];
}

- (void)updateResidentSurfacePresentation {
    if (_residentSurface == nullptr) {
        return;
    }
    const auto& state = _runtime->session().state();
    NSString* localized = state.lastResultError
        ? text::kLastResultUnavailable
        : LocalizedStatus(state.lastResult);
    opa::macos::ResidentSurfacePresentation presentation;
    presentation.unlockEnabled =
        state.settingsUsable &&
        state.settingsExist &&
        !state.savedSettings.password.empty() &&
        state.savedSettings.plaintextRiskAcknowledged &&
        !state.unlockRunning;
    presentation.lastResult = ToUtf8(localized);
    _residentSurface->update(presentation);
}

- (void)updateStartupLabel {
    if (_startupLabel == nil) {
        return;
    }
    const opa::application::StartupState& startup =
        _runtime->session().state().startup;
    const opa::domain::AppSettings& settings =
        _runtime->session().state().savedSettings;
    NSString* loginUnlock = settings.loginUnlock
        ? @"自动解锁开启"
        : @"自动解锁关闭";
    NSString* residentStartup = settings.residentStartup
        ? @"驻留模式开启"
        : @"驻留模式关闭";
    _startupLabel.stringValue =
        [NSString stringWithFormat:
            @"%@ · %@\n登录项：%@",
            loginUnlock,
            residentStartup,
            StartupDescription(startup)];
    _startupLabel.textColor =
        startup.matches
        ? NSColor.labelColor
        : NSColor.systemOrangeColor;
    UpdateStatusIcon(
        _loginBehaviorStatusIcon,
        startup.matches ? @"checkmark.circle.fill" : @"exclamationmark.triangle.fill",
        @"info.circle",
        startup.matches ? @"登录行为与系统一致" : @"登录行为需要处理",
        startup.matches ? BrandAccentColor() : NSColor.systemOrangeColor);
}

- (void)updateTechnicalDetails {
    if (_technicalLabel == nil) {
        return;
    }
    const auto& state = _runtime->session().state();
    opa::domain::UnlockObservation observation;
    if (state.lastObservation) {
        observation = *state.lastObservation;
    }
    const opa::domain::UnlockDiagnostics& diagnostics =
        observation.diagnostics;
    NSString* startupDiagnostic =
        FromUtf8(state.startup.diagnostic);
    if (startupDiagnostic.length == 0) {
        startupDiagnostic = text::kNoDiagnostic;
    }
    NSString* errorDiagnostic = text::kNoDiagnostic;
    if (state.lastError) {
        errorDiagnostic =
            FromUtf8(state.lastError->diagnostic);
        if (errorDiagnostic.length == 0) {
            errorDiagnostic =
                ErrorDescription(*state.lastError);
        }
    } else if (_loadError) {
        errorDiagnostic = FromUtf8(_loadError->diagnostic);
        if (errorDiagnostic.length == 0) {
            errorDiagnostic = ErrorDescription(*_loadError);
        }
    } else if (_presentationSaveError) {
        errorDiagnostic = FromUtf8(_presentationSaveError->diagnostic);
        if (errorDiagnostic.length == 0) {
            errorDiagnostic = ErrorDescription(*_presentationSaveError);
        }
    }
    NSString* accessibilityHistoryDiagnostic = text::kNoDiagnostic;
    if (_runtime->accessibility().historyError) {
        accessibilityHistoryDiagnostic = FromUtf8(
            _runtime->accessibility().historyError->diagnostic);
        if (_runtime->accessibility().historyError->nativeCode != 0) {
            accessibilityHistoryDiagnostic =
                [NSString stringWithFormat:
                    @"%@ (%d)",
                    accessibilityHistoryDiagnostic,
                    _runtime->accessibility().historyError->nativeCode];
        }
    }
    _technicalLabel.stringValue =
        [NSString stringWithFormat:
            text::kTechnicalFormat,
            diagnostics.verifiedProcessCount,
            diagnostics.visibleWindowCount,
            diagnostics.rawPasswordElementCount,
            diagnostics.supportedLockWindowCount,
            diagnostics.submitElementCount,
            startupDiagnostic,
            accessibilityHistoryDiagnostic,
            errorDiagnostic];
}

- (void)updateActionBarFeedbackForDraftPhase:
    (opa::management::DraftPhase)phase {
    NSString* value = text::kSettingsCurrent;
    switch (phase) {
        case opa::management::DraftPhase::Clean:
            value = text::kSettingsCurrent;
            break;
        case opa::management::DraftPhase::Dirty:
            value = text::kUnsavedChanges;
            break;
        case opa::management::DraftPhase::Invalid:
            value = text::kInvalidDraft;
            break;
        case opa::management::DraftPhase::Saving:
            value = text::kSavingSettings;
            break;
        case opa::management::DraftPhase::Saved:
            value = text::kSettingsApplied;
            break;
    }
    const bool showPresentationError =
        _presentationSaveError.has_value() &&
        phase != opa::management::DraftPhase::Saving;
    _actionBarLabel.stringValue = showPresentationError
        ? [NSString stringWithFormat:
              @"%@ · 窗口外观偏好尚未保存", value]
        : value;
    _actionBarLabel.textColor = showPresentationError
        ? NSColor.systemOrangeColor
        : NSColor.secondaryLabelColor;
}

- (void)updateControlState {
    if (_window == nil) {
        return;
    }
    const auto& state = _runtime->session().state();
    const auto presentation = _runtime->session().presentation(
        [self logicalWindowWidth]);
    const bool running =
        state.probeRunning || state.unlockRunning;
    _overviewTitleLabel.stringValue =
        OverviewTitle(presentation.overview);
    _overviewDetailLabel.stringValue =
        OverviewDetail(presentation.overview);
    _overviewPrimary.title =
        ActionTitle(presentation.contextualAction);
    _overviewPrimary.hidden =
        presentation.contextualAction ==
        opa::management::PresentationAction::None;
    _overviewPrimary.enabled =
        presentation.contextualActionEnabled;
    _overviewPrimary.bezelColor = state.dirty
        ? nil
        : BrandAccentColor();

    NSString* overviewSymbol = @"info.circle.fill";
    NSString* overviewDescription = @"自动解锁状态";
    NSColor* overviewColor = NSColor.secondaryLabelColor;
    switch (presentation.overview) {
        case opa::management::OverviewCondition::Ready:
            overviewSymbol = @"checkmark.circle.fill";
            overviewDescription = @"自动解锁已就绪";
            overviewColor = BrandAccentColor();
            break;
        case opa::management::OverviewCondition::UnlockRunning:
        case opa::management::OverviewCondition::UnlockCancelling:
            overviewSymbol = @"clock.fill";
            overviewDescription = @"自动解锁操作进行中";
            overviewColor = BrandAccentColor();
            break;
        case opa::management::OverviewCondition::NotRunningOrLocked:
            overviewSymbol = @"lock.fill";
            overviewDescription = @"1Password 尚未就绪";
            break;
        case opa::management::OverviewCondition::SettingsUnavailable:
        case opa::management::OverviewCondition::CredentialMissing:
        case opa::management::OverviewCondition::FirstAuthorizationRequired:
        case opa::management::OverviewCondition::PermissionRecoveryRequired:
        case opa::management::OverviewCondition::StartupDrift:
        case opa::management::OverviewCondition::StartupInspectionFailed:
        case opa::management::OverviewCondition::UnsupportedTarget:
        case opa::management::OverviewCondition::IndeterminateTarget:
            overviewSymbol = @"exclamationmark.triangle.fill";
            overviewDescription = @"自动解锁需要处理";
            overviewColor = NSColor.systemOrangeColor;
            break;
    }
    UpdateStatusIcon(
        _overviewStatusIcon,
        overviewSymbol,
        @"info.circle",
        overviewDescription,
        overviewColor);

    if (state.unlockCancelling) {
        _stateLabel.stringValue = text::kStateCancelling;
    } else if (state.unlockRunning) {
        _stateLabel.stringValue = text::kStateRunning;
    } else if (state.probeRunning) {
        _stateLabel.stringValue = text::kStateReading;
    }
    NSString* stateSymbol = @"questionmark.circle.fill";
    NSString* stateDescription = @"1Password 状态未知";
    NSColor* stateColor = NSColor.secondaryLabelColor;
    if (presentation.currentState) {
        switch (*presentation.currentState) {
            case opa::domain::CurrentState::NotRunning:
                stateSymbol = @"power";
                stateDescription = @"1Password 未运行";
                break;
            case opa::domain::CurrentState::Locked:
                stateSymbol = @"lock.fill";
                stateDescription = @"1Password 已锁定";
                stateColor = NSColor.systemOrangeColor;
                break;
            case opa::domain::CurrentState::Unlocked:
                stateSymbol = @"lock.open.fill";
                stateDescription = @"1Password 已解锁";
                stateColor = BrandAccentColor();
                break;
            case opa::domain::CurrentState::Unsupported:
                stateSymbol = @"exclamationmark.triangle.fill";
                stateDescription = @"1Password 窗口不受支持";
                stateColor = NSColor.systemOrangeColor;
                break;
            case opa::domain::CurrentState::Indeterminate:
                stateSymbol = @"questionmark.circle.fill";
                stateDescription = @"无法确定 1Password 状态";
                stateColor = NSColor.systemOrangeColor;
                break;
        }
    } else if (state.lastError) {
        stateSymbol = @"exclamationmark.circle.fill";
        stateDescription = @"1Password 状态读取失败";
        stateColor = NSColor.systemOrangeColor;
    }
    UpdateStatusIcon(
        _onePasswordStatusIcon,
        stateSymbol,
        @"info.circle",
        stateDescription,
        stateColor);
    [self updateCredentialStatus];

    const auto& first = presentation.firstConfiguration;
    if (first.active) {
        NSString* password = first.passwordReady
            ? @"已完成"
            : @"待完成";
        NSString* permission = first.permissionReady
            ? @"已完成"
            : @"待完成";
        NSString* behavior = first.loginBehaviorChosen
            ? @"已选择"
            : @"均未启用（有效选择）";
        NSString* applied = first.settingsApplied
            ? @"已完成"
            : @"待完成";
        NSString* test = first.manualTestAvailable
            ? @"可执行"
            : @"完成必需设置后可执行";
        _overviewChecklistLabel.stringValue = [NSString stringWithFormat:
            @"设置并保存密码  ·  %@\n"
             "授予辅助功能权限  ·  %@\n"
             "选择登录行为  ·  %@\n"
             "保存并应用  ·  %@\n"
             "执行手动解锁测试  ·  %@",
            password,
            permission,
            behavior,
            applied,
            test];
        _overviewChecklistLabel.hidden = NO;
    } else {
        _overviewChecklistLabel.hidden = YES;
    }
    _firstConfigurationSection.hidden = !first.active;
    _aboutToolSection.hidden = !first.active;
    _onePasswordSection.hidden = first.active;
    _loginBehaviorSection.hidden = first.active;
    _credentialSection.hidden = first.active;
    _lastResultSection.hidden = first.active;

    [self updateActionBarFeedbackForDraftPhase:presentation.draftPhase];
    const bool draftActions =
        presentation.draftPhase == opa::management::DraftPhase::Dirty ||
        presentation.draftPhase == opa::management::DraftPhase::Invalid;
    _discardDraft.hidden = !draftActions;
    _saveApply.hidden = !draftActions;
    _discardDraft.enabled = draftActions && !running;
    _saveApply.enabled =
        state.settingsUsable && state.draftValid &&
        state.dirty && !running;
    _unlockNow.enabled =
        state.settingsUsable &&
        state.settingsExist &&
        !state.savedSettings.password.empty() &&
        !state.dirty &&
        !running;
    _cancelUnlock.enabled = state.unlockRunning;
    _repairStartup.enabled =
        state.settingsUsable &&
        state.settingsExist &&
        !state.startup.matches &&
        !running;
    _reloadSettings.enabled = !running;
    _resetSettings.enabled = !running;
    _copyDiagnostics.enabled = !running;
    const bool loginUnlockEnabled =
        _loginUnlock.state == NSControlStateValueOn;
    _loginDelay.enabled = loginUnlockEnabled && !running;
    _loginDelayStepper.enabled = loginUnlockEnabled && !running;
    _unlockTimeout.enabled = !running;
    _unlockTimeoutStepper.enabled = !running;
    _refreshButton.enabled = !running;
    [self updateResidentSurfacePresentation];
    [_overviewChecklistLabel invalidateIntrinsicContentSize];
    [self updateAdaptiveLayout];
    [self announceStatusIfChanged:[NSString stringWithFormat:
        @"%@。%@",
        _overviewTitleLabel.stringValue,
        stateDescription]];
}

- (void)showError:(NSString*)message {
    if (_runtime->lifecycle().stopping()) {
        return;
    }
    NSAlert* alert = [[NSAlert alloc] init];
    alert.alertStyle = NSAlertStyleCritical;
    alert.messageText = text::kErrorTitle;
    alert.informativeText =
        message != nil ? message : @"";
    alert.window.preventsApplicationTerminationWhenModal = NO;
    if (_window != nil && _window.visible &&
        _window.attachedSheet == nil &&
        _activeUtilityAlert == nil) {
        _activeUtilityAlert = alert;
        __weak OPAAppDelegate* weakSelf = self;
        [alert beginSheetModalForWindow:_window
                     completionHandler:
                         ^(NSModalResponse response) {
                             static_cast<void>(response);
                             OPAAppDelegate* strongSelf = weakSelf;
                             if (strongSelf != nil &&
                                 strongSelf->_activeUtilityAlert == alert) {
                                 strongSelf->_activeUtilityAlert = nil;
                             }
                         }];
    } else {
        if (_stateLabel != nil) {
            _stateLabel.stringValue = alert.informativeText;
        }
        opa::macos::ShowBackgroundNotification(
            ToUtf8(text::kErrorTitle),
            ToUtf8(alert.informativeText));
    }
}

- (void)showInformation:(NSString*)message {
    if (_runtime->lifecycle().stopping()) {
        return;
    }
    NSAlert* alert = [[NSAlert alloc] init];
    alert.alertStyle = NSAlertStyleInformational;
    alert.messageText = text::kInfoTitle;
    alert.informativeText =
        message != nil ? message : @"";
    alert.window.preventsApplicationTerminationWhenModal = NO;
    if (_window != nil && _window.visible &&
        _window.attachedSheet == nil &&
        _activeUtilityAlert == nil) {
        _activeUtilityAlert = alert;
        __weak OPAAppDelegate* weakSelf = self;
        [alert beginSheetModalForWindow:_window
                     completionHandler:
                         ^(NSModalResponse response) {
                             static_cast<void>(response);
                             OPAAppDelegate* strongSelf = weakSelf;
                             if (strongSelf != nil &&
                                 strongSelf->_activeUtilityAlert == alert) {
                                 strongSelf->_activeUtilityAlert = nil;
                             }
                         }];
    } else {
        if (_stateLabel != nil) {
            _stateLabel.stringValue = alert.informativeText;
        }
        opa::macos::ShowBackgroundNotification(
            ToUtf8(text::kInfoTitle),
            ToUtf8(alert.informativeText));
    }
}

- (BOOL)saveCurrentControls {
    auto settings =
        [self settingsFromControlsShowingError:YES];
    if (!settings) {
        return NO;
    }
    [self captureWindowPlacement:*settings];
    settings->sidebarPresentation =
        _runtime->session().state().currentSidebarPresentation;
    [self updateControlState];
    auto result = _runtime->session().saveAndApply(*settings);
    if (!result) {
        WipeString(settings->password);
        [self updateControlState];
        _actionBarLabel.stringValue = ErrorDescription(result.error());
        [self refreshLastResult];
        return NO;
    }
    WipeString(settings->password);
    _loadError.reset();
    _presentationSaveError.reset();
    [self loadControlsFromPresentation];
    [self updateStartupLabel];
    [self updateTechnicalDetails];
    [self updateControlState];
    [self refreshLastResult];
    if (result->startupError) {
        _loadError = *result->startupError;
        _stateLabel.stringValue = [NSString stringWithFormat:
            text::kSettingsSavedStartupFailed,
            ErrorDescription(*result->startupError)];
    }
    __weak OPAAppDelegate* weakSelf = self;
    dispatch_after(
        dispatch_time(
            DISPATCH_TIME_NOW,
            static_cast<int64_t>(1600 * NSEC_PER_MSEC)),
        dispatch_get_main_queue(), ^{
            OPAAppDelegate* strongSelf = weakSelf;
            if (strongSelf == nil) {
                return;
            }
            strongSelf->_runtime->session().acknowledgeSaved();
            [strongSelf updateControlState];
        });
    return YES;
}

- (void)saveApply:(id)sender {
    static_cast<void>(sender);
    static_cast<void>([self saveCurrentControls]);
}

- (void)captureWindowPlacement:
    (opa::domain::AppSettings&)settings {
    if (_window == nil) {
        return;
    }
    const NSRect frame = _window.frame;
    settings.window.valid = true;
    settings.window.x = static_cast<int>(std::lround(frame.origin.x));
    settings.window.y = static_cast<int>(std::lround(frame.origin.y));
    settings.window.width =
        static_cast<int>(std::lround(frame.size.width));
    settings.window.height =
        static_cast<int>(std::lround(frame.size.height));
}

- (void)savePlacementOnly {
    if (_window == nil) {
        return;
    }
    const opa::domain::WindowPlacement window =
        [self capturedWindowPlacement];
    const opa::domain::SidebarPresentationPreference sidebar =
        _runtime->session().state().currentSidebarPresentation;
    _runtime->session().updatePresentationSettings(window, sidebar);
    auto saved =
        _runtime->session().savePresentationSettings(window, sidebar);
    _presentationSaveError = !saved
        ? std::optional<opa::application::Error>(saved.error())
        : std::nullopt;
    [self updateTechnicalDetails];
}

- (void)performReloadSettings {
    [self maskPassword];
    [self loadInitialState];
    [self loadControlsFromPresentation];
    [self refreshLastResult];
    [self updateStartupLabel];
    [self updateTechnicalDetails];
    [self updateControlState];
    [self refreshState:nil];
}

- (void)reloadSettings:(id)sender {
    static_cast<void>(sender);
    if (_runtime->lifecycle().stopping() || _activeUtilityAlert != nil ||
        _window == nil || !_window.visible ||
        _window.attachedSheet != nil) {
        return;
    }
    [self syncDraft];
    if (!_runtime->session().state().dirty) {
        [self performReloadSettings];
        return;
    }

    NSAlert* alert = [[NSAlert alloc] init];
    alert.alertStyle = NSAlertStyleWarning;
    alert.messageText = text::kInfoTitle;
    alert.informativeText = text::kReloadQuestion;
    [alert addButtonWithTitle:@"放弃并重新加载"];
    [alert addButtonWithTitle:text::kDoNotClose];
    alert.window.preventsApplicationTerminationWhenModal = NO;
    _activeUtilityAlert = alert;
    __weak OPAAppDelegate* weakSelf = self;
    [alert beginSheetModalForWindow:_window
                 completionHandler:^(NSModalResponse response) {
                     OPAAppDelegate* strongSelf = weakSelf;
                     if (strongSelf == nil ||
                         strongSelf->_activeUtilityAlert != alert) {
                         return;
                     }
                     strongSelf->_activeUtilityAlert = nil;
                     if (!strongSelf->_runtime->lifecycle().stopping() &&
                         response == NSAlertFirstButtonReturn) {
                         [strongSelf performReloadSettings];
                     }
                 }];
}

- (void)performResetSettings {
    opa::domain::AppSettings defaults;
    [self captureWindowPlacement:defaults];
    auto result = _runtime->session().saveAndApply(defaults);
    if (!result) {
        [self refreshLastResult];
        [self showError:ErrorDescription(result.error())];
        return;
    }
    _loadError.reset();
    _presentationSaveError.reset();
    [self loadControlsFromPresentation];
    [self updateStartupLabel];
    [self updateTechnicalDetails];
    [self updateControlState];
    [self refreshLastResult];
    _stateLabel.stringValue = text::kResetDone;
}

- (void)resetSettings:(id)sender {
    static_cast<void>(sender);
    if (_runtime->lifecycle().stopping() || _activeUtilityAlert != nil ||
        _window == nil || !_window.visible ||
        _window.attachedSheet != nil) {
        return;
    }
    NSAlert* alert = [[NSAlert alloc] init];
    alert.alertStyle = NSAlertStyleCritical;
    alert.messageText = @"重置损坏设置";
    alert.informativeText = text::kResetQuestion;
    [alert addButtonWithTitle:@"重置设置"];
    [alert addButtonWithTitle:text::kDoNotClose];
    alert.window.preventsApplicationTerminationWhenModal = NO;
    _activeUtilityAlert = alert;
    __weak OPAAppDelegate* weakSelf = self;
    [alert beginSheetModalForWindow:_window
                 completionHandler:^(NSModalResponse response) {
                     OPAAppDelegate* strongSelf = weakSelf;
                     if (strongSelf == nil ||
                         strongSelf->_activeUtilityAlert != alert) {
                         return;
                     }
                     strongSelf->_activeUtilityAlert = nil;
                     if (!strongSelf->_runtime->lifecycle().stopping() &&
                         response == NSAlertFirstButtonReturn) {
                         [strongSelf performResetSettings];
                     }
                 }];
}

- (void)repairStartup:(id)sender {
    static_cast<void>(sender);
    auto repaired = _runtime->session().repairStartup();
    if (!repaired) {
        [self refreshLastResult];
        [self showError:ErrorDescription(repaired.error())];
        return;
    }
    [self updateStartupLabel];
    [self updateTechnicalDetails];
    [self updateControlState];
    [self refreshLastResult];
    _stateLabel.stringValue = text::kStartupRepaired;
}

- (void)openLoginItemsSettings:(id)sender {
    static_cast<void>(sender);
    _runtime->session().openStartupSystemSettings();
}

- (void)openSettingsFolder:(id)sender {
    static_cast<void>(sender);
    const std::filesystem::path path =
        opa::macos::ApplicationSupportDirectory();
    NSURL* url =
        [NSURL fileURLWithPath:FromUtf8(path.string())
                  isDirectory:YES];
    [NSWorkspace.sharedWorkspace openURL:url];
}

- (void)refreshState:(id)sender {
    static_cast<void>(sender);
    [self startProbe];
}

- (void)handleManagementEffect:
    (opa::management::ManagementEffect)effect {
    if (_runtime->lifecycle().stopping()) {
        return;
    }
    if (const auto* probe =
            std::get_if<opa::management::ProbeCompletedEffect>(&effect)) {
        [self completeProbe:*probe];
        return;
    }
    if (const auto* unlock =
            std::get_if<opa::management::UnlockCompletedEffect>(&effect)) {
        [self completeUnlock:*unlock];
    }
}

- (void)startProbe {
    if (_runtime->lifecycle().stopping() ||
        _runtime->session().state().probeRunning ||
        _runtime->session().state().unlockRunning ||
        _window == nil || !_window.visible ||
        _window.miniaturized) {
        return;
    }
    [self refreshPermissionState];
    if (!_runtime->accessibility().trusted) {
        _stateLabel.stringValue = text::kStatePermission;
        return;
    }
    if (!_runtime->session().startProbe()) {
        return;
    }
    [self updateControlState];
}

- (void)completeProbe:
    (const opa::management::ProbeCompletedEffect&)effect {
    static_cast<void>(effect);
    const auto& state = _runtime->session().state();
    if (state.lastObservation) {
        _stateLabel.stringValue =
            ProbeDescription(*state.lastObservation);
    } else if (state.lastError) {
        _stateLabel.stringValue =
            ErrorDescription(*state.lastError);
    }
    [self refreshLastResult];
    [self updateTechnicalDetails];
    [self updateControlState];
}

- (void)unlockFromWindow:(id)sender {
    static_cast<void>(sender);
    [self syncDraft];
    const auto& state = _runtime->session().state();
    if (state.dirty) {
        [self showInformation:text::kNeedSaveFirst];
        return;
    }
    if (!state.settingsExist ||
        state.savedSettings.password.empty()) {
        [self showInformation:text::kNeedPassword];
        return;
    }
    [self startUnlockFrom:UnlockOrigin::Window
         exitWhenComplete:NO];
}

- (void)unlockFromStatusItem:(id)sender {
    static_cast<void>(sender);
    [self startUnlockFrom:UnlockOrigin::StatusItem
         exitWhenComplete:NO];
}

- (void)startUnlockFrom:(UnlockOrigin)origin
       exitWhenComplete:(BOOL)exitWhenComplete {
    if (_runtime->lifecycle().stopping()) {
        return;
    }
    const auto& state = _runtime->session().state();
    if (state.unlockRunning || state.probeRunning) {
        return;
    }
    if (!state.settingsUsable || !state.settingsExist ||
        state.savedSettings.password.empty()) {
        const opa::application::Error error{
            opa::application::ErrorCode::CredentialMissing,
            {},
            0};
        static_cast<void>(_runtime->session().recordLastResult(
            opa::cli::StatusCode(error.code)));
        [self refreshLastResult];
        if (origin != UnlockOrigin::Window) {
            opa::macos::ShowBackgroundNotification(
                ToUtf8(text::kNotificationUnlockFailed),
                ToUtf8(ErrorDescription(error)),
                origin == UnlockOrigin::StatusItem);
        }
        if (exitWhenComplete) {
            [self stopAfterNotificationWithCode:
                opa::cli::ExitCode(error.code)];
        }
        return;
    }
    if (!state.savedSettings.plaintextRiskAcknowledged) {
        const opa::application::Error error{
            opa::application::ErrorCode::
                CredentialRiskAcknowledgementRequired,
            "plaintext_risk_acknowledgement_required",
            0};
        static_cast<void>(_runtime->session().recordLastResult(
            opa::cli::StatusCode(error.code)));
        [self refreshLastResult];
        if (origin == UnlockOrigin::Window) {
            [self showInformation:ErrorDescription(error)];
        } else {
            opa::macos::ShowBackgroundNotification(
                ToUtf8(text::kNotificationUnlockFailed),
                ToUtf8(ErrorDescription(error)),
                origin == UnlockOrigin::StatusItem);
        }
        if (exitWhenComplete) {
            [self stopAfterNotificationWithCode:
                opa::cli::ExitCode(error.code)];
        }
        return;
    }
    [self refreshPermissionState];
    if (!_runtime->accessibility().trusted) {
        const opa::application::Error error{
            opa::application::ErrorCode::PermissionRequired,
            {},
            0};
        static_cast<void>(_runtime->session().recordLastResult(
            opa::cli::StatusCode(error.code)));
        [self refreshLastResult];
        if (_stateLabel != nil) {
            _stateLabel.stringValue = text::kStatePermission;
        }
        if (origin != UnlockOrigin::Window) {
            const auto guidance =
                opa::macos::AccessibilityGuidanceFor(
                    _runtime->accessibility());
            NSString* message = guidance ==
                    opa::macos::AccessibilityGuidance::PermissionRecovery
                ? text::kNotificationPermissionRecovery
                : text::kNotificationFirstAuthorization;
            opa::macos::ShowBackgroundNotification(
                ToUtf8(text::kNotificationUnlockFailed),
                ToUtf8(message),
                false);
        }
        if (exitWhenComplete) {
            [self stopAfterNotificationWithCode:
                opa::cli::ExitCode(error.code)];
        }
        return;
    }
    const int timeout =
        state.savedSettings.unlockTimeoutSeconds;
    opa::management::ManagementUnlockRequest request;
    request.origin = ToManagementOrigin(origin);
    request.exitWhenComplete = exitWhenComplete;
    request.timeoutOverride = std::chrono::seconds(timeout);
    if (!_runtime->session().startUnlock(std::move(request))) {
        return;
    }
    if (_stateLabel != nil) {
        _stateLabel.stringValue = text::kStateRunning;
    }
    [self updateControlState];
}

- (void)completeUnlock:
    (const opa::management::UnlockCompletedEffect&)effect {
    const bool success = effect.result.has_value();
    const bool permissionRequired =
        !success &&
        effect.result.error().code ==
            opa::application::ErrorCode::PermissionRequired;
    const int resultCode = success
        ? opa::cli::ExitCode(*effect.result)
        : opa::cli::ExitCode(
              effect.result.error().code);
    NSString* description = success
        ? OutcomeDescription(*effect.result)
        : ErrorDescription(effect.result.error());
    NSString* notificationDescription = description;
    if (permissionRequired) {
        [self refreshPermissionState];
        notificationDescription =
            opa::macos::AccessibilityGuidanceFor(
                _runtime->accessibility()) ==
                opa::macos::AccessibilityGuidance::PermissionRecovery
            ? text::kNotificationPermissionRecovery
            : text::kNotificationFirstAuthorization;
    }
    if (_stateLabel != nil) {
        _stateLabel.stringValue = description;
    }
    [self refreshLastResult];
    [self updateTechnicalDetails];
    [self updateControlState];

    const bool shouldNotify =
        effect.origin ==
            opa::management::ManagementUnlockOrigin::ResidentSurface ||
        (effect.origin ==
             opa::management::ManagementUnlockOrigin::LoginStartup &&
         !success);
    if (shouldNotify) {
        opa::macos::ShowBackgroundNotification(
            ToUtf8(success
                ? text::kNotificationUnlockDone
                : text::kNotificationUnlockFailed),
            ToUtf8(notificationDescription),
            effect.origin ==
                opa::management::ManagementUnlockOrigin::ResidentSurface &&
                !permissionRequired);
    }

    if (effect.exitWhenComplete) {
        __weak OPAAppDelegate* weakSelf = self;
        dispatch_after(
            dispatch_time(
                DISPATCH_TIME_NOW,
                static_cast<int64_t>(500 * NSEC_PER_MSEC)),
            dispatch_get_main_queue(), ^{
                [weakSelf stopApplicationWithCode:resultCode];
            });
    } else if (_window != nil && _window.visible) {
        [self startProbe];
    }
}

- (void)cancelUnlock:(id)sender {
    static_cast<void>(sender);
    if (_runtime->session().state().unlockRunning) {
        _runtime->session().cancelUnlock();
        if (_stateLabel != nil) {
            _stateLabel.stringValue = text::kStateCancelling;
        }
        [self updateControlState];
    }
}

- (void)beginStartupSequence {
    if (_startupSequenceActive || _runtime->lifecycle().stopping()) {
        return;
    }
    _startupSequenceActive = true;
    const auto& state = _runtime->session().state();
    if (!state.settingsUsable || !state.settingsExist) {
        static_cast<void>(_runtime->session().recordLastResult(
            "startup_settings_unavailable"));
        opa::macos::ShowBackgroundNotification(
            ToUtf8(text::kNotificationStartupUnavailable),
            ToUtf8(text::kNotificationNoSettings));
        [self stopAfterNotificationWithCode:4];
        return;
    }

    const auto settings = state.savedSettings;
    const opa::application::StartupPlan plan =
        opa::application::PlanStartup(settings);
    if (settings.loginUnlock &&
        !settings.plaintextRiskAcknowledged) {
        static_cast<void>(_runtime->session().recordLastResult(
            "plaintext_risk_acknowledgement_required"));
        opa::macos::ShowBackgroundNotification(
            "自动解锁已暂停",
            "请先打开 Vault Auto Unlock，确认明文密码存储风险。");
        if (plan.residentMode) {
            [self enterResidentMode];
        } else {
            [self stopAfterNotificationWithCode:4];
        }
        return;
    }
    if (!plan.automaticUnlock && !plan.residentMode) {
        static_cast<void>(_runtime->session().recordLastResult(
            "startup_disabled"));
        [self stopApplicationWithCode:0];
        return;
    }
    if (plan.residentMode) {
        [self enterResidentMode];
    }
    if (!plan.automaticUnlock) {
        return;
    }

    const int delay = std::clamp(
        settings.loginDelaySeconds, 0, 600);
    const BOOL exitWhenComplete = plan.exitAfterUnlock;
    __weak OPAAppDelegate* weakSelf = self;
    dispatch_after(
        dispatch_time(
            DISPATCH_TIME_NOW,
            static_cast<int64_t>(delay) *
                static_cast<int64_t>(NSEC_PER_SEC)),
        dispatch_get_main_queue(), ^{
            [weakSelf
                startUnlockFrom:UnlockOrigin::Startup
                exitWhenComplete:exitWhenComplete];
        });
}

- (void)enterResidentMode {
    if (!_runtime->lifecycle().enterResidentMode()) {
        return;
    }
    [self savePlacementOnly];
    [self maskPassword];
    [_window orderOut:nil];
    _residentSurface->show();
    [self updateResidentSurfacePresentation];
    [NSApp setActivationPolicy:
        NSApplicationActivationPolicyAccessory];
}

- (void)showManagementWindow:(id)sender {
    static_cast<void>(sender);
    if (!_runtime->lifecycle().showManagementWindow(
            _options.focusPassword)) {
        return;
    }
    [self ensureWindow];
    _residentSurface->hide();
    [NSApp setActivationPolicy:
        NSApplicationActivationPolicyRegular];
    [_window makeKeyAndOrderFront:nil];
    [NSApp activate];
    __weak OPAAppDelegate* weakSelf = self;
    dispatch_async(dispatch_get_main_queue(), ^{
        OPAAppDelegate* strongSelf = weakSelf;
        if (strongSelf == nil || strongSelf->_runtime->lifecycle().stopping()) {
            return;
        }
        [NSApp activate];
        [strongSelf->_window makeKeyAndOrderFront:nil];
    });
    [self refreshPermissionState];
    [self refreshLastResult];
    [self updateStartupLabel];
    [self updateControlState];
    [self startProbe];
    if (_runtime->lifecycle().consumeFocusPasswordRequest()) {
        [self selectDestination:
            opa::management::ManagementDestination::AutomaticUnlock];
        [_window makeFirstResponder:_passwordField];
        _options.focusPassword = false;
    }
    if (_probeTimer == nil) {
        _probeTimer = [NSTimer
            scheduledTimerWithTimeInterval:2.0
                                   target:self
                                 selector:@selector(probeTimerFired:)
                                 userInfo:nil
                                  repeats:YES];
    }
}

- (void)probeTimerFired:(NSTimer*)timer {
    static_cast<void>(timer);
    [self startProbe];
}

- (void)showFromExternalRequest:
    (NSNotification*)notification {
    if (_runtime->lifecycle().stopping()) {
        return;
    }
    if ([notification.userInfo[kFocusPasswordKey]
            boolValue]) {
        _options.focusPassword = true;
    }
    if (!_runtime->lifecycle().configured()) {
        [self configureInitialMode];
    }
    [self showManagementWindow:nil];
}

- (void)residentFromExternalRequest:
    (NSNotification*)notification {
    static_cast<void>(notification);
    if (_runtime->lifecycle().stopping()) {
        return;
    }
    if (!_runtime->lifecycle().configured()) {
        [self configureInitialMode];
    }
    [self enterResidentMode];
}

- (void)startupFromExternalRequest:
    (NSNotification*)notification {
    static_cast<void>(notification);
    if (_runtime->lifecycle().stopping()) {
        return;
    }
    if (!_runtime->lifecycle().configured()) {
        _options.startupMode = true;
        [self configureInitialMode];
    } else {
        [self beginStartupSequence];
    }
}

- (void)windowDidResignKey:(NSNotification*)notification {
    static_cast<void>(notification);
    [self maskPassword];
}

- (void)windowDidMiniaturize:(NSNotification*)notification {
    static_cast<void>(notification);
    [self maskPassword];
}

- (BOOL)windowShouldClose:(NSWindow*)sender {
    static_cast<void>(sender);
    if (_runtime->lifecycle().stopping()) {
        return NO;
    }
    [self beginCloseFlowForIntent:CloseIntent::WindowClose];
    return NO;
}

- (void)beginCloseFlowForIntent:(CloseIntent)intent {
    if (_runtime->lifecycle().stopping()) {
        return;
    }

    if (intent == CloseIntent::DirectQuit) {
        _closeIntent = CloseIntent::DirectQuit;
    } else if (_closeIntent == CloseIntent::None) {
        _closeIntent = CloseIntent::WindowClose;
    }

    if (_closePhase == ClosePhase::UnsavedSheet) {
        return;
    }
    if (_closePhase == ClosePhase::CloseChoiceSheet) {
        if (_closeIntent != CloseIntent::DirectQuit) {
            return;
        }
        NSAlert* alert = _activeCloseAlert;
        _activeCloseAlert = nil;
        _closePhase = ClosePhase::Idle;
        NSWindow* sheet = alert.window;
        NSWindow* parent = sheet.sheetParent;
        if (parent != nil) {
            [parent endSheet:sheet
                 returnCode:NSModalResponseAbort];
        }
        __weak OPAAppDelegate* weakSelf = self;
        dispatch_async(dispatch_get_main_queue(), ^{
            [weakSelf continueCloseFlow];
        });
        return;
    }
    if (_closePhase == ClosePhase::ExitConfirmed) {
        return;
    }

    NSWindow* sheetToDismiss = nil;
    if (_activeUtilityAlert != nil) {
        sheetToDismiss = _activeUtilityAlert.window;
        _activeUtilityAlert = nil;
    } else if (_window != nil &&
               _window.attachedSheet != nil) {
        sheetToDismiss = _window.attachedSheet;
    }
    if (sheetToDismiss != nil) {
        NSWindow* parent = sheetToDismiss.sheetParent;
        if (parent != nil) {
            [parent endSheet:sheetToDismiss
                 returnCode:NSModalResponseAbort];
        }
        __weak OPAAppDelegate* weakSelf = self;
        dispatch_async(dispatch_get_main_queue(), ^{
            [weakSelf continueCloseFlow];
        });
        return;
    }
    [self continueCloseFlow];
}

- (void)continueCloseFlow {
    if (_runtime->lifecycle().stopping() || _closeIntent == CloseIntent::None ||
        _closePhase != ClosePhase::Idle) {
        return;
    }
    if (_window != nil) {
        [self syncDraft];
    }
    if (_runtime->session().state().dirty) {
        [self presentUnsavedChangesSheet];
        return;
    }
    if (_closeIntent == CloseIntent::DirectQuit) {
        static_cast<void>(_runtime->session().decideClose(
            true,
            std::nullopt,
            false));
        [self confirmExitWithCode:0];
        return;
    }

    const opa::management::CloseDecision decision =
        _runtime->session().decideClose(
            false,
            std::nullopt,
            false);
    if (decision.disposition ==
        opa::management::CloseDisposition::Ask) {
        [self presentCloseChoiceSheet];
        return;
    }
    [self finishWindowCloseWithSelection:std::nullopt
                                remember:NO];
}

- (void)presentUnsavedChangesSheet {
    [self ensureWindow];
    if (_window == nil) {
        [self abortCloseFlow];
        return;
    }
    if (!_window.visible) {
        [NSApp setActivationPolicy:
            NSApplicationActivationPolicyRegular];
        [_window makeKeyAndOrderFront:nil];
        [NSApp activate];
    }
    if (_window.attachedSheet != nil) {
        [self abortCloseFlow];
        return;
    }

    NSAlert* alert = [[NSAlert alloc] init];
    alert.alertStyle = NSAlertStyleWarning;
    alert.messageText = text::kUnsavedTitle;
    alert.informativeText = text::kUnsavedMessage;
    [alert addButtonWithTitle:text::kSave];
    [alert addButtonWithTitle:text::kDiscard];
    [alert addButtonWithTitle:text::kDoNotClose];
    alert.window.preventsApplicationTerminationWhenModal = NO;
    _activeCloseAlert = alert;
    _closePhase = ClosePhase::UnsavedSheet;
    __weak OPAAppDelegate* weakSelf = self;
    [alert beginSheetModalForWindow:_window
                 completionHandler:^(NSModalResponse response) {
                     OPAAppDelegate* strongSelf = weakSelf;
                     if (strongSelf == nil ||
                         strongSelf->_activeCloseAlert != alert ||
                         strongSelf->_closePhase !=
                             ClosePhase::UnsavedSheet) {
                         return;
                     }
                     strongSelf->_activeCloseAlert = nil;
                     strongSelf->_closePhase = ClosePhase::Idle;
                     if (response == NSAlertFirstButtonReturn) {
                         if ([strongSelf saveCurrentControls]) {
                             [strongSelf continueCloseFlow];
                         } else {
                             [strongSelf abortCloseFlow];
                         }
                         return;
                     }
                     if (response == NSAlertSecondButtonReturn) {
                         strongSelf->_runtime->session().discardDraft();
                         [strongSelf loadControlsFromPresentation];
                         [strongSelf continueCloseFlow];
                         return;
                     }
                     [strongSelf abortCloseFlow];
                 }];
}

- (void)presentCloseChoiceSheet {
    if (_window == nil || !_window.visible ||
        _window.attachedSheet != nil) {
        [self abortCloseFlow];
        return;
    }
    NSAlert* alert = [[NSAlert alloc] init];
    alert.alertStyle = NSAlertStyleInformational;
    alert.messageText = text::kCloseChoiceTitle;
    alert.informativeText = text::kCloseChoiceMessage;
    [alert addButtonWithTitle:text::kResident];
    [alert addButtonWithTitle:text::kExit];
    [alert addButtonWithTitle:text::kDoNotClose];
    alert.window.preventsApplicationTerminationWhenModal = NO;
    if (_runtime->session().state().settingsUsable) {
        alert.showsSuppressionButton = YES;
        alert.suppressionButton.title = text::kRememberChoice;
    }
    _activeCloseAlert = alert;
    _closePhase = ClosePhase::CloseChoiceSheet;
    __weak OPAAppDelegate* weakSelf = self;
    [alert beginSheetModalForWindow:_window
                 completionHandler:^(NSModalResponse response) {
                     OPAAppDelegate* strongSelf = weakSelf;
                     if (strongSelf == nil ||
                         strongSelf->_activeCloseAlert != alert ||
                         strongSelf->_closePhase !=
                             ClosePhase::CloseChoiceSheet) {
                         return;
                     }
                     const BOOL remember =
                         alert.suppressionButton.state ==
                         NSControlStateValueOn;
                     strongSelf->_activeCloseAlert = nil;
                     strongSelf->_closePhase = ClosePhase::Idle;
                     if (response == NSAlertFirstButtonReturn) {
                         [strongSelf
                             finishWindowCloseWithSelection:
                                 opa::domain::ClosePreference::Resident
                                                  remember:remember];
                         return;
                     }
                     if (response == NSAlertSecondButtonReturn) {
                         [strongSelf
                             finishWindowCloseWithSelection:
                                 opa::domain::ClosePreference::Exit
                                                  remember:remember];
                         return;
                     }
                     [strongSelf abortCloseFlow];
                 }];
}

- (void)finishWindowCloseWithSelection:
            (std::optional<opa::domain::ClosePreference>)selection
                                remember:(BOOL)remember {
    if (_runtime->lifecycle().stopping()) {
        return;
    }
    if (_closeIntent == CloseIntent::DirectQuit) {
        [self confirmExitWithCode:0];
        return;
    }
    const opa::management::CloseDecision decision =
        _runtime->session().decideClose(
            false,
            selection,
            remember != NO);
    if (decision.disposition ==
        opa::management::CloseDisposition::Ask) {
        [self presentCloseChoiceSheet];
        return;
    }
    if (decision.disposition ==
        opa::management::CloseDisposition::Resident) {
        _closeIntent = CloseIntent::None;
        _closePhase = ClosePhase::Idle;
        [self enterResidentMode];
        if (decision.rememberError) {
            [self showError:
                ErrorDescription(*decision.rememberError)];
        }
        return;
    }
    [self confirmExitWithCode:0];
}

- (void)abortCloseFlow {
    NSAlert* alert = _activeCloseAlert;
    _activeCloseAlert = nil;
    if (alert != nil && alert.window.sheetParent != nil) {
        [alert.window.sheetParent
            endSheet:alert.window
          returnCode:NSModalResponseAbort];
    }
    _closeIntent = CloseIntent::None;
    _closePhase = ClosePhase::Idle;
    if (_terminationReplyPending) {
        _terminationReplyPending = false;
        [NSApp replyToApplicationShouldTerminate:NO];
    }
}

- (void)stopAfterNotificationWithCode:(int)code {
    __weak OPAAppDelegate* weakSelf = self;
    dispatch_after(
        dispatch_time(
            DISPATCH_TIME_NOW,
            static_cast<int64_t>(750 * NSEC_PER_MSEC)),
        dispatch_get_main_queue(), ^{
            [weakSelf stopApplicationWithCode:code];
        });
}

- (void)stopApplicationWithCode:(int)code {
    [self confirmExitWithCode:code];
}

- (void)confirmExitWithCode:(int)code {
    if (!_runtime->lifecycle().beginShutdown()) {
        return;
    }
    _closePhase = ClosePhase::ExitConfirmed;
    _exitCode = code;
    [_probeTimer invalidate];
    _probeTimer = nil;

    NSWindow* attachedSheet = _window.attachedSheet;
    _activeCloseAlert = nil;
    _activeUtilityAlert = nil;
    if (attachedSheet != nil) {
        [_window endSheet:attachedSheet
              returnCode:NSModalResponseAbort];
    }
    [_window orderOut:nil];
    _residentSurface->hide();
    [NSApp setActivationPolicy:
        NSApplicationActivationPolicyAccessory];

    const auto deadline =
        std::make_shared<std::atomic_bool>(false);
    const std::function<void()> recordShutdownTimeout =
        _runtime->makeShutdownTimeoutRecorder();
    _shutdownDeadline = deadline;
    const int forcedExitCode = code;
    const dispatch_time_t statusAttemptDeadline =
        dispatch_time(
            DISPATCH_TIME_NOW,
            static_cast<int64_t>(
                2 * NSEC_PER_SEC - 10 * NSEC_PER_MSEC));
    const dispatch_time_t shutdownDeadline =
        dispatch_time(
            DISPATCH_TIME_NOW,
            static_cast<int64_t>(2 * NSEC_PER_SEC));
    dispatch_after(
        statusAttemptDeadline,
        dispatch_get_global_queue(
            QOS_CLASS_USER_INITIATED, 0), ^{
            if (!deadline->load(std::memory_order_acquire)) {
                // Give the best-effort status write a small head start.
                // The independent hard deadline never waits for file I/O.
                recordShutdownTimeout();
            }
        });
    dispatch_after(
        shutdownDeadline,
        dispatch_get_global_queue(
            QOS_CLASS_USER_INTERACTIVE, 0), ^{
            if (!deadline->exchange(
                    true,
                    std::memory_order_acq_rel)) {
                std::_Exit(forcedExitCode);
            }
        });

    [self savePlacementOnly];
    __weak OPAAppDelegate* weakSelf = self;
    _runtime->beginOperationShutdown(
        [weakSelf, deadline] {
            OPAAppDelegate* strongSelf = weakSelf;
            if (strongSelf == nil ||
                strongSelf->_shutdownDeadline != deadline ||
                deadline->exchange(
                    true,
                    std::memory_order_acq_rel)) {
                return;
            }
            strongSelf->_shutdownDrained = true;
            if (strongSelf->_terminationReplyPending) {
                strongSelf->_terminationReplyPending = false;
                [NSApp replyToApplicationShouldTerminate:YES];
            } else {
                [NSApp terminate:strongSelf];
            }
        });
    if (!_terminationReplyPending) {
        [NSApp terminate:self];
    }
}

- (void)userNotificationCenter:
            (UNUserNotificationCenter*)center
       willPresentNotification:(UNNotification*)notification
         withCompletionHandler:
            (void (^)(UNNotificationPresentationOptions))completionHandler {
    static_cast<void>(center);
    static_cast<void>(notification);
    completionHandler(
        UNNotificationPresentationOptionBanner |
        UNNotificationPresentationOptionList);
}

@end

namespace opa::macos {
namespace {

[[nodiscard]] NSRunningApplication* ExistingApplication() {
    const pid_t current = NSProcessInfo.processInfo.processIdentifier;
    for (NSRunningApplication* application in
         NSWorkspace.sharedWorkspace.runningApplications) {
        if (application.terminated ||
            application.processIdentifier == current) {
            continue;
        }
        if ([application.bundleIdentifier
                isEqualToString:kBundleIdentifier]) {
            return application;
        }
    }
    return nil;
}

void DeliverNotification(
    NSString* title,
    NSString* message) {
    UNMutableNotificationContent* content =
        [[UNMutableNotificationContent alloc] init];
    content.title = title;
    content.body = message;
    content.sound = nil;
    UNNotificationRequest* request =
        [UNNotificationRequest
            requestWithIdentifier:
                [NSUUID UUID].UUIDString
                         content:content
                         trigger:nil];
    [UNUserNotificationCenter.currentNotificationCenter
        addNotificationRequest:request
         withCompletionHandler:nil];
}

}  // namespace

void ShowBackgroundNotification(
    const std::string_view title,
    const std::string_view message,
    const bool mayRequestAuthorization) {
    @autoreleasepool {
        NSString* notificationTitle = FromUtf8(title);
        NSString* notificationMessage = FromUtf8(message);
        UNUserNotificationCenter* center =
            UNUserNotificationCenter.currentNotificationCenter;
        [center getNotificationSettingsWithCompletionHandler:
            ^(UNNotificationSettings* settings) {
                if (settings.authorizationStatus ==
                        UNAuthorizationStatusAuthorized ||
                    settings.authorizationStatus ==
                        UNAuthorizationStatusProvisional) {
                    DeliverNotification(
                        notificationTitle,
                        notificationMessage);
                    return;
                }
                if (!mayRequestAuthorization ||
                    settings.authorizationStatus !=
                        UNAuthorizationStatusNotDetermined) {
                    return;
                }
                [center
                    requestAuthorizationWithOptions:
                        UNAuthorizationOptionAlert
                    completionHandler:
                        ^(BOOL granted, NSError* error) {
                            static_cast<void>(error);
                            if (granted) {
                                DeliverNotification(
                                    notificationTitle,
                                    notificationMessage);
                            }
                        }];
            }];
    }
}

int RunManagementApplication(
    const ManagementWindowOptions& options) {
    @autoreleasepool {
        NSRunningApplication* existing = ExistingApplication();
        if (existing != nil) {
            NSString* name = options.startupMode
                ? kStartupNotification
                : (options.startHidden
                    ? kResidentNotification
                    : kShowNotification);
            NSDictionary* userInfo =
                options.focusPassword
                ? @{kFocusPasswordKey : @YES}
                : nil;
            [NSDistributedNotificationCenter.defaultCenter
                postNotificationName:name
                              object:kBundleIdentifier
                            userInfo:userInfo
                  deliverImmediately:YES];
            if (!options.startHidden && !options.startupMode) {
                [existing activateWithOptions:
                    NSApplicationActivateAllWindows];
            }
            return 0;
        }

        NSApplication* application =
            NSApplication.sharedApplication;
        [application setActivationPolicy:
            NSApplicationActivationPolicyAccessory];
        OPAAppDelegate* delegate =
            [[OPAAppDelegate alloc] initWithOptions:options];
        [delegate installEventHandlers];
        application.delegate = delegate;
        [application run];
        return delegate.exitCode;
    }
}

}  // namespace opa::macos
