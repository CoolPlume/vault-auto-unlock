#pragma once

#include "application/launch/launch_plan.h"

#include <cstdint>

namespace opa::windows
{

inline constexpr std::uint32_t kValidatedWindowsMajorVersion = 10;
inline constexpr std::uint32_t kMinimumWindowsBuild = 19045;
inline constexpr std::uint32_t kValidatedWindowsBuild = 26200;

struct WindowsVersion
{
    std::uint32_t major = 0;
    std::uint32_t build = 0;
    bool available = false;
};

enum class WindowsSupportLevel
{
    Unsupported,
    Advisory,
    Validated,
};

enum class CompatibilityAdvisoryTarget
{
    Silent,
    StandardError,
    ManagementWindow,
};

[[nodiscard]] bool MeetsValidatedWindowsBaseline(
    const WindowsVersion& version) noexcept;
[[nodiscard]] bool MeetsMinimumWindowsVersion(
    const WindowsVersion& version) noexcept;
[[nodiscard]] WindowsSupportLevel EvaluateWindowsSupport(
    const WindowsVersion& version) noexcept;
[[nodiscard]] WindowsVersion CurrentWindowsVersion() noexcept;
[[nodiscard]] bool RequiresCompatibilityAdvisory() noexcept;
[[nodiscard]] CompatibilityAdvisoryTarget SelectCompatibilityAdvisoryTarget(
    bool advisoryRequired, const application::LaunchDecision& decision) noexcept;
void WriteCompatibilityAdvisoryToStandardError() noexcept;
void WriteUnsupportedWindowsToStandardError() noexcept;
void ShowUnsupportedWindowsDialog() noexcept;

} // namespace opa::windows
