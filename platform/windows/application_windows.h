#pragma once

#include "application/error.h"
#include "application/launch/launch_plan.h"
#include "domain/unlock_state.h"

#include <expected>
#include <stop_token>
#include <string>

namespace opa::platform {

int Run(int argument_count, char** arguments);
[[nodiscard]] int RunHeadless(
    int argumentCount,
    wchar_t** arguments,
    opa::application::LaunchCommand command);
[[nodiscard]] int RunLoginUnlock(std::stop_token stopToken = {});
[[nodiscard]] bool ReadPasswordLine(std::string& output);
[[nodiscard]] std::expected<opa::domain::UnlockObservation, opa::application::Error>
ProbeCurrentState(std::stop_token stopToken = {});
[[nodiscard]] std::expected<
    opa::domain::UnlockOutcome,
    opa::application::Error>
RunAutomaticUnlockTyped(
    int timeoutSeconds,
    std::stop_token stopToken = {});
[[nodiscard]] int RunAutomaticUnlock(
    int timeoutSeconds,
    std::stop_token stopToken = {});

}  // namespace opa::platform
