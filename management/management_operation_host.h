#pragma once

#include "application/error.h"
#include "domain/unlock_state.h"

#include <chrono>
#include <expected>
#include <functional>
#include <optional>
#include <stop_token>
#include <variant>

namespace opa::management
{

using ProbeResult = std::expected<domain::UnlockObservation, application::Error>;
using UnlockResult = std::expected<domain::UnlockOutcome, application::Error>;

class ManagementOperationHost
{
  public:
    using ProbeTask = std::function<ProbeResult(std::stop_token)>;
    using ProbeCompletion = std::function<void(ProbeResult)>;
    using UnlockTask = std::function<UnlockResult(std::stop_token)>;
    using UnlockCompletion = std::function<void(UnlockResult)>;
    using ShutdownCompletion = std::function<void()>;

    virtual ~ManagementOperationHost() = default;

    virtual void startProbe(ProbeTask task, ProbeCompletion completion) = 0;
    virtual void startUnlock(UnlockTask task, UnlockCompletion completion) = 0;
    virtual void cancelUnlock() noexcept = 0;
    virtual void cancelAll() noexcept = 0;

    // Shutdown completions are lifecycle signals, not presentation callbacks. A
    // host may use a non-owner fallback thread when the owner queue has stopped.
    virtual void beginShutdown(ShutdownCompletion completion) noexcept = 0;
};

enum class ManagementUnlockOrigin
{
    ManagementWindow,
    ResidentSurface,
    LoginStartup,
};

struct ManagementUnlockRequest
{
    ManagementUnlockOrigin origin = ManagementUnlockOrigin::ManagementWindow;
    bool exitWhenComplete = false;
    std::optional<std::chrono::seconds> timeoutOverride;
};

struct ProbeCompletedEffect
{
    ProbeResult result;
};

struct UnlockCompletedEffect
{
    ManagementUnlockOrigin origin = ManagementUnlockOrigin::ManagementWindow;
    bool exitWhenComplete = false;
    UnlockResult result;
};

using ManagementEffect = std::variant<ProbeCompletedEffect, UnlockCompletedEffect>;
using ManagementEffectSink = std::function<void(ManagementEffect)>;

} // namespace opa::management
