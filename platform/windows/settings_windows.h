#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#include "domain/settings.h"

namespace opa::windows {

using ClosePreference = opa::domain::ClosePreference;
using WindowPlacementSettings = opa::domain::WindowPlacement;
using AppSettings = opa::domain::AppSettings;

enum class SettingsLoadStatus {
    Loaded,
    Missing,
    Invalid,
    IoError,
};

struct SettingsLoadResult {
    SettingsLoadStatus status = SettingsLoadStatus::IoError;
    AppSettings settings;
    std::wstring error;
};

[[nodiscard]] std::filesystem::path ExecutablePath();
[[nodiscard]] std::filesystem::path ExecutableDirectory();
[[nodiscard]] std::filesystem::path SettingsPath();
[[nodiscard]] std::filesystem::path StatusPath();
[[nodiscard]] std::filesystem::path PlaintextRiskAcknowledgementPath();

[[nodiscard]] SettingsLoadResult LoadSettings();
[[nodiscard]] SettingsLoadResult LoadSettingsFromPath(
    const std::filesystem::path& path);

[[nodiscard]] bool SaveSettings(
    const AppSettings& settings,
    std::wstring& error);
[[nodiscard]] bool SaveSettingsToPath(
    const std::filesystem::path& path,
    const AppSettings& settings,
    std::wstring& error);

// Legacy import is explicit and destination-safe: callers supply the selected
// settings.ini, no disk scan occurs, and an existing destination is never replaced.
[[nodiscard]] bool ImportLegacySettingsFromPath(
    const std::filesystem::path& source,
    std::wstring& error);
[[nodiscard]] bool ImportLegacySettingsToPath(
    const std::filesystem::path& source,
    const std::filesystem::path& destination,
    std::wstring& error);

[[nodiscard]] bool IsPlaintextRiskAcknowledged() noexcept;
[[nodiscard]] bool IsPlaintextRiskAcknowledgedAtPath(
    const std::filesystem::path& path) noexcept;
[[nodiscard]] bool RecordPlaintextRiskAcknowledgement(
    std::wstring& error) noexcept;
[[nodiscard]] bool RecordPlaintextRiskAcknowledgementAtPath(
    const std::filesystem::path& path,
    std::wstring& error) noexcept;

[[nodiscard]] bool ParseSettingsText(
    std::string_view text,
    AppSettings& settings,
    std::wstring& error);
[[nodiscard]] bool SerializeSettings(
    const AppSettings& settings,
    std::string& text,
    std::wstring& error);
[[nodiscard]] bool ValidateSettings(
    const AppSettings& settings,
    std::wstring& error);

[[nodiscard]] bool Utf8ToWide(
    std::string_view input,
    std::wstring& output);
[[nodiscard]] bool WideToUtf8(
    std::wstring_view input,
    std::string& output);

[[nodiscard]] const wchar_t* ClosePreferenceLabel(
    ClosePreference preference) noexcept;

}  // namespace opa::windows
