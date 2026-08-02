#include "application/results/last_result_code.h"

namespace opa::application
{

std::string_view LastResultCode(const ErrorCode code) noexcept
{
    switch (code)
    {
    case ErrorCode::CredentialMissing:
        return "credential_missing";
    case ErrorCode::CredentialRiskAcknowledgementRequired:
        return "plaintext_risk_acknowledgement_required";
    case ErrorCode::AmbiguousTargets:
        return "ambiguous_password_fields";
    case ErrorCode::UnsupportedPasswordField:
        return "password_field_unsupported";
    case ErrorCode::UnlockTimeout:
        return "timeout_no_password_field";
    case ErrorCode::Cancelled:
        return "cancelled";
    case ErrorCode::TargetRevalidationFailed:
        return "target_revalidation_failed";
    case ErrorCode::TargetChanged:
        return "target_changed_before_write";
    case ErrorCode::CredentialEncoding:
        return "set_value_failed_CredentialEncoding";
    case ErrorCode::CredentialWrite:
        return "set_value_failed_UIAutomation";
    case ErrorCode::SubmitFailed:
        return "submit_failed";
    case ErrorCode::UnlockNotConfirmed:
        return "unlock_not_confirmed";
    case ErrorCode::StorageUnavailable:
        return "fatal_Storage";
    case ErrorCode::SettingsMissing:
        return "settings_missing";
    case ErrorCode::InvalidSettings:
        return "settings_invalid";
    case ErrorCode::SettingsIo:
        return "fatal_Settings";
    case ErrorCode::StartupRegistration:
        return "fatal_Startup";
    case ErrorCode::PlatformInitialization:
        return "fatal_Platform";
    case ErrorCode::PermissionRequired:
        return "permission_required";
    case ErrorCode::UnsupportedPlatform:
        return "unsupported_platform";
    case ErrorCode::Internal:
        return "fatal_Internal";
    }
    return "fatal_Internal";
}

std::string_view LastResultCode(const domain::UnlockOutcome outcome) noexcept
{
    switch (outcome)
    {
    case domain::UnlockOutcome::Unlocked:
        return "unlock_success";
    case domain::UnlockOutcome::AlreadyUnlocked:
        return "already_unlocked";
    case domain::UnlockOutcome::AlreadyRunning:
        return "already_running";
    }
    return "fatal_Internal";
}

std::string_view LastResultCode(const domain::UnlockObservation& observation) noexcept
{
    switch (observation.state)
    {
    case domain::CurrentState::NotRunning:
        return "probe_not_running";
    case domain::CurrentState::Locked:
        return observation.readiness ==
                       domain::LockTargetReadiness::TemporarilyUnavailable
                   ? "probe_locked_temporarily_unavailable"
                   : "probe_locked";
    case domain::CurrentState::Unlocked:
        return "probe_unlocked";
    case domain::CurrentState::Unsupported:
        return "probe_unsupported";
    case domain::CurrentState::Indeterminate:
        return observation.indeterminateReason == domain::IndeterminateReason::Ambiguous
                   ? "probe_indeterminate_ambiguous"
                   : "probe_indeterminate_unclassified";
    }
    return "probe_indeterminate_unclassified";
}

} // namespace opa::application
