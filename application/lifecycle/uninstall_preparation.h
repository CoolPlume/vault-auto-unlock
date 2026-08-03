#pragma once

#include "application/application_core.h"

#include <expected>

namespace opa::application
{

[[nodiscard]] inline bool CanBeginUninstallPreparation(
    const bool probeRunning,
    const bool unlockRunning) noexcept
{
    return !probeRunning && !unlockRunning;
}

[[nodiscard]] inline bool CanProceedWithUninstallAfterStartupReset(
    const std::expected<SaveAndApplyResult, Error>& reset) noexcept
{
    return reset.has_value() && !reset->startupError.has_value();
}

[[nodiscard]] inline bool CanRetainApplicationDataAfterInvalidSettings(
    const bool settingsExist, const bool settingsUsable,
    const bool retainData) noexcept
{
    // Retaining an unreadable Settings File could preserve unknown startup
    // flags. Deletion is the only safe branch when its contents cannot be
    // validated.
    return !retainData || !settingsExist || settingsUsable;
}

} // namespace opa::application
