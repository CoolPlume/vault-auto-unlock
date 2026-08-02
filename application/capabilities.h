#pragma once

#include "application/error.h"
#include "domain/unlock_state.h"

#include <chrono>
#include <expected>
#include <memory>
#include <stop_token>
#include <string_view>

namespace opa::application
{

class UnlockObserver
{
  public:
    virtual ~UnlockObserver() = default;

    [[nodiscard]] virtual std::expected<domain::UnlockObservation, Error> observe(
        std::stop_token stopToken) = 0;
};

class UnlockPlatform : public UnlockObserver
{
  public:
    ~UnlockPlatform() override = default;

    virtual void requestOnePasswordWindow() = 0;

    virtual void prepareTemporarilyUnavailableTarget()
    {
    }

    virtual void finishUnlockAttempt() noexcept
    {
    }

    [[nodiscard]] virtual std::expected<void, Error> submitCredential(
        std::string_view password, std::stop_token stopToken) = 0;
};

class UnlockAttemptRunner
{
  public:
    virtual ~UnlockAttemptRunner() = default;

    [[nodiscard]] virtual std::expected<domain::UnlockOutcome, Error> runUnlockAttempt(
        std::string_view password, std::chrono::seconds timeout,
        std::stop_token stopToken) = 0;
};

class OperationLease
{
  public:
    virtual ~OperationLease() = default;
};

struct LeaseAttempt
{
    std::unique_ptr<OperationLease> lease;

    [[nodiscard]] bool acquired() const noexcept
    {
        return lease != nullptr;
    }
};

class OperationGate
{
  public:
    virtual ~OperationGate() = default;

    [[nodiscard]] virtual std::expected<LeaseAttempt, Error> tryAcquire() = 0;
};

class MonotonicClock
{
  public:
    using time_point = std::chrono::steady_clock::time_point;

    virtual ~MonotonicClock() = default;

    [[nodiscard]] virtual time_point now() const noexcept = 0;

    [[nodiscard]] virtual bool waitFor(std::chrono::milliseconds duration,
                                       std::stop_token stopToken) = 0;
};

class SystemMonotonicClock final : public MonotonicClock
{
  public:
    [[nodiscard]] time_point now() const noexcept override;

    [[nodiscard]] bool waitFor(std::chrono::milliseconds duration,
                               std::stop_token stopToken) override;
};

} // namespace opa::application
