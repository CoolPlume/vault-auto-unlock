#include "application/application_core.h"

#include <algorithm>
#include <utility>

namespace opa::application
{
namespace
{

[[nodiscard]] bool WantsStartup(const domain::AppSettings& settings) noexcept
{
    return (settings.loginUnlock && settings.plaintextRiskAcknowledged) ||
           settings.residentStartup;
}

void WipeString(std::string& value) noexcept
{
    volatile char* data = value.empty() ? nullptr : value.data();
    for (std::size_t index = 0; index < value.size(); ++index)
    {
        data[index] = '\0';
    }
    value.clear();
}

[[nodiscard]] Error InvalidSettingsError(const domain::SettingsError& settingsError)
{
    return Error{ErrorCode::InvalidSettings,
                 "settings_error_" +
                     std::to_string(static_cast<int>(settingsError.code)),
                 static_cast<int>(settingsError.line)};
}

} // namespace

ApplicationCore::ApplicationCore(SettingsStore& settingsStore,
                                 StartupRegistration& startupRegistration,
                                 LastResultStore* lastResultStore) noexcept
    : settingsStore_(settingsStore), startupRegistration_(startupRegistration),
      lastResultStore_(lastResultStore)
{
}

ApplicationCore::ApplicationCore(SettingsStore& settingsStore,
                                 StartupRegistration& startupRegistration,
                                 UnlockObserver& unlockObserver,
                                 LastResultStore* lastResultStore) noexcept
    : settingsStore_(settingsStore), startupRegistration_(startupRegistration),
      unlockObserver_(&unlockObserver), lastResultStore_(lastResultStore)
{
}

ApplicationCore::ApplicationCore(SettingsStore& settingsStore,
                                 StartupRegistration& startupRegistration,
                                 UnlockObserver& unlockObserver,
                                 UnlockAttemptRunner& unlockAttemptRunner,
                                 LastResultStore* lastResultStore) noexcept
    : settingsStore_(settingsStore), startupRegistration_(startupRegistration),
      unlockObserver_(&unlockObserver), unlockAttemptRunner_(&unlockAttemptRunner),
      lastResultStore_(lastResultStore)
{
}

ApplicationCore::ApplicationCore(SettingsStore& settingsStore,
                                 StartupRegistration& startupRegistration,
                                 UnlockPlatform& unlockPlatform,
                                 OperationGate& operationGate, MonotonicClock& clock,
                                 LastResultStore* lastResultStore) noexcept
    : settingsStore_(settingsStore), startupRegistration_(startupRegistration),
      unlockObserver_(&unlockPlatform), lastResultStore_(lastResultStore),
      unlockService_(std::in_place, unlockPlatform, operationGate, clock)
{
}

std::expected<ApplicationSnapshot, Error> ApplicationCore::loadSnapshot()
{
    auto loaded = settingsStore_.load();
    if (!loaded)
    {
        return std::unexpected(std::move(loaded.error()));
    }

    ApplicationSnapshot snapshot;
    snapshot.settings = std::move(loaded->value);
    snapshot.settingsExist = loaded->exists;
    const bool desired = WantsStartup(snapshot.settings);
    auto startup = startupRegistration_.inspect(desired);
    if (!startup)
    {
        snapshot.startup.desired = desired;
        snapshot.startup.diagnostic = startup.error().diagnostic;
        snapshot.startupError = std::move(startup.error());
        return snapshot;
    }
    snapshot.startup = std::move(*startup);
    return snapshot;
}

std::expected<SaveAndApplyResult, Error> ApplicationCore::saveAndApply(
    const domain::AppSettings& settings)
{
    auto savedSettings = saveSettings(settings);
    if (!savedSettings)
    {
        return std::unexpected(std::move(savedSettings.error()));
    }

    SaveAndApplyResult result;
    result.settings = std::move(*savedSettings);
    const bool desired = WantsStartup(settings);
    auto applied = startupRegistration_.apply(desired);
    if (applied)
    {
        result.startup = std::move(*applied);
        return result;
    }

    result.startupError = std::move(applied.error());
    auto inspected = startupRegistration_.inspect(desired);
    if (inspected)
    {
        result.startup = std::move(*inspected);
    }
    else
    {
        result.startup.desired = desired;
        result.startup.diagnostic = inspected.error().diagnostic;
    }
    return result;
}

std::expected<domain::AppSettings, Error> ApplicationCore::saveSettings(
    const domain::AppSettings& settings)
{
    if ((!settings.password.empty() || settings.loginUnlock) &&
        !settings.plaintextRiskAcknowledged)
    {
        return std::unexpected(
            Error{ErrorCode::CredentialRiskAcknowledgementRequired,
                  "plaintext_risk_acknowledgement_required", 0});
    }
    if (auto validation = domain::ValidateSettings(settings); !validation)
    {
        return std::unexpected(InvalidSettingsError(validation.error()));
    }
    if (auto saved = settingsStore_.save(settings); !saved)
    {
        return std::unexpected(std::move(saved.error()));
    }
    return settings;
}

std::expected<StartupState, Error> ApplicationCore::repairStartup()
{
    auto loaded = settingsStore_.load();
    if (!loaded)
    {
        return std::unexpected(std::move(loaded.error()));
    }
    if (!loaded->exists)
    {
        return std::unexpected(Error{ErrorCode::SettingsMissing, {}, 0});
    }
    return startupRegistration_.apply(WantsStartup(loaded->value));
}

std::expected<domain::UnlockObservation, Error> ApplicationCore::probe(
    const std::stop_token stopToken)
{
    if (unlockObserver_ == nullptr)
    {
        return std::unexpected(Error{ErrorCode::PlatformInitialization,
                                     "unlock_capability_not_configured"});
    }
    if (unlockService_)
    {
        return unlockService_->probe(stopToken);
    }
    return unlockObserver_->observe(stopToken);
}

std::expected<domain::UnlockOutcome, Error> ApplicationCore::unlock(
    const std::optional<std::chrono::seconds> timeoutOverride,
    const std::stop_token stopToken)
{
    if (!unlockService_ && unlockAttemptRunner_ == nullptr)
    {
        return std::unexpected(Error{ErrorCode::PlatformInitialization,
                                     "unlock_capability_not_configured"});
    }

    auto loaded = settingsStore_.load();
    if (!loaded)
    {
        return std::unexpected(std::move(loaded.error()));
    }
    if (!loaded->exists || loaded->value.password.empty())
    {
        WipeString(loaded->value.password);
        return std::unexpected(Error{ErrorCode::CredentialMissing, {}, 0});
    }
    if (!loaded->value.plaintextRiskAcknowledged)
    {
        WipeString(loaded->value.password);
        return std::unexpected(
            Error{ErrorCode::CredentialRiskAcknowledgementRequired,
                  "plaintext_risk_acknowledgement_required", 0});
    }

    UnlockPolicy policy;
    policy.timeout = timeoutOverride.value_or(
        std::chrono::seconds(std::clamp(loaded->value.unlockTimeoutSeconds, 10, 180)));
    std::expected<domain::UnlockOutcome, Error> outcome = std::unexpected(
        Error{ErrorCode::PlatformInitialization, "unlock_capability_not_configured"});
    if (unlockAttemptRunner_ != nullptr)
    {
        outcome = unlockAttemptRunner_->runUnlockAttempt(loaded->value.password,
                                                         policy.timeout, stopToken);
    }
    else if (unlockService_)
    {
        outcome = unlockService_->unlock(loaded->value.password, policy, stopToken);
    }
    WipeString(loaded->value.password);
    return outcome;
}

std::expected<void, Error> ApplicationCore::recordLastResult(
    const std::string_view value)
{
    if (lastResultStore_ == nullptr)
    {
        return std::unexpected(Error{ErrorCode::PlatformInitialization,
                                     "last_result_capability_not_configured"});
    }
    if (!IsValidLastResult(value))
    {
        return std::unexpected(Error{ErrorCode::Internal, "invalid_last_result"});
    }
    return lastResultStore_->record(value);
}

std::expected<std::string, Error> ApplicationCore::readLastResult()
{
    if (lastResultStore_ == nullptr)
    {
        return std::unexpected(Error{ErrorCode::PlatformInitialization,
                                     "last_result_capability_not_configured"});
    }
    auto result = lastResultStore_->read();
    if (!result)
    {
        return std::unexpected(std::move(result.error()));
    }
    if (!result->empty() && !IsValidLastResult(*result))
    {
        return std::unexpected(
            Error{ErrorCode::StorageUnavailable, "invalid_last_result"});
    }
    return result;
}

} // namespace opa::application
