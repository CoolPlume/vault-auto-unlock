#include "app/windows/application_runtime_windows.h"

#include "management/management_session.h"
#include "management/scheduled_management_operation_host.h"
#include "platform/windows/application_services_windows.h"
#include "platform/windows/unlock_platform_windows.h"

#include <atomic>
#include <utility>

namespace opa::windows
{

struct WindowsApplicationRuntime::Impl final
{
    explicit Impl(
        std::shared_ptr<management::ManagementCompletionQueue> completionQueueValue,
        CompletionQueueCloser closeCompletionQueueValue)
        : completionQueue(std::move(completionQueueValue)),
          closeCompletionQueue(std::move(closeCompletionQueueValue)),
          operationHost(completionQueue),
          lastResultStore(std::make_shared<WindowsLastResultStore>()),
          session(settingsStore, startupRegistration, currentStateProbe,
                  unlockAttemptRunner, operationHost, lastResultStore.get()),
          loginUnlockQueue([this](const std::optional<std::chrono::seconds> timeout) {
              management::ManagementUnlockRequest request;
              request.origin = management::ManagementUnlockOrigin::LoginStartup;
              request.timeoutOverride = timeout;
              return session.startUnlock(std::move(request));
          })
    {
        session.setEffectSink([this](management::ManagementEffect effect) {
            if (lifecycleEffectSink)
            {
                try
                {
                    lifecycleEffectSink(effect);
                }
                catch (...)
                {
                }
            }
            loginUnlockQueue.operationCompleted();
            if (viewEffectSink)
            {
                try
                {
                    viewEffectSink(std::move(effect));
                }
                catch (...)
                {
                }
            }
        });
    }

    application::ApplicationLifecycle lifecycle;
    WindowsSettingsStore settingsStore;
    WindowsStartupRegistration startupRegistration;
    WindowsCurrentStateProbe currentStateProbe;
    WindowsUnlockAttemptRunner unlockAttemptRunner;
    std::shared_ptr<management::ManagementCompletionQueue> completionQueue;
    CompletionQueueCloser closeCompletionQueue;
    management::ScheduledManagementOperationHost operationHost;
    std::shared_ptr<WindowsLastResultStore> lastResultStore;
    management::ManagementSession session;
    detail::LoginUnlockStartupQueue loginUnlockQueue;
    bool initialized = false;
    std::atomic_bool completionQueueClosed = false;
    management::ManagementEffectSink lifecycleEffectSink;
    management::ManagementEffectSink viewEffectSink;
    EffectSinkToken viewEffectSinkToken = 0;
};

WindowsApplicationRuntime::WindowsApplicationRuntime(
    std::shared_ptr<management::ManagementCompletionQueue> completionQueue,
    CompletionQueueCloser closeCompletionQueue)
    : impl_(std::make_shared<Impl>(std::move(completionQueue),
                                   std::move(closeCompletionQueue)))
{
}

WindowsApplicationRuntime::~WindowsApplicationRuntime()
{
    if (impl_)
    {
        impl_->loginUnlockQueue.stop();
        impl_->session.beginShutdown({});
    }
}

application::ApplicationLifecycle& WindowsApplicationRuntime::lifecycle() noexcept
{
    return impl_->lifecycle;
}

management::ManagementSession& WindowsApplicationRuntime::session() noexcept
{
    return impl_->session;
}

const management::ManagementSession& WindowsApplicationRuntime::session() const noexcept
{
    return impl_->session;
}

std::expected<application::ApplicationSnapshot, application::Error>
WindowsApplicationRuntime::initialize(const management::ManagementEntryIntent intent)
{
    impl_->session.enter(intent);
    if (impl_->initialized)
    {
        const management::ManagementPresentationState& state = impl_->session.state();
        if (!state.settingsUsable && state.lastError)
        {
            return std::unexpected(*state.lastError);
        }
        application::ApplicationSnapshot snapshot;
        snapshot.settings = state.savedSettings;
        snapshot.settingsExist = state.settingsExist;
        snapshot.startup = state.startup;
        if (!state.startupAvailable && state.lastError)
        {
            snapshot.startupError = *state.lastError;
        }
        return snapshot;
    }

    impl_->initialized = true;
    auto loaded = impl_->session.load();
    static_cast<void>(impl_->session.startProbe());
    return loaded;
}

void WindowsApplicationRuntime::enter(
    const management::ManagementEntryIntent intent) noexcept
{
    impl_->session.enter(intent);
}

void WindowsApplicationRuntime::setLifecycleEffectSink(
    management::ManagementEffectSink sink)
{
    impl_->lifecycleEffectSink = std::move(sink);
}

WindowsApplicationRuntime::EffectSinkToken WindowsApplicationRuntime::
    attachViewEffectSink(management::ManagementEffectSink sink)
{
    ++impl_->viewEffectSinkToken;
    if (impl_->viewEffectSinkToken == 0)
    {
        ++impl_->viewEffectSinkToken;
    }
    impl_->viewEffectSink = std::move(sink);
    return impl_->viewEffectSinkToken;
}

void WindowsApplicationRuntime::detachViewEffectSink(
    const EffectSinkToken token) noexcept
{
    if (token != 0 && token == impl_->viewEffectSinkToken)
    {
        impl_->viewEffectSink = {};
    }
}

std::expected<void, application::Error> WindowsApplicationRuntime::recordLastResult(
    const std::string_view value)
{
    return impl_->session.recordLastResult(value);
}

bool WindowsApplicationRuntime::requestLoginUnlock(
    const std::optional<std::chrono::seconds> timeoutOverride) noexcept
{
    return impl_->initialized && impl_->loginUnlockQueue.request(timeoutOverride);
}

std::function<void()> WindowsApplicationRuntime::makeShutdownTimeoutRecorder() const
{
    const std::shared_ptr<WindowsLastResultStore> store = impl_->lastResultStore;
    return [store] { static_cast<void>(store->record("shutdown_timeout")); };
}

void WindowsApplicationRuntime::beginOperationShutdown(
    management::ManagementOperationHost::ShutdownCompletion completion) noexcept
{
    impl_->loginUnlockQueue.stop();
    const std::shared_ptr<Impl> impl = impl_;
    impl->session.beginShutdown(
        [impl, completion = std::move(completion)]() mutable noexcept {
            if (!impl->completionQueueClosed.exchange(true))
            {
                if (impl->closeCompletionQueue)
                {
                    try
                    {
                        impl->closeCompletionQueue();
                    }
                    catch (...)
                    {
                    }
                }
            }
            if (completion)
            {
                completion();
            }
        });
}

} // namespace opa::windows
