#pragma once

#include "application/application_core.h"
#include "application/lifecycle/application_lifecycle.h"
#include "management/management_operation_host.h"
#include "management/presentation_model.h"

#include <chrono>
#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

namespace opa::management
{
class ManagementCompletionQueue;
class ManagementSession;
} // namespace opa::management

namespace opa::windows
{

namespace detail
{

// Owner-thread coordinator for the one Login Unlock requested by a Resident
// Startup process. A busy ManagementSession leaves the request pending until
// the operation completion that made it idle is delivered on the owner queue.
class LoginUnlockStartupQueue final
{
  public:
    using Starter = std::function<bool(std::optional<std::chrono::seconds>)>;

    explicit LoginUnlockStartupQueue(Starter starter) : starter_(std::move(starter))
    {
    }

    [[nodiscard]] bool request(
        std::optional<std::chrono::seconds> timeoutOverride) noexcept
    {
        if (state_ != State::AwaitingRequest)
        {
            return false;
        }

        timeoutOverride_ = timeoutOverride;
        state_ = State::Pending;
        tryStart();
        return true;
    }

    void operationCompleted() noexcept
    {
        tryStart();
    }

    void stop() noexcept
    {
        state_ = State::Stopped;
        timeoutOverride_.reset();
    }

  private:
    enum class State
    {
        AwaitingRequest,
        Pending,
        Starting,
        Started,
        Stopped,
    };

    void tryStart() noexcept
    {
        if (state_ != State::Pending || !starter_)
        {
            return;
        }

        state_ = State::Starting;
        bool started = false;
        try
        {
            started = starter_(timeoutOverride_);
        }
        catch (...)
        {
        }

        // A callback may synchronously stop the queue. Do not revive it.
        if (state_ != State::Starting)
        {
            return;
        }
        state_ = started ? State::Started : State::Pending;
        if (started)
        {
            timeoutOverride_.reset();
        }
    }

    Starter starter_;
    std::optional<std::chrono::seconds> timeoutOverride_;
    State state_ = State::AwaitingRequest;
};

} // namespace detail

class WindowsApplicationRuntime final
{
  public:
    using CompletionQueueCloser = std::function<void()>;
    using EffectSinkToken = std::uint64_t;

    explicit WindowsApplicationRuntime(
        std::shared_ptr<management::ManagementCompletionQueue> completionQueue,
        CompletionQueueCloser closeCompletionQueue = {});
    ~WindowsApplicationRuntime();

    WindowsApplicationRuntime(const WindowsApplicationRuntime&) = delete;
    WindowsApplicationRuntime& operator=(const WindowsApplicationRuntime&) = delete;

    [[nodiscard]] application::ApplicationLifecycle& lifecycle() noexcept;
    [[nodiscard]] management::ManagementSession& session() noexcept;
    [[nodiscard]] const management::ManagementSession& session() const noexcept;

    [[nodiscard]] std::expected<application::ApplicationSnapshot, application::Error>
    initialize(management::ManagementEntryIntent intent);
    void enter(management::ManagementEntryIntent intent) noexcept;
    void setLifecycleEffectSink(management::ManagementEffectSink sink);
    [[nodiscard]] EffectSinkToken attachViewEffectSink(
        management::ManagementEffectSink sink);
    void detachViewEffectSink(EffectSinkToken token) noexcept;

    [[nodiscard]] std::expected<void, application::Error> recordLastResult(
        std::string_view value);
    [[nodiscard]] bool requestLoginUnlock(
        std::optional<std::chrono::seconds> timeoutOverride) noexcept;
    [[nodiscard]] std::function<void()> makeShutdownTimeoutRecorder() const;
    void beginOperationShutdown(
        management::ManagementOperationHost::ShutdownCompletion completion) noexcept;

  private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
};

} // namespace opa::windows
