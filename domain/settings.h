#pragma once

#include <cstddef>
#include <expected>
#include <optional>
#include <string>

namespace opa::domain
{

inline constexpr std::size_t kMaximumPasswordBytes = 16 * 1024;
inline constexpr int kMinimumLoginDelaySeconds = 0;
inline constexpr int kMaximumLoginDelaySeconds = 600;
inline constexpr int kMinimumUnlockTimeoutSeconds = 10;
inline constexpr int kMaximumUnlockTimeoutSeconds = 180;

enum class ClosePreference
{
    Ask,
    Exit,
    Resident,
};

enum class SidebarForm
{
    Expanded,
    Compact,
};

inline constexpr int kSidebarCompactWidth = 64;
inline constexpr int kSidebarMinimumExpandedWidth = 200;
inline constexpr int kSidebarMaximumExpandedWidth = 300;
inline constexpr int kSidebarForcedCompactBreakpoint = 800;
inline constexpr int kSidebarWideBreakpoint = 1120;
inline constexpr int kSidebarDefaultExpandedWidth = 216;
inline constexpr int kSidebarWideDefaultExpandedWidth = 240;

struct SidebarPresentationPreference
{
    SidebarForm form = SidebarForm::Expanded;
    std::optional<int> expandedWidth;

    [[nodiscard]] bool operator==(const SidebarPresentationPreference&) const noexcept =
        default;
};

struct SidebarPresentationState
{
    SidebarPresentationPreference preference;
    SidebarForm effectiveForm = SidebarForm::Expanded;
    bool forcedCompact = false;
    int effectiveExpandedWidth = kSidebarDefaultExpandedWidth;
    int effectiveWidth = kSidebarDefaultExpandedWidth;

    [[nodiscard]] bool operator==(const SidebarPresentationState&) const noexcept =
        default;
};

[[nodiscard]] constexpr bool IsValidSidebarExpandedWidth(const int width) noexcept
{
    return width >= kSidebarMinimumExpandedWidth &&
           width <= kSidebarMaximumExpandedWidth;
}

[[nodiscard]] SidebarPresentationPreference NormalizeSidebarPresentationPreference(
    SidebarPresentationPreference preference) noexcept;

[[nodiscard]] SidebarPresentationState ResolveSidebarPresentation(
    SidebarPresentationPreference preference, int logicalWindowWidth) noexcept;

struct WindowPlacement
{
    bool valid = false;
    int x = 0;
    int y = 0;
    int width = 840;
    int height = 760;
    unsigned int dpi = 0;

    [[nodiscard]] bool operator==(const WindowPlacement&) const noexcept = default;
};

struct AppSettings
{
    std::string password;
    // Runtime authorization derived from the platform-owned acknowledgement
    // marker. This value is deliberately not serialized into settings.ini.
    bool plaintextRiskAcknowledged = false;
    bool loginUnlock = false;
    bool residentStartup = false;
    int loginDelaySeconds = 20;
    int unlockTimeoutSeconds = 90;
    ClosePreference closePreference = ClosePreference::Ask;
    WindowPlacement window;
    SidebarPresentationPreference sidebarPresentation;

    [[nodiscard]] bool operator==(const AppSettings&) const noexcept = default;
};

enum class SettingsErrorCode
{
    DocumentTooLarge,
    InvalidSection,
    MissingEquals,
    MissingSectionOrKey,
    DuplicateKey,
    InvalidValue,
    IncompleteWindowPlacement,
    InvalidPassword,
    PasswordRequiredForLoginUnlock,
    InvalidLoginDelay,
    InvalidUnlockTimeout,
    InvalidWindowPlacement,
    UnsupportedFormatVersion,
};

struct SettingsError
{
    SettingsErrorCode code = SettingsErrorCode::InvalidValue;
    std::size_t line = 0;

    [[nodiscard]] bool operator==(const SettingsError&) const noexcept = default;
};

struct DraftValidation
{
    bool valid = true;
    bool passwordValid = true;
    bool loginUnlockPasswordPresent = true;
    bool loginDelayValid = true;
    bool unlockTimeoutValid = true;
    bool windowPlacementValid = true;
    bool sidebarPresentationValid = true;

    [[nodiscard]] bool operator==(const DraftValidation&) const noexcept = default;
};

[[nodiscard]] DraftValidation ValidateDraft(const AppSettings& settings) noexcept;

[[nodiscard]] std::expected<void, SettingsError> ValidateSettings(
    const AppSettings& settings) noexcept;

[[nodiscard]] bool FunctionalSettingsEqual(const AppSettings& left,
                                           const AppSettings& right) noexcept;

} // namespace opa::domain
