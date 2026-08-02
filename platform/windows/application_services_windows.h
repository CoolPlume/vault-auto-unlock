#pragma once

#include "application/results/last_result_store.h"
#include "application/settings/settings_store.h"
#include "application/startup/startup_registration.h"
#include "application/capabilities.h"

#include <filesystem>

namespace opa::windows {

class WindowsLastResultStore final
    : public opa::application::LastResultStore {
public:
    WindowsLastResultStore();
    explicit WindowsLastResultStore(std::filesystem::path path);

    [[nodiscard]] std::expected<std::string, opa::application::Error>
    read() override;

    [[nodiscard]] std::expected<void, opa::application::Error> record(
        std::string_view value) override;

private:
    std::filesystem::path path_;
};

class WindowsSettingsStore final : public opa::application::SettingsStore {
public:
    [[nodiscard]] std::expected<opa::application::StoredSettings, opa::application::Error>
    load() override;

    [[nodiscard]] std::expected<void, opa::application::Error> save(
        const opa::domain::AppSettings& settings) override;
};

class WindowsStartupRegistration final
    : public opa::application::StartupRegistration {
public:
    [[nodiscard]] std::expected<opa::application::StartupState, opa::application::Error>
    inspect(bool desired) override;

    [[nodiscard]] std::expected<opa::application::StartupState, opa::application::Error>
    apply(bool desired) override;

    void openSystemSettings() override;
};

class WindowsOperationGate final : public opa::application::OperationGate {
public:
    [[nodiscard]] std::expected<opa::application::LeaseAttempt, opa::application::Error>
    tryAcquire() override;
};

}  // namespace opa::windows
