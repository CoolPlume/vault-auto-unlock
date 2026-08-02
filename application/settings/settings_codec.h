#pragma once

#include "domain/settings.h"

#include <expected>
#include <string_view>

namespace opa::application
{

inline constexpr std::size_t kMaximumSettingsBytes = 128 * 1024;
inline constexpr int kCurrentSettingsFormatVersion = 1;

// Returns 0 for legacy documents with no explicit format version. A version
// greater than kCurrentSettingsFormatVersion must be treated as read-only.
[[nodiscard]] std::expected<int, domain::SettingsError> SettingsFormatVersion(
    std::string_view text);

[[nodiscard]] std::expected<domain::AppSettings, domain::SettingsError> ParseSettings(
    std::string_view text);

[[nodiscard]] std::expected<std::string, domain::SettingsError> SerializeSettings(
    const domain::AppSettings& settings);

} // namespace opa::application
