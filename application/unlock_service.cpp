#include "application/unlock_service.h"

#include <algorithm>
#include <optional>

namespace opa::application
{
namespace
{

class UnlockAttemptFinalizer final
{
  public:
    explicit UnlockAttemptFinalizer(UnlockPlatform& platform) noexcept
        : platform_(platform)
    {
    }

    UnlockAttemptFinalizer(const UnlockAttemptFinalizer&) = delete;
    UnlockAttemptFinalizer& operator=(const UnlockAttemptFinalizer&) = delete;

    ~UnlockAttemptFinalizer()
    {
        platform_.finishUnlockAttempt();
    }

  private:
    UnlockPlatform& platform_;
};

[[nodiscard]] Error MakeError(const ErrorCode code, std::string diagnostic = {})
{
    return Error{code, std::move(diagnostic), 0};
}

} // namespace

UnlockService::UnlockService(UnlockPlatform& platform, OperationGate& operationGate,
                             MonotonicClock& clock) noexcept
    : platform_(platform), operationGate_(operationGate), clock_(clock)
{
}

std::expected<domain::UnlockObservation, Error> UnlockService::probe(
    const std::stop_token stopToken)
{
    return platform_.observe(stopToken);
}

std::expected<domain::UnlockOutcome, Error> UnlockService::unlock(
    const std::string_view password, const UnlockPolicy& policy,
    const std::stop_token stopToken)
{
    if (password.empty())
    {
        return std::unexpected(MakeError(ErrorCode::CredentialMissing));
    }
    if (stopToken.stop_requested())
    {
        return std::unexpected(MakeError(ErrorCode::Cancelled));
    }

    auto leaseAttempt = operationGate_.tryAcquire();
    if (!leaseAttempt)
    {
        return std::unexpected(std::move(leaseAttempt.error()));
    }
    if (!leaseAttempt->acquired())
    {
        return domain::UnlockOutcome::AlreadyRunning;
    }
    UnlockAttemptFinalizer finalizer(platform_);

    const auto start = clock_.now();
    const auto deadline = start + policy.timeout;
    bool launchRequested = false;
    bool temporaryRecoveryRequested = false;
    std::optional<MonotonicClock::time_point> nonLockWindowSince;
    int ambiguousSamples = 0;
    int unsupportedSamples = 0;
    int temporarilyUnavailableSamples = 0;

    while (clock_.now() < deadline)
    {
        if (stopToken.stop_requested())
        {
            return std::unexpected(MakeError(ErrorCode::Cancelled));
        }

        auto observed = platform_.observe(stopToken);
        if (!observed)
        {
            return std::unexpected(std::move(observed.error()));
        }
        const domain::UnlockObservation& observation = *observed;

        if (observation.state == domain::CurrentState::Indeterminate &&
            observation.indeterminateReason == domain::IndeterminateReason::Ambiguous)
        {
            ++ambiguousSamples;
            unsupportedSamples = 0;
            temporarilyUnavailableSamples = 0;
            nonLockWindowSince.reset();
            if (ambiguousSamples >= policy.samplesBeforeAmbiguousFailure)
            {
                return std::unexpected(MakeError(ErrorCode::AmbiguousTargets));
            }
            if (!clock_.waitFor(policy.pollInterval, stopToken))
            {
                return std::unexpected(MakeError(ErrorCode::Cancelled));
            }
            continue;
        }

        if (observation.state == domain::CurrentState::Unlocked)
        {
            ambiguousSamples = 0;
            unsupportedSamples = 0;
            temporarilyUnavailableSamples = 0;
            if (!nonLockWindowSince)
            {
                nonLockWindowSince = clock_.now();
            }
            else if (clock_.now() - *nonLockWindowSince > policy.stableUnlockedFor)
            {
                return domain::UnlockOutcome::AlreadyUnlocked;
            }
            if (!clock_.waitFor(policy.pollInterval, stopToken))
            {
                return std::unexpected(MakeError(ErrorCode::Cancelled));
            }
            continue;
        }

        nonLockWindowSince.reset();
        ambiguousSamples = 0;
        if (observation.state == domain::CurrentState::Locked &&
            observation.readiness ==
                domain::LockTargetReadiness::TemporarilyUnavailable)
        {
            unsupportedSamples = 0;
            ++temporarilyUnavailableSamples;
            if (!temporaryRecoveryRequested &&
                temporarilyUnavailableSamples >=
                    (std::max)(1, policy.samplesBeforeTemporaryRecovery))
            {
                platform_.prepareTemporarilyUnavailableTarget();
                temporaryRecoveryRequested = true;
            }
            if (!clock_.waitFor(policy.pollInterval, stopToken))
            {
                return std::unexpected(MakeError(ErrorCode::Cancelled));
            }
            continue;
        }
        if (observation.state == domain::CurrentState::Unsupported)
        {
            ++unsupportedSamples;
            if (unsupportedSamples >= policy.samplesBeforeUnsupportedFailure)
            {
                return std::unexpected(MakeError(ErrorCode::UnsupportedPasswordField));
            }
            if (!clock_.waitFor(policy.pollInterval, stopToken))
            {
                return std::unexpected(MakeError(ErrorCode::Cancelled));
            }
            continue;
        }

        temporarilyUnavailableSamples = 0;
        unsupportedSamples = 0;
        if (observation.state == domain::CurrentState::Locked &&
            observation.readiness == domain::LockTargetReadiness::Ready)
        {
            auto submitted = platform_.submitCredential(password, stopToken);
            if (!submitted)
            {
                return std::unexpected(std::move(submitted.error()));
            }
            return confirmUnlock(policy, stopToken);
        }

        if (!launchRequested && clock_.now() - start > policy.requestWindowAfter)
        {
            platform_.requestOnePasswordWindow();
            launchRequested = true;
        }

        if (!clock_.waitFor(policy.pollInterval, stopToken))
        {
            return std::unexpected(MakeError(ErrorCode::Cancelled));
        }
    }

    return std::unexpected(MakeError(ErrorCode::UnlockTimeout));
}

std::expected<domain::UnlockOutcome, Error> UnlockService::confirmUnlock(
    const UnlockPolicy& policy, const std::stop_token stopToken)
{
    const auto deadline = clock_.now() + policy.confirmationTimeout;
    while (clock_.now() < deadline)
    {
        if (stopToken.stop_requested())
        {
            return std::unexpected(MakeError(ErrorCode::Cancelled));
        }
        auto observed = platform_.observe(stopToken);
        if (!observed)
        {
            return std::unexpected(std::move(observed.error()));
        }
        if (observed->state == domain::CurrentState::Unlocked)
        {
            return domain::UnlockOutcome::Unlocked;
        }
        if (!clock_.waitFor(policy.confirmationPollInterval, stopToken))
        {
            return std::unexpected(MakeError(ErrorCode::Cancelled));
        }
    }
    return std::unexpected(MakeError(ErrorCode::UnlockNotConfirmed));
}

} // namespace opa::application
