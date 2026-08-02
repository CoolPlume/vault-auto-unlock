#include "platform/macos/unlock_platform_macos.h"

#include "platform/macos/accessibility_authorization_macos.h"
#include "platform/macos/process_verify.h"
#include "platform/macos/ui_smoke_mode_macos.h"

#import <AppKit/AppKit.h>
#import <ApplicationServices/ApplicationServices.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

constexpr std::size_t kMaximumAccessibilityNodes = 5000;
constexpr int kMaximumAccessibilityDepth = 64;
constexpr float kAccessibilityMessagingTimeoutSeconds = 0.25F;

NSString* const kOnePasswordBundleIdentifier = @"com.1password.1password";
constexpr std::string_view kChineseLockTitle = "锁定屏幕 — 1Password";
constexpr std::string_view kEnglishLockTitle = "Lock Screen — 1Password";
constexpr std::string_view kChineseUnlockedSuffix = "所有项目 — 1Password";
constexpr std::string_view kEnglishUnlockedSuffix = "All Items — 1Password";

class ScopedCF final
{
  public:
    ScopedCF() noexcept = default;
    explicit ScopedCF(CFTypeRef value) noexcept : value_(value)
    {
    }
    ScopedCF(const ScopedCF&) = delete;
    ScopedCF& operator=(const ScopedCF&) = delete;
    ScopedCF(ScopedCF&& other) noexcept : value_(std::exchange(other.value_, nullptr))
    {
    }
    ScopedCF& operator=(ScopedCF&& other) noexcept
    {
        if (this != &other)
        {
            reset(std::exchange(other.value_, nullptr));
        }
        return *this;
    }
    ~ScopedCF()
    {
        reset();
    }

    void reset(CFTypeRef replacement = nullptr) noexcept
    {
        if (value_ != nullptr)
        {
            CFRelease(value_);
        }
        value_ = replacement;
    }

    [[nodiscard]] CFTypeRef get() const noexcept
    {
        return value_;
    }
    explicit operator bool() const noexcept
    {
        return value_ != nullptr;
    }

  private:
    CFTypeRef value_ = nullptr;
};

class ScopedAX final
{
  public:
    ScopedAX() noexcept = default;
    explicit ScopedAX(AXUIElementRef value, bool retain = false) noexcept
        : value_(value)
    {
        if (retain && value_ != nullptr)
        {
            CFRetain(value_);
        }
    }
    ScopedAX(const ScopedAX&) = delete;
    ScopedAX& operator=(const ScopedAX&) = delete;
    ScopedAX(ScopedAX&& other) noexcept : value_(std::exchange(other.value_, nullptr))
    {
    }
    ScopedAX& operator=(ScopedAX&& other) noexcept
    {
        if (this != &other)
        {
            reset(std::exchange(other.value_, nullptr));
        }
        return *this;
    }
    ~ScopedAX()
    {
        reset();
    }

    void reset(AXUIElementRef replacement = nullptr) noexcept
    {
        if (value_ != nullptr)
        {
            CFRelease(value_);
        }
        value_ = replacement;
    }

    [[nodiscard]] AXUIElementRef get() const noexcept
    {
        return value_;
    }
    explicit operator bool() const noexcept
    {
        return value_ != nullptr;
    }

  private:
    AXUIElementRef value_ = nullptr;
};

struct UnlockTarget
{
    pid_t processId = 0;
    CFHashCode windowIdentity = 0;
    CFHashCode passwordFieldIdentity = 0;
    std::string windowTitle;
    ScopedAX window;
    ScopedAX passwordField;
    ScopedAX unlockButton;
};

struct Inspection
{
    int verifiedProcessCount = 0;
    int secureFieldCount = 0;
    int unlockButtonCount = 0;
    int visibleWindowCount = 0;
    int supportedLockWindowCount = 0;
    int knownUnlockedWindowCount = 0;
    int temporarilyUnavailableTargetCount = 0;
    std::optional<pid_t> temporarilyUnavailableProcessId;
    std::vector<UnlockTarget> targets;
};

[[nodiscard]] ScopedCF CopyAttribute(AXUIElementRef element, CFStringRef attribute)
{
    if (element == nullptr || attribute == nullptr)
    {
        return {};
    }

    CFTypeRef value = nullptr;
    if (AXUIElementCopyAttributeValue(element, attribute, &value) != kAXErrorSuccess ||
        value == nullptr)
    {
        return {};
    }
    return ScopedCF(value);
}

[[nodiscard]] std::string StringAttribute(AXUIElementRef element, CFStringRef attribute)
{
    ScopedCF value = CopyAttribute(element, attribute);
    if (!value || CFGetTypeID(value.get()) != CFStringGetTypeID())
    {
        return {};
    }

    NSString* text = (__bridge NSString*)value.get();
    return text.UTF8String != nullptr ? text.UTF8String : "";
}

[[nodiscard]] bool EqualsAttribute(AXUIElementRef element, CFStringRef attribute,
                                   CFStringRef expected)
{
    ScopedCF value = CopyAttribute(element, attribute);
    return value && CFGetTypeID(value.get()) == CFStringGetTypeID() &&
           CFStringCompare(static_cast<CFStringRef>(value.get()), expected, 0) ==
               kCFCompareEqualTo;
}

[[nodiscard]] std::optional<bool> BoolAttribute(AXUIElementRef element,
                                                CFStringRef attribute)
{
    ScopedCF value = CopyAttribute(element, attribute);
    if (!value || CFGetTypeID(value.get()) != CFBooleanGetTypeID())
    {
        return std::nullopt;
    }
    return CFBooleanGetValue(static_cast<CFBooleanRef>(value.get()));
}

[[nodiscard]] bool IsSecureTextField(
    AXUIElementRef element,
    const std::stop_token stopToken)
{
    if (stopToken.stop_requested())
    {
        return false;
    }
    if (EqualsAttribute(element, kAXRoleAttribute, CFSTR("AXSecureTextField")))
    {
        return true;
    }
    if (stopToken.stop_requested())
    {
        return false;
    }
    if (!EqualsAttribute(element, kAXRoleAttribute, kAXTextFieldRole))
    {
        return false;
    }

    ScopedCF subrole = CopyAttribute(element, kAXSubroleAttribute);
    return subrole && CFGetTypeID(subrole.get()) == CFStringGetTypeID() &&
           CFStringCompare(static_cast<CFStringRef>(subrole.get()),
                           CFSTR("AXSecureTextField"), 0) == kCFCompareEqualTo;
}

[[nodiscard]] bool ContainsUnlockWord(
    AXUIElementRef element,
    const std::stop_token stopToken)
{
    std::string combined;
    for (CFStringRef attribute : {kAXTitleAttribute, kAXDescriptionAttribute,
                                  kAXHelpAttribute, kAXValueAttribute})
    {
        if (stopToken.stop_requested())
        {
            return false;
        }
        const std::string part = StringAttribute(element, attribute);
        if (!part.empty())
        {
            combined.append(" ");
            combined.append(part);
        }
    }
    if (combined.empty())
    {
        return false;
    }

    NSString* text = [NSString stringWithUTF8String:combined.c_str()];
    NSString* lower = text.lowercaseString;
    return [lower containsString:@"unlock"] || [lower containsString:@"解锁"] ||
           [lower containsString:@"解鎖"];
}

[[nodiscard]] bool EndsWith(const std::string_view value,
                            const std::string_view suffix) noexcept
{
    return value.size() >= suffix.size() &&
           value.substr(value.size() - suffix.size()) == suffix;
}

[[nodiscard]] bool IsSupportedLockTitle(const std::string_view title) noexcept
{
    return title == kChineseLockTitle || title == kEnglishLockTitle;
}

[[nodiscard]] bool IsKnownUnlockedTitle(const std::string_view title) noexcept
{
    return !title.empty() && !IsSupportedLockTitle(title) &&
           (EndsWith(title, kChineseUnlockedSuffix) ||
            EndsWith(title, kEnglishUnlockedSuffix));
}

void WalkAccessibilityTree(AXUIElementRef element, std::vector<ScopedAX>& secure_fields,
                           std::vector<ScopedAX>& unlock_buttons, std::size_t& visited,
                           const int depth, const std::stop_token stopToken)
{
    if (stopToken.stop_requested() || element == nullptr ||
        depth > kMaximumAccessibilityDepth ||
        visited >= kMaximumAccessibilityNodes)
    {
        return;
    }
    ++visited;

    if (IsSecureTextField(element, stopToken))
    {
        secure_fields.emplace_back(element, true);
    }
    else if (EqualsAttribute(element, kAXRoleAttribute, kAXButtonRole) &&
             ContainsUnlockWord(element, stopToken))
    {
        unlock_buttons.emplace_back(element, true);
    }

    if (stopToken.stop_requested())
    {
        return;
    }
    ScopedCF children = CopyAttribute(element, kAXChildrenAttribute);
    if (!children || CFGetTypeID(children.get()) != CFArrayGetTypeID())
    {
        return;
    }

    const CFArrayRef array = static_cast<CFArrayRef>(children.get());
    const CFIndex count = CFArrayGetCount(array);
    for (CFIndex index = 0; index < count; ++index)
    {
        if (stopToken.stop_requested())
        {
            return;
        }
        const CFTypeRef child = CFArrayGetValueAtIndex(array, index);
        if (child == nullptr || CFGetTypeID(child) != AXUIElementGetTypeID())
        {
            continue;
        }
        WalkAccessibilityTree(static_cast<AXUIElementRef>(const_cast<void*>(child)),
                              secure_fields, unlock_buttons, visited, depth + 1,
                              stopToken);
    }
}

[[nodiscard]] std::expected<Inspection, opa::application::Error>
InspectOnePassword(const std::stop_token stopToken)
{
    if (stopToken.stop_requested())
    {
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::Cancelled, {}, 0});
    }
    Inspection inspection;
    const auto verified = opa::macos::GetVerifiedProcesses();
    inspection.verifiedProcessCount = static_cast<int>(verified.size());

    for (const auto& process : verified)
    {
        if (stopToken.stop_requested())
        {
            return std::unexpected(opa::application::Error{
                opa::application::ErrorCode::Cancelled, {}, 0});
        }
        ScopedAX application(AXUIElementCreateApplication(process.processId));
        if (!application)
        {
            continue;
        }
        static_cast<void>(AXUIElementSetMessagingTimeout(
            application.get(), kAccessibilityMessagingTimeoutSeconds));

        ScopedCF windows = CopyAttribute(application.get(), kAXWindowsAttribute);
        if (!windows || CFGetTypeID(windows.get()) != CFArrayGetTypeID())
        {
            continue;
        }

        const CFArrayRef array = static_cast<CFArrayRef>(windows.get());
        const CFIndex count = CFArrayGetCount(array);
        inspection.visibleWindowCount += static_cast<int>(count);

        for (CFIndex index = 0; index < count; ++index)
        {
            if (stopToken.stop_requested())
            {
                return std::unexpected(opa::application::Error{
                    opa::application::ErrorCode::Cancelled, {}, 0});
            }
            const CFTypeRef raw_window = CFArrayGetValueAtIndex(array, index);
            if (raw_window == nullptr ||
                CFGetTypeID(raw_window) != AXUIElementGetTypeID())
            {
                continue;
            }
            AXUIElementRef window =
                static_cast<AXUIElementRef>(const_cast<void*>(raw_window));
            if (!EqualsAttribute(window, kAXRoleAttribute, kAXWindowRole))
            {
                continue;
            }
            const std::string windowTitle = StringAttribute(window, kAXTitleAttribute);
            const bool supportedLockWindow = IsSupportedLockTitle(windowTitle);
            if (supportedLockWindow)
            {
                ++inspection.supportedLockWindowCount;
            }
            else if (IsKnownUnlockedTitle(windowTitle))
            {
                ++inspection.knownUnlockedWindowCount;
            }

            std::vector<ScopedAX> fields;
            std::vector<ScopedAX> buttons;
            std::size_t visited = 0;
            WalkAccessibilityTree(
                window, fields, buttons, visited, 0, stopToken);
            if (stopToken.stop_requested())
            {
                return std::unexpected(opa::application::Error{
                    opa::application::ErrorCode::Cancelled, {}, 0});
            }

            inspection.secureFieldCount += static_cast<int>(fields.size());
            inspection.unlockButtonCount += static_cast<int>(buttons.size());

            if (supportedLockWindow && fields.size() == 1 && buttons.size() <= 1)
            {
                const bool fieldEnabled =
                    BoolAttribute(fields.front().get(), kAXEnabledAttribute)
                        .value_or(true);
                if (!fieldEnabled)
                {
                    ++inspection.temporarilyUnavailableTargetCount;
                    inspection.temporarilyUnavailableProcessId = process.processId;
                    continue;
                }
                UnlockTarget target;
                target.processId = process.processId;
                target.windowIdentity = CFHash(window);
                target.passwordFieldIdentity = CFHash(fields.front().get());
                target.windowTitle = windowTitle;
                target.window = ScopedAX(window, true);
                target.passwordField = std::move(fields.front());
                if (!buttons.empty())
                {
                    target.unlockButton = std::move(buttons.front());
                }
                inspection.targets.push_back(std::move(target));
            }
        }
    }
    return inspection;
}

[[nodiscard]] bool RequestOnePasswordWindow()
{
    NSURL* application_url = [NSWorkspace.sharedWorkspace
        URLForApplicationWithBundleIdentifier:kOnePasswordBundleIdentifier];
    if (application_url == nullptr)
    {
        return false;
    }

    NSWorkspaceOpenConfiguration* configuration =
        [NSWorkspaceOpenConfiguration configuration];
    configuration.activates = NO;
    [NSWorkspace.sharedWorkspace openApplicationAtURL:application_url
                                        configuration:configuration
                                    completionHandler:nullptr];
    return true;
}

[[nodiscard]] bool PressKey(const pid_t process_id, const CGKeyCode key_code)
{
    ScopedCF key_down(CGEventCreateKeyboardEvent(nullptr, key_code, true));
    ScopedCF key_up(CGEventCreateKeyboardEvent(nullptr, key_code, false));
    if (!key_down || !key_up)
    {
        return false;
    }
    CGEventPostToPid(process_id,
                     reinterpret_cast<CGEventRef>(const_cast<void*>(key_down.get())));
    CGEventPostToPid(process_id,
                     reinterpret_cast<CGEventRef>(const_cast<void*>(key_up.get())));
    return true;
}

[[nodiscard]] bool PressReturn(const pid_t process_id)
{
    constexpr CGKeyCode kReturnKeyCode = 36;
    return PressKey(process_id, kReturnKeyCode);
}

[[nodiscard]] bool PressEscape(const pid_t process_id)
{
    constexpr CGKeyCode kEscapeKeyCode = 53;
    return PressKey(process_id, kEscapeKeyCode);
}

[[nodiscard]] bool SetPassword(AXUIElementRef password_field,
                               const std::string_view password)
{
    if (password_field == nullptr || password.empty())
    {
        return false;
    }

    ScopedCF value(CFStringCreateWithBytes(
        kCFAllocatorDefault, reinterpret_cast<const UInt8*>(password.data()),
        static_cast<CFIndex>(password.size()), kCFStringEncodingUTF8, false));
    if (!value)
    {
        return false;
    }

    if (AXUIElementSetAttributeValue(password_field, kAXFocusedAttribute,
                                     kCFBooleanTrue) != kAXErrorSuccess ||
        !BoolAttribute(password_field, kAXFocusedAttribute).value_or(false))
    {
        return false;
    }
    return AXUIElementSetAttributeValue(password_field, kAXValueAttribute,
                                        value.get()) == kAXErrorSuccess;
}

} // namespace

namespace opa::macos
{

struct TargetIdentity
{
    pid_t processId = 0;
    CFHashCode windowIdentity = 0;
    CFHashCode passwordFieldIdentity = 0;
    std::string windowTitle;
};

struct MacUnlockPlatform::Impl
{
    std::optional<TargetIdentity> target;
    std::optional<pid_t> priorFrontmostProcessId;
};

MacUnlockPlatform::MacUnlockPlatform() : impl_(std::make_unique<Impl>())
{
}

MacUnlockPlatform::~MacUnlockPlatform()
{
    finishUnlockAttempt();
}

MacUnlockPlatform::MacUnlockPlatform(MacUnlockPlatform&&) noexcept = default;

MacUnlockPlatform& MacUnlockPlatform::operator=(MacUnlockPlatform&&) noexcept = default;

std::expected<domain::UnlockObservation, application::Error> MacUnlockPlatform::observe(
    const std::stop_token stopToken)
{
    if (stopToken.stop_requested())
    {
        return std::unexpected(
            application::Error{application::ErrorCode::Cancelled, {}, 0});
    }
    if (!impl_)
    {
        return std::unexpected(application::Error{
            application::ErrorCode::PlatformInitialization,
            "unlock_platform",
            0});
    }
    if (IsMacUiSmokeTestMode())
    {
        impl_->target.reset();
        domain::UnlockObservation observation;
        observation.state = domain::CurrentState::NotRunning;
        return observation;
    }
    const auto accessibility = ObserveAccessibilityAuthorization();
    if (!accessibility.trusted)
    {
        impl_->target.reset();
        return std::unexpected(application::Error{
            application::ErrorCode::PermissionRequired,
            accessibility.historyError ? accessibility.historyError->diagnostic
                                       : "AXIsProcessTrusted",
            accessibility.historyError ? accessibility.historyError->nativeCode : 0});
    }

    auto inspected = InspectOnePassword(stopToken);
    if (!inspected)
    {
        impl_->target.reset();
        return std::unexpected(inspected.error());
    }
    ::Inspection inspection = std::move(*inspected);
    const int compatibleTargetCount = static_cast<int>(inspection.targets.size());
    if (inspection.targets.size() == 1)
    {
        const ::UnlockTarget& target = inspection.targets.front();
        impl_->target =
            TargetIdentity{target.processId, target.windowIdentity,
                           target.passwordFieldIdentity, target.windowTitle};
    }
    else
    {
        impl_->target.reset();
    }

    domain::UnlockObservation observation;
    domain::UnlockDiagnostics& diagnostics = observation.diagnostics;
    diagnostics.verifiedProcessCount = inspection.verifiedProcessCount;
    diagnostics.visibleWindowCount = inspection.visibleWindowCount;
    diagnostics.rawPasswordElementCount = inspection.secureFieldCount;
    diagnostics.compatibleTargetCount = compatibleTargetCount;
    diagnostics.supportedLockWindowCount =
        inspection.supportedLockWindowCount;
    diagnostics.knownUnlockedWindowCount =
        inspection.knownUnlockedWindowCount;
    diagnostics.submitElementCount = inspection.unlockButtonCount;

    const bool ambiguous = inspection.secureFieldCount > 1 ||
        compatibleTargetCount > 1 ||
        inspection.supportedLockWindowCount > 1;
    const bool clearlyUnlocked =
        inspection.knownUnlockedWindowCount == 1 &&
        inspection.secureFieldCount == 0 &&
        inspection.supportedLockWindowCount == 0;
    const bool temporarilyUnavailable =
        inspection.temporarilyUnavailableTargetCount == 1 &&
        inspection.supportedLockWindowCount == 1 &&
        inspection.secureFieldCount == 1;
    if (ambiguous) {
        observation.state = domain::CurrentState::Indeterminate;
        observation.indeterminateReason =
            domain::IndeterminateReason::Ambiguous;
    } else if (temporarilyUnavailable) {
        observation.state = domain::CurrentState::Locked;
        observation.readiness =
            domain::LockTargetReadiness::TemporarilyUnavailable;
    } else if (compatibleTargetCount == 1) {
        observation.state = domain::CurrentState::Locked;
        observation.readiness = domain::LockTargetReadiness::Ready;
    } else if (clearlyUnlocked) {
        observation.state = domain::CurrentState::Unlocked;
    } else if (inspection.secureFieldCount > 0) {
        observation.state = domain::CurrentState::Unsupported;
    } else if (inspection.verifiedProcessCount == 0) {
        observation.state = domain::CurrentState::NotRunning;
    } else {
        observation.state = domain::CurrentState::Indeterminate;
        observation.indeterminateReason =
            domain::IndeterminateReason::Unclassified;
    }
    return observation;
}

void MacUnlockPlatform::requestOnePasswordWindow()
{
    if (IsMacUiSmokeTestMode())
    {
        return;
    }
    if (impl_)
    {
        NSRunningApplication* frontmost =
            NSWorkspace.sharedWorkspace.frontmostApplication;
        if (frontmost != nil && frontmost.processIdentifier > 0)
        {
            impl_->priorFrontmostProcessId = frontmost.processIdentifier;
        }
        else
        {
            impl_->priorFrontmostProcessId.reset();
        }
    }
    static_cast<void>(RequestOnePasswordWindow());
}

void MacUnlockPlatform::prepareTemporarilyUnavailableTarget()
{
    if (IsMacUiSmokeTestMode())
    {
        return;
    }
    if (!impl_ || !ObserveAccessibilityAuthorization().trusted)
    {
        return;
    }
    auto inspected = InspectOnePassword({});
    if (!inspected)
    {
        return;
    }
    const ::Inspection& inspection = *inspected;
    if (inspection.verifiedProcessCount != 1 ||
        inspection.supportedLockWindowCount != 1 || inspection.secureFieldCount != 1 ||
        inspection.temporarilyUnavailableTargetCount != 1 ||
        inspection.knownUnlockedWindowCount != 0 || !inspection.targets.empty() ||
        !inspection.temporarilyUnavailableProcessId)
    {
        return;
    }
    static_cast<void>(PressEscape(*inspection.temporarilyUnavailableProcessId));
}

void MacUnlockPlatform::finishUnlockAttempt() noexcept
{
    if (IsMacUiSmokeTestMode())
    {
        return;
    }
    if (!impl_ || !impl_->priorFrontmostProcessId)
    {
        return;
    }
    NSRunningApplication* prior = [NSRunningApplication
        runningApplicationWithProcessIdentifier:*impl_->priorFrontmostProcessId];
    if (prior != nil && !prior.terminated)
    {
        [prior activateWithOptions:0];
    }
    impl_->priorFrontmostProcessId.reset();
}

std::expected<void, application::Error> MacUnlockPlatform::submitCredential(
    const std::string_view passwordValue, const std::stop_token stopToken)
{
    if (stopToken.stop_requested())
    {
        return std::unexpected(application::Error{application::ErrorCode::Cancelled, {}, 0});
    }
    if (IsMacUiSmokeTestMode())
    {
        return std::unexpected(application::Error{
            application::ErrorCode::PlatformInitialization,
            "ui_smoke_isolated",
            0});
    }
    if (!impl_ || !impl_->target)
    {
        return std::unexpected(application::Error{application::ErrorCode::TargetRevalidationFailed,
                                           "missing_target_identity", 0});
    }

    const TargetIdentity expected = *impl_->target;
    const auto restoreFrontmost = [this]() { finishUnlockAttempt(); };
    const auto matchesExpected = [&expected](const ::UnlockTarget& target) {
        return target.processId == expected.processId &&
               target.windowIdentity == expected.windowIdentity &&
               target.passwordFieldIdentity == expected.passwordFieldIdentity &&
               target.windowTitle == expected.windowTitle;
    };

    auto refreshedInspection = InspectOnePassword(stopToken);
    if (!refreshedInspection)
    {
        restoreFrontmost();
        return std::unexpected(refreshedInspection.error());
    }
    ::Inspection refreshed = std::move(*refreshedInspection);
    if (refreshed.targets.size() != 1 || refreshed.secureFieldCount != 1 ||
        refreshed.supportedLockWindowCount != 1 ||
        !matchesExpected(refreshed.targets.front()))
    {
        impl_->target.reset();
        restoreFrontmost();
        return std::unexpected(application::Error{application::ErrorCode::TargetRevalidationFailed,
                                           "window_or_field_identity_changed", 0});
    }
    if (passwordValue.empty())
    {
        restoreFrontmost();
        return std::unexpected(application::Error{
            application::ErrorCode::CredentialMissing, {}, 0});
    }

    if (stopToken.stop_requested())
    {
        restoreFrontmost();
        return std::unexpected(application::Error{application::ErrorCode::Cancelled, {}, 0});
    }

    ::UnlockTarget& current = refreshed.targets.front();
    if (!SetPassword(current.passwordField.get(), passwordValue))
    {
        impl_->target.reset();
        restoreFrontmost();
        return std::unexpected(application::Error{application::ErrorCode::CredentialWrite,
                                           "AXUIElementSetAttributeValue", 0});
    }
    auto beforeSubmitInspection = InspectOnePassword(stopToken);
    if (!beforeSubmitInspection)
    {
        impl_->target.reset();
        restoreFrontmost();
        return std::unexpected(beforeSubmitInspection.error());
    }
    ::Inspection beforeSubmit = std::move(*beforeSubmitInspection);
    if (beforeSubmit.targets.size() != 1 || beforeSubmit.secureFieldCount != 1 ||
        beforeSubmit.supportedLockWindowCount != 1 ||
        !matchesExpected(beforeSubmit.targets.front()))
    {
        impl_->target.reset();
        restoreFrontmost();
        return std::unexpected(application::Error{application::ErrorCode::TargetChanged,
                                           "target_changed_after_write", 0});
    }

    bool submitted = false;
    ::UnlockTarget& confirmed = beforeSubmit.targets.front();
    if (confirmed.unlockButton)
    {
        submitted = AXUIElementPerformAction(confirmed.unlockButton.get(),
                                             kAXPressAction) == kAXErrorSuccess;
    }
    if (!submitted)
    {
        const bool passwordFieldFocused =
            BoolAttribute(confirmed.passwordField.get(), kAXFocusedAttribute)
                .value_or(false);
        if (passwordFieldFocused)
        {
            submitted = PressReturn(confirmed.processId);
        }
    }
    impl_->target.reset();
    restoreFrontmost();
    if (!submitted)
    {
        return std::unexpected(application::Error{application::ErrorCode::SubmitFailed, {}, 0});
    }
    return {};
}

} // namespace opa::macos
