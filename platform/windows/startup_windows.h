#pragma once

#include <filesystem>
#include <string>

#include "platform/windows/settings_windows.h"

namespace opa::windows {

struct StartupInspection {
    bool desired = false;
    bool present = false;
    bool matches = false;
    std::wstring actualCommand;
    std::wstring error;
};

[[nodiscard]] std::wstring StartupCommandForExecutable(
    const std::filesystem::path& executable);
[[nodiscard]] std::wstring ExpectedStartupCommand();
[[nodiscard]] StartupInspection InspectStartupRegistration(
    const AppSettings& settings);
[[nodiscard]] bool ApplyStartupRegistration(
    const AppSettings& settings,
    std::wstring& error);

}  // namespace opa::windows

