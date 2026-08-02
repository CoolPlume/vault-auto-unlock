#pragma once

#include "application/error.h"
#include "application/settings/settings_store.h"
#include "application/startup/startup_registration.h"
#include "domain/settings.h"
#include "domain/unlock_state.h"

#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>

namespace opa::management
{

using OperationGeneration = std::uint64_t;

enum class ManagementDestination
{
    Overview,
    AutomaticUnlock,
    ResidentMode,
    Diagnostics,
};

enum class ManagementEntryIntent
{
    ManualOpen,
    GuiCommand,
    SetupCommand,
    ResidentReopen,
};

enum class DraftPhase
{
    Clean,
    Dirty,
    Invalid,
    Saving,
    Saved,
};

enum class AccessibilityReadiness
{
    NotApplicable,
    FirstAuthorizationRequired,
    RecoveryRequired,
    Granted,
};

enum class OverviewCondition
{
    SettingsUnavailable,
    CredentialMissing,
    FirstAuthorizationRequired,
    PermissionRecoveryRequired,
    StartupDrift,
    StartupInspectionFailed,
    UnlockRunning,
    UnlockCancelling,
    UnsupportedTarget,
    IndeterminateTarget,
    NotRunningOrLocked,
    Ready,
};

enum class PresentationAction
{
    None,
    InspectDamagedSettings,
    FocusPassword,
    RequestFirstAuthorization,
    RecoverPermission,
    RepairStartup,
    InspectStartup,
    CancelUnlock,
    InspectTarget,
    ManualUnlockTest,
    SaveAndApply,
};

struct FirstConfigurationState
{
    bool active = false;
    bool passwordReady = false;
    bool permissionReady = true;
    bool loginBehaviorChosen = false;
    bool settingsApplied = false;
    bool manualTestAvailable = false;
};

struct ManagementPresentation
{
    ManagementDestination destination = ManagementDestination::Overview;
    DraftPhase draftPhase = DraftPhase::Clean;
    std::optional<domain::CurrentState> currentState;
    bool currentStateFailed = false;
    OverviewCondition overview = OverviewCondition::CredentialMissing;
    PresentationAction contextualAction = PresentationAction::FocusPassword;
    PresentationAction primaryAction = PresentationAction::FocusPassword;
    bool contextualActionEnabled = true;
    bool focusPasswordRequested = false;
    bool startupDrift = false;
    FirstConfigurationState firstConfiguration;
    domain::SidebarPresentationState sidebar;
};

[[nodiscard]] std::string_view TextKey(ManagementDestination destination) noexcept;
[[nodiscard]] std::string_view TextKey(OverviewCondition condition) noexcept;
[[nodiscard]] std::string_view TextKey(PresentationAction action) noexcept;

struct ManagementPresentationState
{
    domain::AppSettings savedSettings;
    domain::AppSettings draftSettings;
    domain::WindowPlacement currentWindowPlacement;
    domain::SidebarPresentationPreference currentSidebarPresentation;
    bool settingsExist = false;
    bool settingsUsable = true;
    bool dirty = false;
    bool draftValid = true;
    DraftPhase draftPhase = DraftPhase::Clean;

    application::StartupState startup;
    bool startupInspected = false;
    bool startupAvailable = true;
    AccessibilityReadiness accessibility = AccessibilityReadiness::NotApplicable;
    std::optional<domain::UnlockObservation> lastObservation;
    std::optional<domain::UnlockOutcome> lastUnlockOutcome;
    std::optional<application::Error> lastError;
    std::string lastResult;
    std::optional<application::Error> lastResultError;

    bool probeRunning = false;
    bool currentStateFailed = false;
    bool unlockRunning = false;
    bool unlockCancelling = false;
};

class ManagementPresentationModel final
{
  public:
    [[nodiscard]] const ManagementPresentationState& state() const noexcept;
    [[nodiscard]] ManagementPresentation presentation() const noexcept;
    [[nodiscard]] ManagementPresentation presentation(
        int logicalWindowWidth) const noexcept;

    void enter(ManagementEntryIntent intent) noexcept;
    void selectDestination(ManagementDestination destination) noexcept;
    [[nodiscard]] bool consumeFocusPasswordRequest() noexcept;

    void loadSettings(const application::StoredSettings& stored);
    void failSettings(application::Error error);
    void updateDraft(domain::AppSettings settings);
    void updatePresentationSettings(
        domain::WindowPlacement window,
        domain::SidebarPresentationPreference sidebar) noexcept;
    void markDraftInvalid() noexcept;
    void settingsSaved(domain::AppSettings settings, application::StartupState startup);
    void presentationSettingsSaved(
        domain::WindowPlacement window,
        domain::SidebarPresentationPreference sidebar) noexcept;
    void closePreferenceSaved(domain::ClosePreference preference) noexcept;
    void beginSaving() noexcept;
    void acknowledgeSaved() noexcept;
    void startupUpdated(application::StartupState startup);
    void startupFailed(application::Error error);
    void accessibilityUpdated(AccessibilityReadiness readiness) noexcept;
    void lastResultUpdated(std::string value);
    void lastResultFailed(application::Error error);

    [[nodiscard]] OperationGeneration beginProbe() noexcept;
    [[nodiscard]] bool completeProbe(
        OperationGeneration generation,
        std::expected<domain::UnlockObservation, application::Error> result);

    [[nodiscard]] OperationGeneration beginUnlock() noexcept;
    void requestUnlockCancellation() noexcept;
    [[nodiscard]] bool completeUnlock(
        OperationGeneration generation,
        std::expected<domain::UnlockOutcome, application::Error> result);

    void cancelAll() noexcept;

  private:
    ManagementPresentationState state_;
    OperationGeneration probeGeneration_ = 0;
    OperationGeneration unlockGeneration_ = 0;
    ManagementDestination destination_ = ManagementDestination::Overview;
    bool focusPasswordRequested_ = false;
};

} // namespace opa::management
#include "application/settings/settings_store.h"
#include "application/startup/startup_registration.h"
