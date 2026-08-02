#pragma once

#include "application/settings/settings_store.h"
#include "domain/settings.h"

#include <cstddef>
#include <filesystem>
#include <expected>
#include <string>
#include <utility>

namespace opa::macos {

[[nodiscard]] std::filesystem::path ApplicationSupportDirectory();
[[nodiscard]] std::filesystem::path SettingsPath();
[[nodiscard]] std::filesystem::path StatusPath();
[[nodiscard]] std::filesystem::path
AccessibilityAuthorizationHistoryPath();
[[nodiscard]] std::filesystem::path LegacyApplicationSupportDirectory();
[[nodiscard]] std::filesystem::path LegacySettingsPath();
[[nodiscard]] std::filesystem::path SettingsMigrationMarkerPath();
[[nodiscard]] std::filesystem::path PlaintextRiskAcknowledgementPath();
[[nodiscard]] bool EnsureApplicationSupportDirectory();

struct MacSettingsLocations {
    std::filesystem::path supportDirectory;
    std::filesystem::path settingsFile;
    std::filesystem::path statusFile;
    std::filesystem::path legacySettingsFile;
    std::filesystem::path migrationMarkerFile;
    std::filesystem::path plaintextRiskAcknowledgementFile;
};

[[nodiscard]] MacSettingsLocations DefaultSettingsLocations();

struct MacKnownDataRemovalResult {
    std::size_t removedKnownFiles = 0;
    std::size_t retainedKnownFiles = 0;
    std::size_t unknownEntries = 0;
    bool supportDirectoryRemoved = false;
};

[[nodiscard]] std::expected<bool, application::Error>
PlaintextRiskAcknowledged(const std::filesystem::path& path);
[[nodiscard]] std::expected<void, application::Error>
RecordPlaintextRiskAcknowledgement(const std::filesystem::path& path);
[[nodiscard]] std::expected<MacKnownDataRemovalResult, application::Error>
RemoveKnownApplicationData(
    const std::filesystem::path& supportDirectory,
    bool retainData);

struct AccessibilityAuthorizationHistoryError {
    std::string diagnostic;
    int nativeCode = 0;

    [[nodiscard]] bool operator==(
        const AccessibilityAuthorizationHistoryError&) const noexcept =
        default;
};

class MacAccessibilityAuthorizationHistoryStore final {
public:
    using SyncFunction = int (*)(int);

    MacAccessibilityAuthorizationHistoryStore();
    explicit MacAccessibilityAuthorizationHistoryStore(
        std::filesystem::path path);
    MacAccessibilityAuthorizationHistoryStore(
        std::filesystem::path path,
        SyncFunction fileSync,
        SyncFunction parentSync);

    [[nodiscard]] std::expected<
        bool,
        AccessibilityAuthorizationHistoryError>
    observed() const;

    [[nodiscard]] std::expected<
        void,
        AccessibilityAuthorizationHistoryError>
    recordObserved();

    [[nodiscard]] const std::filesystem::path& path() const noexcept {
        return path_;
    }

private:
    std::filesystem::path path_;
    SyncFunction fileSync_;
    SyncFunction parentSync_;
};

class MacSettingsStore final : public opa::application::SettingsStore {
public:
    MacSettingsStore();
    explicit MacSettingsStore(MacSettingsLocations locations);

    [[nodiscard]] std::expected<opa::application::StoredSettings, application::Error>
    load() override;

    [[nodiscard]] std::expected<void, application::Error> save(
        const domain::AppSettings& settings) override;

    [[nodiscard]] const MacSettingsLocations& locations() const noexcept {
        return locations_;
    }

private:
    MacSettingsLocations locations_;
};

}  // namespace opa::macos
