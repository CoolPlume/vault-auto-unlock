#include "management/scheduled_management_operation_host.h"

#include <mutex>
#include <stop_token>
#include <thread>
#include <utility>

namespace opa::management
{

namespace
{

[[nodiscard]] bool LaunchDetached(
    ScheduledManagementOperationHost::WorkerTask worker) noexcept
{
    try
    {
        std::thread(std::move(worker)).detach();
        return true;
    }
    catch (...)
    {
        return false;
    }
}

} // namespace

struct ScheduledManagementOperationHost::Impl final
    : std::enable_shared_from_this<ScheduledManagementOperationHost::Impl>
{
    Impl(std::shared_ptr<ManagementCompletionQueue> completionQueue,
         WorkerLauncher launchWorker)
        : queue(std::move(completionQueue)), workerLauncher(std::move(launchWorker))
    {
        if (!workerLauncher)
        {
            workerLauncher = LaunchDetached;
        }
    }

    void queueShutdownCompletion(ShutdownCompletion completion) const noexcept
    {
        if (!completion)
        {
            return;
        }
        try
        {
            if (queue && queue->tryEnqueue(completion))
            {
                return;
            }
        }
        catch (...)
        {
        }

        // A stopped owner queue must not make shutdown wait for an owner-thread
        // callback. The fallback is deliberately thread-neutral and asynchronous.
        try
        {
            ShutdownCompletion fallback = completion;
            if (LaunchDetached([completion = std::move(fallback)]() noexcept {
                    try
                    {
                        completion();
                    }
                    catch (...)
                    {
                    }
                }))
            {
                return;
            }
        }
        catch (...)
        {
        }
    }

    template <typename Result, typename Completion>
    void queueOperationCompletion(Completion completion, Result result) noexcept
    {
        // Presentation completions are owner-affine. Rejection means the owner
        // queue is no longer a valid presentation target, so never run them here.
        try
        {
            const std::weak_ptr<Impl> lifetime = weak_from_this();
            static_cast<void>(
                queue &&
                queue->tryEnqueue([lifetime, completion = std::move(completion),
                                   result = std::move(result)]() mutable {
                    const std::shared_ptr<Impl> locked = lifetime.lock();
                    if (!locked)
                    {
                        return;
                    }
                    {
                        const std::scoped_lock lock(locked->mutex);
                        if (locked->shuttingDown)
                        {
                            return;
                        }
                    }
                    if (completion)
                    {
                        completion(std::move(result));
                    }
                }));
        }
        catch (...)
        {
        }
    }

    template <typename Result, typename Completion>
    void finishOperation(bool Impl::* runningMember, Completion completion,
                         Result result) noexcept
    {
        ShutdownCompletion drain;
        bool deliverCompletion = false;
        {
            const std::scoped_lock lock(mutex);
            this->*runningMember = false;
            if (activeWorkers > 0)
            {
                --activeWorkers;
            }
            if (shuttingDown && activeWorkers == 0)
            {
                drain = std::move(shutdownCompletion);
            }
            else if (!shuttingDown)
            {
                deliverCompletion = true;
            }
        }

        if (drain)
        {
            queueShutdownCompletion(std::move(drain));
        }
        else if (deliverCompletion)
        {
            queueOperationCompletion(std::move(completion), std::move(result));
        }
    }

    template <typename Result, typename Task, typename Completion>
    void startOperation(std::stop_source Impl::* stopSourceMember,
                        bool Impl::* runningMember, const char* workerFailureDiagnostic,
                        const char* launchFailureDiagnostic, Task task,
                        Completion completion)
    {
        if (!queue)
        {
            return;
        }

        std::stop_token stopToken;
        {
            const std::scoped_lock lock(mutex);
            if (shuttingDown || this->*runningMember)
            {
                return;
            }
            this->*stopSourceMember = std::stop_source{};
            stopToken = (this->*stopSourceMember).get_token();
            this->*runningMember = true;
            ++activeWorkers;
        }

        bool launched = false;
        try
        {
            const std::shared_ptr<Impl> self = shared_from_this();
            launched = workerLauncher &&
                       workerLauncher([self, stopToken, task, completion, runningMember,
                                       workerFailureDiagnostic]() mutable {
                           Result result = std::unexpected(application::Error{
                               application::ErrorCode::PlatformInitialization,
                               workerFailureDiagnostic});
                           try
                           {
                               result = task(stopToken);
                           }
                           catch (...)
                           {
                           }
                           self->finishOperation(runningMember, std::move(completion),
                                                 std::move(result));
                       });
        }
        catch (...)
        {
        }

        if (!launched)
        {
            finishOperation(runningMember, std::move(completion),
                            Result{std::unexpected(application::Error{
                                application::ErrorCode::PlatformInitialization,
                                launchFailureDiagnostic})});
        }
    }

    std::mutex mutex;
    std::shared_ptr<ManagementCompletionQueue> queue;
    WorkerLauncher workerLauncher;
    std::stop_source probeStopSource;
    std::stop_source unlockStopSource;
    bool probeRunning = false;
    bool unlockRunning = false;
    bool shuttingDown = false;
    std::size_t activeWorkers = 0;
    ShutdownCompletion shutdownCompletion;
};

ScheduledManagementOperationHost::ScheduledManagementOperationHost(
    std::shared_ptr<ManagementCompletionQueue> queue, WorkerLauncher workerLauncher)
    : impl_(std::make_shared<Impl>(std::move(queue), std::move(workerLauncher)))
{
}

ScheduledManagementOperationHost::~ScheduledManagementOperationHost()
{
    beginShutdown({});
}

void ScheduledManagementOperationHost::startProbe(ProbeTask task,
                                                  ProbeCompletion completion)
{
    const std::shared_ptr<Impl> impl = impl_;
    if (!impl)
    {
        return;
    }
    impl->startOperation<ProbeResult>(
        &Impl::probeStopSource, &Impl::probeRunning, "probe_worker_exception",
        "probe_worker_start_failed", std::move(task), std::move(completion));
}

void ScheduledManagementOperationHost::startUnlock(UnlockTask task,
                                                   UnlockCompletion completion)
{
    const std::shared_ptr<Impl> impl = impl_;
    if (!impl)
    {
        return;
    }
    impl->startOperation<UnlockResult>(
        &Impl::unlockStopSource, &Impl::unlockRunning, "unlock_worker_exception",
        "unlock_worker_start_failed", std::move(task), std::move(completion));
}

void ScheduledManagementOperationHost::cancelUnlock() noexcept
{
    std::stop_source stopSource;
    if (const std::shared_ptr<Impl> impl = impl_)
    {
        const std::scoped_lock lock(impl->mutex);
        stopSource = impl->unlockStopSource;
    }
    static_cast<void>(stopSource.request_stop());
}

void ScheduledManagementOperationHost::cancelAll() noexcept
{
    std::stop_source probe;
    std::stop_source unlock;
    if (const std::shared_ptr<Impl> impl = impl_)
    {
        const std::scoped_lock lock(impl->mutex);
        probe = impl->probeStopSource;
        unlock = impl->unlockStopSource;
    }
    static_cast<void>(probe.request_stop());
    static_cast<void>(unlock.request_stop());
}

void ScheduledManagementOperationHost::beginShutdown(
    ShutdownCompletion completion) noexcept
{
    const std::shared_ptr<Impl> impl = impl_;
    if (!impl)
    {
        return;
    }

    bool completeImmediately = false;
    {
        const std::scoped_lock lock(impl->mutex);
        if (impl->shuttingDown)
        {
            return;
        }
        impl->shuttingDown = true;
        completeImmediately = impl->activeWorkers == 0;
        if (!completeImmediately)
        {
            impl->shutdownCompletion = std::move(completion);
        }
    }
    cancelAll();
    if (completeImmediately && completion)
    {
        impl->queueShutdownCompletion(std::move(completion));
    }
}

} // namespace opa::management
