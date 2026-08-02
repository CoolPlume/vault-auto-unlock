#pragma once

#include "application/error.h"
#include "domain/unlock_state.h"

#include <string_view>

namespace opa::application
{

[[nodiscard]] std::string_view LastResultCode(ErrorCode code) noexcept;
[[nodiscard]] std::string_view LastResultCode(domain::UnlockOutcome outcome) noexcept;
[[nodiscard]] std::string_view LastResultCode(
    const domain::UnlockObservation& observation) noexcept;

} // namespace opa::application
