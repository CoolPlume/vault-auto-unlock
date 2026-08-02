#include "domain/settings.h"

#include <cstdint>
#include <utility>

namespace opa::domain
{
namespace
{

[[nodiscard]] bool IsContinuation(const std::uint8_t byte) noexcept
{
    return (byte & 0xc0U) == 0x80U;
}

[[nodiscard]] bool IsValidUtf8(const std::string_view input) noexcept
{
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(input.data());
    std::size_t index = 0;
    while (index < input.size())
    {
        const std::uint8_t first = bytes[index];
        if (first <= 0x7fU)
        {
            ++index;
            continue;
        }
        if (first >= 0xc2U && first <= 0xdfU)
        {
            if (index + 1 >= input.size() || !IsContinuation(bytes[index + 1]))
            {
                return false;
            }
            index += 2;
            continue;
        }
        if (first >= 0xe0U && first <= 0xefU)
        {
            if (index + 2 >= input.size() || !IsContinuation(bytes[index + 1]) ||
                !IsContinuation(bytes[index + 2]))
            {
                return false;
            }
            const std::uint8_t second = bytes[index + 1];
            if ((first == 0xe0U && second < 0xa0U) ||
                (first == 0xedU && second > 0x9fU))
            {
                return false;
            }
            index += 3;
            continue;
        }
        if (first >= 0xf0U && first <= 0xf4U)
        {
            if (index + 3 >= input.size() || !IsContinuation(bytes[index + 1]) ||
                !IsContinuation(bytes[index + 2]) || !IsContinuation(bytes[index + 3]))
            {
                return false;
            }
            const std::uint8_t second = bytes[index + 1];
            if ((first == 0xf0U && second < 0x90U) ||
                (first == 0xf4U && second > 0x8fU))
            {
                return false;
            }
            index += 4;
            continue;
        }
        return false;
    }
    return true;
}

[[nodiscard]] bool IsValidPassword(const std::string& password) noexcept
{
    return password.size() <= kMaximumPasswordBytes && IsValidUtf8(password) &&
           password.find('\r') == std::string::npos &&
           password.find('\n') == std::string::npos &&
           password.find('\0') == std::string::npos;
}

[[nodiscard]] bool IsValidLoginDelay(const int seconds) noexcept
{
    return seconds >= kMinimumLoginDelaySeconds && seconds <= kMaximumLoginDelaySeconds;
}

[[nodiscard]] bool IsValidUnlockTimeout(const int seconds) noexcept
{
    return seconds >= kMinimumUnlockTimeoutSeconds &&
           seconds <= kMaximumUnlockTimeoutSeconds;
}

[[nodiscard]] bool IsValidWindowPlacement(const WindowPlacement& window) noexcept
{
    return !window.valid ||
           (window.width >= 320 && window.height >= 240 && window.width <= 10000 &&
            window.height <= 10000 && window.x >= -100000 && window.x <= 100000 &&
            window.y >= -100000 && window.y <= 100000 &&
            (window.dpi == 0 || (window.dpi >= 48 && window.dpi <= 960)));
}

[[nodiscard]] bool IsValidSidebarPresentation(
    const SidebarPresentationPreference& preference) noexcept
{
    const bool validWidth = !preference.expandedWidth ||
                            IsValidSidebarExpandedWidth(*preference.expandedWidth);
    const bool validForm = preference.form == SidebarForm::Expanded ||
                           preference.form == SidebarForm::Compact;
    return validWidth && validForm;
}

} // namespace

SidebarPresentationPreference NormalizeSidebarPresentationPreference(
    SidebarPresentationPreference preference) noexcept
{
    if (preference.form != SidebarForm::Expanded &&
        preference.form != SidebarForm::Compact)
    {
        preference.form = SidebarForm::Expanded;
    }
    if (preference.expandedWidth &&
        !IsValidSidebarExpandedWidth(*preference.expandedWidth))
    {
        preference.expandedWidth.reset();
    }
    return preference;
}

SidebarPresentationState ResolveSidebarPresentation(
    SidebarPresentationPreference preference, const int logicalWindowWidth) noexcept
{
    preference = NormalizeSidebarPresentationPreference(std::move(preference));

    SidebarPresentationState result;
    result.preference = preference;
    result.forcedCompact = logicalWindowWidth < kSidebarForcedCompactBreakpoint &&
                           preference.form == SidebarForm::Expanded;
    result.effectiveExpandedWidth = preference.expandedWidth.value_or(
        logicalWindowWidth >= kSidebarWideBreakpoint ? kSidebarWideDefaultExpandedWidth
                                                     : kSidebarDefaultExpandedWidth);
    result.effectiveForm = logicalWindowWidth < kSidebarForcedCompactBreakpoint
                               ? SidebarForm::Compact
                               : preference.form;
    result.effectiveWidth = result.effectiveForm == SidebarForm::Compact
                                ? kSidebarCompactWidth
                                : result.effectiveExpandedWidth;
    return result;
}

DraftValidation ValidateDraft(const AppSettings& settings) noexcept
{
    DraftValidation result;
    result.passwordValid = IsValidPassword(settings.password);
    result.loginUnlockPasswordPresent =
        !settings.loginUnlock || !settings.password.empty();
    result.loginDelayValid = IsValidLoginDelay(settings.loginDelaySeconds);
    result.unlockTimeoutValid = IsValidUnlockTimeout(settings.unlockTimeoutSeconds);
    result.windowPlacementValid = IsValidWindowPlacement(settings.window);
    result.sidebarPresentationValid =
        IsValidSidebarPresentation(settings.sidebarPresentation);
    result.valid = result.passwordValid && result.loginUnlockPasswordPresent &&
                   result.loginDelayValid && result.unlockTimeoutValid &&
                   result.windowPlacementValid && result.sidebarPresentationValid;
    return result;
}

std::expected<void, SettingsError> ValidateSettings(
    const AppSettings& settings) noexcept
{
    const DraftValidation validation = ValidateDraft(settings);
    if (!validation.passwordValid)
    {
        return std::unexpected(SettingsError{SettingsErrorCode::InvalidPassword, 0});
    }
    if (!validation.loginUnlockPasswordPresent)
    {
        return std::unexpected(
            SettingsError{SettingsErrorCode::PasswordRequiredForLoginUnlock, 0});
    }
    if (!validation.loginDelayValid)
    {
        return std::unexpected(SettingsError{SettingsErrorCode::InvalidLoginDelay, 0});
    }
    if (!validation.unlockTimeoutValid)
    {
        return std::unexpected(
            SettingsError{SettingsErrorCode::InvalidUnlockTimeout, 0});
    }
    if (!validation.windowPlacementValid)
    {
        return std::unexpected(
            SettingsError{SettingsErrorCode::InvalidWindowPlacement, 0});
    }
    if (!validation.sidebarPresentationValid)
    {
        return std::unexpected(SettingsError{SettingsErrorCode::InvalidValue, 0});
    }
    return {};
}

bool FunctionalSettingsEqual(const AppSettings& left, const AppSettings& right) noexcept
{
    return left.password == right.password && left.loginUnlock == right.loginUnlock &&
           left.residentStartup == right.residentStartup &&
           left.loginDelaySeconds == right.loginDelaySeconds &&
           left.unlockTimeoutSeconds == right.unlockTimeoutSeconds &&
           left.closePreference == right.closePreference;
}

} // namespace opa::domain
