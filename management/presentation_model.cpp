#include "management/presentation_model.h"

#include <utility>

namespace opa::management
{
namespace
{

[[nodiscard]] std::optional<domain::CurrentState> CurrentStateFrom(
    const ManagementPresentationState& state) noexcept
{
    if (state.probeRunning && !state.lastObservation)
    {
        return std::nullopt;
    }
    if (state.currentStateFailed)
    {
        return std::nullopt;
    }
    if (!state.lastObservation)
    {
        return std::nullopt;
    }
    return state.lastObservation->state;
}

[[nodiscard]] bool StartupInspectionFailed(
    const ManagementPresentationState& state) noexcept
{
    return state.startupInspected && !state.startupAvailable;
}

} // namespace

std::string_view TextKey(const ManagementDestination destination) noexcept
{
    switch (destination)
    {
    case ManagementDestination::Overview:
        return "destination.overview";
    case ManagementDestination::AutomaticUnlock:
        return "destination.automatic_unlock";
    case ManagementDestination::ResidentMode:
        return "destination.resident_mode";
    case ManagementDestination::Diagnostics:
        return "destination.diagnostics";
    }
    return "destination.overview";
}

std::string_view TextKey(const OverviewCondition condition) noexcept
{
    switch (condition)
    {
    case OverviewCondition::SettingsUnavailable:
        return "overview.settings_unavailable";
    case OverviewCondition::CredentialMissing:
        return "overview.credential_missing";
    case OverviewCondition::FirstAuthorizationRequired:
        return "overview.first_authorization_required";
    case OverviewCondition::PermissionRecoveryRequired:
        return "overview.permission_recovery_required";
    case OverviewCondition::StartupDrift:
        return "overview.startup_drift";
    case OverviewCondition::StartupInspectionFailed:
        return "overview.startup_inspection_failed";
    case OverviewCondition::UnlockRunning:
        return "overview.unlock_running";
    case OverviewCondition::UnlockCancelling:
        return "overview.unlock_cancelling";
    case OverviewCondition::UnsupportedTarget:
        return "overview.unsupported_target";
    case OverviewCondition::IndeterminateTarget:
        return "overview.indeterminate_target";
    case OverviewCondition::NotRunningOrLocked:
        return "overview.not_running_or_locked";
    case OverviewCondition::Ready:
        return "overview.ready";
    }
    return "overview.ready";
}

std::string_view TextKey(const PresentationAction action) noexcept
{
    switch (action)
    {
    case PresentationAction::None:
        return "action.none";
    case PresentationAction::InspectDamagedSettings:
        return "action.inspect_damaged_settings";
    case PresentationAction::FocusPassword:
        return "action.focus_password";
    case PresentationAction::RequestFirstAuthorization:
        return "action.request_first_authorization";
    case PresentationAction::RecoverPermission:
        return "action.recover_permission";
    case PresentationAction::RepairStartup:
        return "action.repair_startup";
    case PresentationAction::InspectStartup:
        return "action.inspect_startup";
    case PresentationAction::CancelUnlock:
        return "action.cancel_unlock";
    case PresentationAction::InspectTarget:
        return "action.inspect_target";
    case PresentationAction::ManualUnlockTest:
        return "action.manual_unlock_test";
    case PresentationAction::SaveAndApply:
        return "action.save_and_apply";
    }
    return "action.none";
}

const ManagementPresentationState& ManagementPresentationModel::state() const noexcept
{
    return state_;
}

ManagementPresentation ManagementPresentationModel::presentation() const noexcept
{
    return presentation(960);
}

ManagementPresentation ManagementPresentationModel::presentation(
    const int logicalWindowWidth) const noexcept
{
    ManagementPresentation result;
    result.destination = destination_;
    result.draftPhase = state_.draftPhase;
    result.focusPasswordRequested = focusPasswordRequested_;
    result.currentState = CurrentStateFrom(state_);
    result.currentStateFailed = state_.currentStateFailed;
    result.startupDrift =
        state_.startupInspected && state_.startupAvailable && !state_.startup.matches;
    result.sidebar = domain::ResolveSidebarPresentation(
        state_.currentSidebarPresentation, logicalWindowWidth);

    if (!state_.settingsUsable)
    {
        result.overview = OverviewCondition::SettingsUnavailable;
        result.contextualAction = PresentationAction::InspectDamagedSettings;
    }
    else if (!state_.settingsExist || state_.savedSettings.password.empty())
    {
        result.overview = OverviewCondition::CredentialMissing;
        result.contextualAction = PresentationAction::FocusPassword;
    }
    else if (state_.accessibility == AccessibilityReadiness::FirstAuthorizationRequired)
    {
        result.overview = OverviewCondition::FirstAuthorizationRequired;
        result.contextualAction = PresentationAction::RequestFirstAuthorization;
    }
    else if (state_.accessibility == AccessibilityReadiness::RecoveryRequired)
    {
        result.overview = OverviewCondition::PermissionRecoveryRequired;
        result.contextualAction = PresentationAction::RecoverPermission;
    }
    else if (result.startupDrift)
    {
        result.overview = OverviewCondition::StartupDrift;
        result.contextualAction = PresentationAction::RepairStartup;
    }
    else if (StartupInspectionFailed(state_))
    {
        result.overview = OverviewCondition::StartupInspectionFailed;
        result.contextualAction = PresentationAction::InspectStartup;
    }
    else if (state_.unlockCancelling)
    {
        result.overview = OverviewCondition::UnlockCancelling;
        result.contextualAction = PresentationAction::None;
    }
    else if (state_.unlockRunning)
    {
        result.overview = OverviewCondition::UnlockRunning;
        result.contextualAction = PresentationAction::CancelUnlock;
    }
    else if (result.currentState == domain::CurrentState::Unsupported)
    {
        result.overview = OverviewCondition::UnsupportedTarget;
        result.contextualAction = PresentationAction::InspectTarget;
    }
    else if (result.currentState == domain::CurrentState::Indeterminate ||
             result.currentStateFailed)
    {
        result.overview = OverviewCondition::IndeterminateTarget;
        result.contextualAction = PresentationAction::None;
    }
    else if (result.currentState == domain::CurrentState::NotRunning ||
             result.currentState == domain::CurrentState::Locked ||
             !result.currentState)
    {
        result.overview = OverviewCondition::NotRunningOrLocked;
        result.contextualAction = PresentationAction::ManualUnlockTest;
    }
    else
    {
        result.overview = OverviewCondition::Ready;
        result.contextualAction = PresentationAction::ManualUnlockTest;
    }

    result.contextualActionEnabled =
        result.contextualAction != PresentationAction::None && !state_.dirty &&
        !state_.unlockCancelling;
    result.primaryAction =
        state_.dirty ? PresentationAction::SaveAndApply : result.contextualAction;

    FirstConfigurationState& first = result.firstConfiguration;
    first.passwordReady =
        state_.settingsExist && !state_.savedSettings.password.empty();
    first.permissionReady =
        state_.accessibility == AccessibilityReadiness::NotApplicable ||
        state_.accessibility == AccessibilityReadiness::Granted;
    first.loginBehaviorChosen =
        state_.draftSettings.loginUnlock || state_.draftSettings.residentStartup;
    first.settingsApplied = !state_.dirty && state_.startupInspected &&
                            state_.startupAvailable && state_.startup.matches;
    first.manualTestAvailable = first.passwordReady && first.permissionReady &&
                                !state_.dirty && !state_.unlockRunning;
    first.active =
        !first.passwordReady || !first.permissionReady || !first.settingsApplied;
    return result;
}

void ManagementPresentationModel::enter(const ManagementEntryIntent intent) noexcept
{
    switch (intent)
    {
    case ManagementEntryIntent::SetupCommand:
        destination_ = ManagementDestination::AutomaticUnlock;
        focusPasswordRequested_ = true;
        return;
    case ManagementEntryIntent::ResidentReopen:
        return;
    case ManagementEntryIntent::ManualOpen:
    case ManagementEntryIntent::GuiCommand:
        destination_ = ManagementDestination::Overview;
        focusPasswordRequested_ = false;
        return;
    }
}

void ManagementPresentationModel::selectDestination(
    const ManagementDestination destination) noexcept
{
    destination_ = destination;
}

bool ManagementPresentationModel::consumeFocusPasswordRequest() noexcept
{
    const bool requested = focusPasswordRequested_;
    focusPasswordRequested_ = false;
    return requested;
}

void ManagementPresentationModel::loadSettings(
    const application::StoredSettings& stored)
{
    state_.savedSettings = stored.value;
    state_.draftSettings = stored.value;
    state_.currentWindowPlacement = stored.value.window;
    state_.currentSidebarPresentation = stored.value.sidebarPresentation;
    state_.settingsExist = stored.exists;
    state_.settingsUsable = true;
    state_.dirty = false;
    state_.draftValid = true;
    state_.draftPhase = DraftPhase::Clean;
    state_.lastError.reset();
}

void ManagementPresentationModel::failSettings(application::Error error)
{
    state_.savedSettings = domain::AppSettings{};
    state_.draftSettings = domain::AppSettings{};
    state_.currentWindowPlacement = domain::WindowPlacement{};
    state_.currentSidebarPresentation = domain::SidebarPresentationPreference{};
    state_.settingsExist = true;
    state_.settingsUsable = false;
    state_.dirty = false;
    state_.draftValid = false;
    state_.draftPhase = DraftPhase::Clean;
    state_.lastError = std::move(error);
}

void ManagementPresentationModel::updateDraft(domain::AppSettings settings)
{
    settings.window = state_.draftSettings.window;
    settings.sidebarPresentation = state_.draftSettings.sidebarPresentation;
    state_.draftSettings = std::move(settings);
    domain::AppSettings functionalSettings = state_.draftSettings;
    functionalSettings.window = domain::WindowPlacement{};
    functionalSettings.sidebarPresentation = domain::SidebarPresentationPreference{};
    state_.draftValid = domain::ValidateSettings(functionalSettings).has_value();
    state_.dirty =
        !domain::FunctionalSettingsEqual(state_.draftSettings, state_.savedSettings);
    state_.draftPhase =
        state_.dirty ? (state_.draftValid ? DraftPhase::Dirty : DraftPhase::Invalid)
                     : DraftPhase::Clean;
}

void ManagementPresentationModel::updatePresentationSettings(
    domain::WindowPlacement window,
    domain::SidebarPresentationPreference sidebar) noexcept
{
    state_.currentWindowPlacement = std::move(window);
    state_.currentSidebarPresentation =
        domain::NormalizeSidebarPresentationPreference(std::move(sidebar));
}

void ManagementPresentationModel::markDraftInvalid() noexcept
{
    state_.dirty = true;
    state_.draftValid = false;
    state_.draftPhase = DraftPhase::Invalid;
}

void ManagementPresentationModel::settingsSaved(domain::AppSettings settings,
                                                application::StartupState startup)
{
    const bool announceSaved = state_.dirty || state_.draftPhase == DraftPhase::Saving;
    state_.savedSettings = std::move(settings);
    state_.draftSettings = state_.savedSettings;
    state_.currentWindowPlacement = state_.savedSettings.window;
    state_.currentSidebarPresentation = state_.savedSettings.sidebarPresentation;
    state_.settingsExist = true;
    state_.settingsUsable = true;
    state_.dirty = false;
    state_.draftValid = true;
    state_.draftPhase = announceSaved ? DraftPhase::Saved : DraftPhase::Clean;
    state_.startup = std::move(startup);
    state_.startupInspected = true;
    state_.startupAvailable = true;
    state_.lastError.reset();
}

void ManagementPresentationModel::presentationSettingsSaved(
    domain::WindowPlacement window,
    domain::SidebarPresentationPreference sidebar) noexcept
{
    sidebar = domain::NormalizeSidebarPresentationPreference(std::move(sidebar));
    state_.savedSettings.window = window;
    state_.savedSettings.sidebarPresentation = sidebar;
    state_.draftSettings.window = std::move(window);
    state_.draftSettings.sidebarPresentation = std::move(sidebar);
    state_.currentWindowPlacement = state_.savedSettings.window;
    state_.currentSidebarPresentation = state_.savedSettings.sidebarPresentation;
    state_.settingsExist = true;
}

void ManagementPresentationModel::closePreferenceSaved(
    const domain::ClosePreference preference) noexcept
{
    domain::AppSettings draft = state_.draftSettings;
    state_.savedSettings.closePreference = preference;
    updateDraft(std::move(draft));
}

void ManagementPresentationModel::beginSaving() noexcept
{
    state_.draftPhase = DraftPhase::Saving;
}

void ManagementPresentationModel::acknowledgeSaved() noexcept
{
    if (!state_.dirty && state_.draftPhase == DraftPhase::Saved)
    {
        state_.draftPhase = DraftPhase::Clean;
    }
}

void ManagementPresentationModel::startupUpdated(application::StartupState startup)
{
    state_.startup = std::move(startup);
    state_.startupInspected = true;
    state_.startupAvailable = true;
}

void ManagementPresentationModel::startupFailed(application::Error error)
{
    state_.startupInspected = true;
    state_.startupAvailable = false;
    state_.lastError = std::move(error);
}

void ManagementPresentationModel::accessibilityUpdated(
    const AccessibilityReadiness readiness) noexcept
{
    state_.accessibility = readiness;
}

void ManagementPresentationModel::lastResultUpdated(std::string value)
{
    state_.lastResult = std::move(value);
    state_.lastResultError.reset();
}

void ManagementPresentationModel::lastResultFailed(application::Error error)
{
    state_.lastResultError = std::move(error);
}

OperationGeneration ManagementPresentationModel::beginProbe() noexcept
{
    state_.probeRunning = true;
    state_.currentStateFailed = false;
    state_.lastError.reset();
    return ++probeGeneration_;
}

bool ManagementPresentationModel::completeProbe(
    const OperationGeneration generation,
    std::expected<domain::UnlockObservation, application::Error> result)
{
    if (generation != probeGeneration_)
    {
        return false;
    }
    state_.probeRunning = false;
    if (result)
    {
        state_.lastObservation = std::move(*result);
        state_.currentStateFailed = false;
        state_.lastError.reset();
    }
    else
    {
        state_.currentStateFailed = true;
        state_.lastError = std::move(result.error());
    }
    return true;
}

OperationGeneration ManagementPresentationModel::beginUnlock() noexcept
{
    state_.unlockRunning = true;
    state_.unlockCancelling = false;
    state_.lastError.reset();
    return ++unlockGeneration_;
}

void ManagementPresentationModel::requestUnlockCancellation() noexcept
{
    if (state_.unlockRunning)
    {
        state_.unlockCancelling = true;
    }
}

bool ManagementPresentationModel::completeUnlock(
    const OperationGeneration generation,
    std::expected<domain::UnlockOutcome, application::Error> result)
{
    if (generation != unlockGeneration_)
    {
        return false;
    }
    state_.unlockRunning = false;
    state_.unlockCancelling = false;
    if (result)
    {
        state_.lastUnlockOutcome = *result;
        state_.lastError.reset();
    }
    else
    {
        state_.lastError = std::move(result.error());
    }
    return true;
}

void ManagementPresentationModel::cancelAll() noexcept
{
    ++probeGeneration_;
    ++unlockGeneration_;
    state_.probeRunning = false;
    state_.unlockRunning = false;
    state_.unlockCancelling = false;
}

} // namespace opa::management
