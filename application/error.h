#pragma once

#include <string>

namespace opa::application
{

enum class ErrorCode
{
    StorageUnavailable,
    SettingsMissing,
    InvalidSettings,
    SettingsIo,
    StartupRegistration,
    CredentialMissing,
    CredentialRiskAcknowledgementRequired,
    AmbiguousTargets,
    UnsupportedPasswordField,
    UnlockTimeout,
    Cancelled,
    TargetRevalidationFailed,
    TargetChanged,
    CredentialEncoding,
    CredentialWrite,
    SubmitFailed,
    UnlockNotConfirmed,
    PlatformInitialization,
    PermissionRequired,
    UnsupportedPlatform,
    Internal,
};

struct Error
{
    ErrorCode code = ErrorCode::Internal;
    std::string diagnostic;
    int nativeCode = 0;

    [[nodiscard]] bool operator==(const Error&) const noexcept = default;
};

} // namespace opa::application
