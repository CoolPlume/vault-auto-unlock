#pragma once

#include "application/capabilities.h"
#include "application/results/last_result_store.h"
#include "application/settings/settings_store.h"
#include "application/startup/startup_registration.h"
#include "application/unlock_service.h"
#include "domain/settings.h"

#include <expected>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>

namespace opa::application
{

struct ApplicationSnapshot
{
    domain::AppSettings settings;
    bool settingsExist = false;
    StartupState startup;
    std::optional<Error> startupError;
};

struct SaveAndApplyResult
{
    domain::AppSettings settings;
    StartupState startup;
    std::optional<Error> startupError;
};

class ApplicationCore final
{
  public:
    ApplicationCore(SettingsStore& settingsStore,
                    StartupRegistration& startupRegistration,
                    LastResultStore* lastResultStore = nullptr) noexcept;

    ApplicationCore(SettingsStore& settingsStore,
                    StartupRegistration& startupRegistration,
                    UnlockObserver& unlockObserver,
                    LastResultStore* lastResultStore = nullptr) noexcept;

    ApplicationCore(SettingsStore& settingsStore,
                    StartupRegistration& startupRegistration,
                    UnlockObserver& unlockObserver,
                    UnlockAttemptRunner& unlockAttemptRunner,
                    LastResultStore* lastResultStore = nullptr) noexcept;

    ApplicationCore(SettingsStore& settingsStore,
                    StartupRegistration& startupRegistration,
                    UnlockPlatform& unlockPlatform, OperationGate& operationGate,
                    MonotonicClock& clock,
                    LastResultStore* lastResultStore = nullptr) noexcept;

    [[nodiscard]] std::expected<ApplicationSnapshot, Error> loadSnapshot();

    [[nodiscard]] std::expected<SaveAndApplyResult, Error> saveAndApply(
        const domain::AppSettings& settings);

    [[nodiscard]] std::expected<domain::AppSettings, Error> saveSettings(
        const domain::AppSettings& settings);

    [[nodiscard]] std::expected<StartupState, Error> repairStartup();

    [[nodiscard]] std::expected<domain::UnlockObservation, Error> probe(
        std::stop_token stopToken = {});

    [[nodiscard]] std::expected<domain::UnlockOutcome, Error> unlock(
        std::optional<std::chrono::seconds> timeoutOverride = std::nullopt,
        std::stop_token stopToken = {});

    [[nodiscard]] std::expected<void, Error> recordLastResult(std::string_view value);
    [[nodiscard]] std::expected<std::string, Error> readLastResult();

  private:
    SettingsStore& settingsStore_;
    StartupRegistration& startupRegistration_;
    UnlockObserver* unlockObserver_ = nullptr;
    UnlockAttemptRunner* unlockAttemptRunner_ = nullptr;
    LastResultStore* lastResultStore_ = nullptr;
    std::optional<UnlockService> unlockService_;
};

} // namespace opa::application
