#pragma once

#include "application/launch/launch_plan.h"

#include <cstdint>

namespace opa::macos
{

inline constexpr std::uint32_t kValidatedMacOSMajorVersion = 26;
inline constexpr std::uint32_t kDeploymentFloorMacOSMajorVersion = 15;

struct MacOSVersion
{
    std::uint32_t major = 0;
    std::uint32_t minor = 0;
    std::uint32_t patch = 0;
    bool available = false;
};

enum class MacOSCompatibilityAdvisoryTarget
{
    Silent,
    StandardError,
    ManagementWindow,
};

[[nodiscard]] bool MeetsValidatedMacOSBaseline(
    const MacOSVersion& version) noexcept;
[[nodiscard]] MacOSVersion CurrentMacOSVersion() noexcept;
[[nodiscard]] bool RequiresMacOSCompatibilityAdvisory() noexcept;
[[nodiscard]] MacOSCompatibilityAdvisoryTarget
SelectMacOSCompatibilityAdvisoryTarget(
    bool advisoryRequired,
    const application::LaunchDecision& decision) noexcept;
void WriteMacOSCompatibilityAdvisoryToStandardError() noexcept;

} // namespace opa::macos
