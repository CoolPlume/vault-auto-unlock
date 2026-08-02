#pragma once

#include "application/error.h"
#include "domain/unlock_state.h"

#include <string_view>

namespace opa::cli {

// Stable, platform-neutral command-line contract. Native shells may localize
// human-facing messages, but scripts and status files use these values.
[[nodiscard]] std::string_view StatusCode(
    application::ErrorCode code) noexcept;
[[nodiscard]] int ExitCode(application::ErrorCode code) noexcept;

[[nodiscard]] std::string_view StatusCode(
    domain::UnlockOutcome outcome) noexcept;
[[nodiscard]] int ExitCode(domain::UnlockOutcome outcome) noexcept;

[[nodiscard]] std::string_view StatusCode(
    const domain::UnlockObservation& observation) noexcept;

}  // namespace opa::cli
