#pragma once

#include "application/application_core.h"
#include "application/capabilities.h"
#include "application/error.h"
#include "domain/settings.h"
#include "domain/unlock_state.h"
#include "management/close_flow.h"
#include "management/management_operation_host.h"
#include "management/presentation_model.h"

#include <expected>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>

namespace opa::management
{

struct ManagementViewState
{
    ManagementPresentation presentation;
    DraftPhase draftPhase = DraftPhase::Clean;
    bool settingsExist = false;
    bool settingsUsable = true;
    bool savedCredentialPresent = false;
    bool draftCredentialPresent = false;
    bool dirty = false;
    bool draftValid = true;
    bool startupInspected = false;
    bool startupAvailable = true;
    bool startupDesired = false;
    bool startupPresent = false;
    bool startupMatches = false;
    bool probeRunning = false;
    bool unlockRunning = false;
    bool unlockCancelling = false;
    std::optional<application::ErrorCode> lastError;
};

class ManagementSession final
{
  public:
    ManagementSession(
        opa::application::SettingsStore& settingsStore,
        opa::application::StartupRegistration& startupRegistration,
        opa::application::LastResultStore* lastResultStore = nullptr) noexcept;

    ManagementSession(
        opa::application::SettingsStore& settingsStore,
        opa::application::StartupRegistration& startupRegistration,
        application::UnlockObserver& unlockObserver,
        opa::application::LastResultStore* lastResultStore = nullptr) noexcept;

    ManagementSession(
        opa::application::SettingsStore& settingsStore,
        opa::application::StartupRegistration& startupRegistration,
        application::UnlockPlatform& unlockPlatform,
        application::OperationGate& operationGate, application::MonotonicClock& clock,
        opa::application::LastResultStore* lastResultStore = nullptr) noexcept;

    ManagementSession(
        opa::application::SettingsStore& settingsStore,
        opa::application::StartupRegistration& startupRegistration,
        application::UnlockObserver& unlockObserver,
        application::UnlockAttemptRunner& unlockAttemptRunner,
        ManagementOperationHost& operationHost,
        opa::application::LastResultStore* lastResultStore = nullptr) noexcept;

    ManagementSession(
        opa::application::SettingsStore& settingsStore,
        opa::application::StartupRegistration& startupRegistration,
        application::UnlockPlatform& unlockPlatform,
        application::OperationGate& operationGate, application::MonotonicClock& clock,
        ManagementOperationHost& operationHost,
        opa::application::LastResultStore* lastResultStore = nullptr) noexcept;

    ~ManagementSession();

    [[nodiscard]] const ManagementPresentationState& state() const noexcept;
    [[nodiscard]] ManagementViewState viewState() const noexcept;
    [[nodiscard]] ManagementPresentation presentation() const noexcept;
    [[nodiscard]] ManagementPresentation presentation(
        int logicalWindowWidth) const noexcept;

    [[nodiscard]] std::expected<application::ApplicationSnapshot, application::Error>
    load();
    [[nodiscard]] std::expected<opa::application::StartupState, application::Error>
    refreshStartup();
    [[nodiscard]] std::expected<std::string, application::Error> loadLastResult();
    [[nodiscard]] std::expected<void, application::Error> recordLastResult(
        std::string_view value);

    void enter(ManagementEntryIntent intent) noexcept;
    void selectDestination(ManagementDestination destination) noexcept;
    [[nodiscard]] bool consumeFocusPasswordRequest() noexcept;

    void loadSettings(const opa::application::StoredSettings& stored);
    void failSettings(application::Error error);
    void updateDraft(domain::AppSettings settings);
    void updatePresentationSettings(
        domain::WindowPlacement window,
        domain::SidebarPresentationPreference sidebar) noexcept;
    void markDraftInvalid() noexcept;
    void beginSaving() noexcept;
    void acknowledgeSaved() noexcept;

    [[nodiscard]] std::expected<application::SaveAndApplyResult, application::Error>
    saveAndApply(const domain::AppSettings& settings);
    [[nodiscard]] std::expected<application::SaveAndApplyResult, application::Error>
    resetSettings();
    [[nodiscard]] std::expected<domain::AppSettings, application::Error> saveSettings(
        const domain::AppSettings& settings);
    [[nodiscard]] std::expected<void, application::Error> savePresentationSettings(
        domain::WindowPlacement window, domain::SidebarPresentationPreference sidebar);
    [[nodiscard]] std::expected<opa::application::StartupState, application::Error>
    repairStartup();
    void openStartupSystemSettings();

    void accessibilityUpdated(AccessibilityReadiness readiness) noexcept;

    void setEffectSink(ManagementEffectSink sink);
    [[nodiscard]] bool startProbe();
    [[nodiscard]] bool startUnlock(ManagementUnlockRequest request);
    void cancelUnlock() noexcept;
    void beginShutdown(ManagementOperationHost::ShutdownCompletion completion) noexcept;
    void shutdownOperations() noexcept;

    [[nodiscard]] CloseDecision decideClose(
        bool directQuit, std::optional<domain::ClosePreference> selected,
        bool rememberSelection);
    void discardDraft() noexcept;

    [[nodiscard]] OperationGeneration beginProbe() noexcept;
    [[nodiscard]] std::expected<domain::UnlockObservation, application::Error> probe(
        std::stop_token stopToken = {});
    [[nodiscard]] bool completeProbe(
        OperationGeneration generation,
        std::expected<domain::UnlockObservation, application::Error> result);

    [[nodiscard]] OperationGeneration beginUnlock() noexcept;
    void requestUnlockCancellation() noexcept;
    [[nodiscard]] std::expected<domain::UnlockOutcome, application::Error> unlock(
        std::optional<std::chrono::seconds> timeoutOverride = std::nullopt,
        std::stop_token stopToken = {});
    [[nodiscard]] bool completeUnlock(
        OperationGeneration generation,
        std::expected<domain::UnlockOutcome, application::Error> result);
    void cancelAll() noexcept;

  private:
    void emit(ManagementEffect effect);

    opa::application::StartupRegistration& startupRegistration_;
    application::ApplicationCore application_;
    ManagementPresentationModel presentation_;
    ManagementOperationHost* operationHost_ = nullptr;
    ManagementEffectSink effectSink_;
    std::shared_ptr<void> lifetime_ = std::make_shared<int>(0);
    bool shutdownStarted_ = false;
};

} // namespace opa::management
