#pragma once

#include "application/capabilities.h"

#include <chrono>
#include <expected>
#include <stop_token>
#include <string_view>

namespace opa::application
{

struct UnlockPolicy
{
    std::chrono::seconds timeout{90};
    std::chrono::seconds requestWindowAfter{2};
    std::chrono::seconds stableUnlockedFor{2};
    std::chrono::seconds confirmationTimeout{8};
    std::chrono::milliseconds pollInterval{500};
    std::chrono::milliseconds confirmationPollInterval{250};
    int samplesBeforeAmbiguousFailure = 4;
    int samplesBeforeUnsupportedFailure = 4;
    int samplesBeforeTemporaryRecovery = 2;
};

class UnlockService final
{
  public:
    UnlockService(UnlockPlatform& platform, OperationGate& operationGate,
                  MonotonicClock& clock) noexcept;

    [[nodiscard]] std::expected<domain::UnlockObservation, Error> probe(
        std::stop_token stopToken = {});

    [[nodiscard]] std::expected<domain::UnlockOutcome, Error> unlock(
        std::string_view password, const UnlockPolicy& policy,
        std::stop_token stopToken = {});

  private:
    [[nodiscard]] std::expected<domain::UnlockOutcome, Error> confirmUnlock(
        const UnlockPolicy& policy, std::stop_token stopToken);

    UnlockPlatform& platform_;
    OperationGate& operationGate_;
    MonotonicClock& clock_;
};

} // namespace opa::application
