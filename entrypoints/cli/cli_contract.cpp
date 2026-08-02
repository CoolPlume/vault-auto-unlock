#include "entrypoints/cli/cli_contract.h"

#include "application/results/last_result_code.h"

namespace opa::cli {

std::string_view StatusCode(
    const application::ErrorCode code) noexcept {
    return application::LastResultCode(code);
}

int ExitCode(const application::ErrorCode code) noexcept {
    switch (code) {
        case application::ErrorCode::CredentialMissing:
        case application::ErrorCode::CredentialRiskAcknowledgementRequired:
            return 4;
        case application::ErrorCode::AmbiguousTargets:
            return 5;
        case application::ErrorCode::UnsupportedPasswordField:
            return 6;
        case application::ErrorCode::UnlockTimeout:
            return 7;
        case application::ErrorCode::TargetRevalidationFailed:
            return 8;
        case application::ErrorCode::TargetChanged:
            return 9;
        case application::ErrorCode::CredentialEncoding:
        case application::ErrorCode::CredentialWrite:
            return 10;
        case application::ErrorCode::SubmitFailed:
            return 11;
        case application::ErrorCode::UnlockNotConfirmed:
            return 13;
        case application::ErrorCode::Cancelled:
            return 14;
        case application::ErrorCode::UnsupportedPlatform:
            return 69;
        case application::ErrorCode::StorageUnavailable:
        case application::ErrorCode::SettingsMissing:
        case application::ErrorCode::InvalidSettings:
        case application::ErrorCode::SettingsIo:
        case application::ErrorCode::StartupRegistration:
        case application::ErrorCode::PlatformInitialization:
        case application::ErrorCode::PermissionRequired:
        case application::ErrorCode::Internal:
            return 70;
    }
    return 70;
}

std::string_view StatusCode(
    const domain::UnlockOutcome outcome) noexcept {
    return application::LastResultCode(outcome);
}

int ExitCode(const domain::UnlockOutcome) noexcept {
    return 0;
}

std::string_view StatusCode(
    const domain::UnlockObservation& observation) noexcept {
    return application::LastResultCode(observation);
}

}  // namespace opa::cli
