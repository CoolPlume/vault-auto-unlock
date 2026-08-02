#include "management/scheduled_management_operation_host.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <thread>

namespace
{

using namespace std::chrono_literals;

int failures = 0;

void Check(const bool condition, const char* expression, const int line)
{
    if (condition)
    {
        return;
    }
    std::cerr << "FAILED line " << line << ": " << expression << '\n';
    ++failures;
}

#define CHECK(expression) Check((expression), #expression, __LINE__)

class PumpedCompletionQueue final : public opa::management::ManagementCompletionQueue
{
  public:
    bool tryEnqueue(Task task) noexcept override
    {
        try
        {
            {
                const std::scoped_lock lock(mutex_);
                tasks_.push_back(std::move(task));
            }
            changed_.notify_all();
            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    [[nodiscard]] bool waitForTask(const std::chrono::milliseconds timeout)
    {
        std::unique_lock lock(mutex_);
        return changed_.wait_for(lock, timeout, [this] { return !tasks_.empty(); });
    }

    void runNext()
    {
        Task task;
        {
            const std::scoped_lock lock(mutex_);
            if (tasks_.empty())
            {
                return;
            }
            task = std::move(tasks_.front());
            tasks_.pop_front();
        }
        task();
    }

  private:
    std::mutex mutex_;
    std::condition_variable changed_;
    std::deque<Task> tasks_;
};

class RejectingCompletionQueue final : public opa::management::ManagementCompletionQueue
{
  public:
    bool tryEnqueue(Task) noexcept override
    {
        ++attempts;
        return false;
    }

    std::atomic_int attempts = 0;
};

void TestProbeCompletionRunsOnTheQueueOwner()
{
    auto queue = std::make_shared<PumpedCompletionQueue>();
    opa::management::ScheduledManagementOperationHost host(queue);
    const std::thread::id queueOwner = std::this_thread::get_id();
    std::thread::id completionThread;
    bool completionCalled = false;

    host.startProbe(
        [](std::stop_token) {
            return opa::management::ProbeResult{opa::domain::UnlockObservation{}};
        },
        [&](opa::management::ProbeResult result) {
            CHECK(result.has_value());
            completionThread = std::this_thread::get_id();
            completionCalled = true;
        });

    CHECK(queue->waitForTask(1s));
    CHECK(!completionCalled);
    queue->runNext();
    CHECK(completionCalled);
    CHECK(completionThread == queueOwner);
}

void TestIdleShutdownQueuesOneDrainAndRejectsNewWork()
{
    auto queue = std::make_shared<PumpedCompletionQueue>();
    opa::management::ScheduledManagementOperationHost host(queue);
    bool shutdownDrained = false;
    bool duplicateDrain = false;
    bool rejectedTaskStarted = false;

    host.beginShutdown([&] { shutdownDrained = true; });
    CHECK(!shutdownDrained);
    CHECK(queue->waitForTask(1s));
    queue->runNext();
    CHECK(shutdownDrained);

    host.beginShutdown([&] { duplicateDrain = true; });
    queue->runNext();
    CHECK(!duplicateDrain);

    host.startProbe(
        [&](std::stop_token) {
            rejectedTaskStarted = true;
            return opa::management::ProbeResult{opa::domain::UnlockObservation{}};
        },
        [](opa::management::ProbeResult) {});
    std::this_thread::sleep_for(20ms);
    CHECK(!rejectedTaskStarted);
}

void TestInFlightShutdownCancelsAndSuppressesNormalCompletion()
{
    auto queue = std::make_shared<PumpedCompletionQueue>();
    opa::management::ScheduledManagementOperationHost host(queue);
    std::atomic_bool taskStarted = false;
    std::atomic_bool cancellationObserved = false;
    bool normalCompletionCalled = false;
    bool shutdownDrained = false;

    host.startProbe(
        [&](const std::stop_token stopToken) {
            taskStarted = true;
            while (!stopToken.stop_requested())
            {
                std::this_thread::yield();
            }
            cancellationObserved = true;
            return opa::management::ProbeResult{opa::domain::UnlockObservation{}};
        },
        [&](opa::management::ProbeResult) { normalCompletionCalled = true; });

    const auto startDeadline = std::chrono::steady_clock::now() + 1s;
    while (!taskStarted.load() && std::chrono::steady_clock::now() < startDeadline)
    {
        std::this_thread::yield();
    }
    CHECK(taskStarted.load());

    const auto shutdownStarted = std::chrono::steady_clock::now();
    host.beginShutdown([&] { shutdownDrained = true; });
    CHECK(std::chrono::steady_clock::now() - shutdownStarted < 100ms);
    CHECK(!shutdownDrained);

    const auto cancelDeadline = std::chrono::steady_clock::now() + 1s;
    while (!cancellationObserved.load() &&
           std::chrono::steady_clock::now() < cancelDeadline)
    {
        std::this_thread::yield();
    }
    CHECK(cancellationObserved.load());
    CHECK(queue->waitForTask(1s));
    queue->runNext();
    CHECK(shutdownDrained);
    CHECK(!normalCompletionCalled);
}

void TestQueuedCompletionIsSuppressedAfterShutdownStarts()
{
    auto queue = std::make_shared<PumpedCompletionQueue>();
    opa::management::ScheduledManagementOperationHost host(queue);
    bool normalCompletionCalled = false;
    bool shutdownDrained = false;

    host.startProbe(
        [](std::stop_token) {
            return opa::management::ProbeResult{opa::domain::UnlockObservation{}};
        },
        [&](opa::management::ProbeResult) { normalCompletionCalled = true; });
    CHECK(queue->waitForTask(1s));

    host.beginShutdown([&] { shutdownDrained = true; });
    queue->runNext();
    CHECK(!normalCompletionCalled);
    CHECK(!shutdownDrained);
    queue->runNext();
    CHECK(shutdownDrained);
}

void TestUnlockCancellationCompletesThroughTheQueue()
{
    auto queue = std::make_shared<PumpedCompletionQueue>();
    opa::management::ScheduledManagementOperationHost host(queue);
    std::atomic_bool taskStarted = false;
    bool cancellationCompleted = false;

    host.startUnlock(
        [&](const std::stop_token stopToken) -> opa::management::UnlockResult {
            taskStarted = true;
            while (!stopToken.stop_requested())
            {
                std::this_thread::yield();
            }
            return std::unexpected(
                opa::application::Error{opa::application::ErrorCode::Cancelled, {}, 0});
        },
        [&](opa::management::UnlockResult result) {
            cancellationCompleted =
                !result &&
                result.error().code == opa::application::ErrorCode::Cancelled;
        });

    const auto startDeadline = std::chrono::steady_clock::now() + 1s;
    while (!taskStarted.load() && std::chrono::steady_clock::now() < startDeadline)
    {
        std::this_thread::yield();
    }
    CHECK(taskStarted.load());
    host.cancelUnlock();
    CHECK(queue->waitForTask(1s));
    CHECK(!cancellationCompleted);
    queue->runNext();
    CHECK(cancellationCompleted);
}

void TestRejectedNormalCompletionDoesNotRunOnTheWorker()
{
    auto queue = std::make_shared<RejectingCompletionQueue>();
    opa::management::ScheduledManagementOperationHost host(queue);
    std::atomic_bool taskFinished = false;
    std::atomic_bool completionCalled = false;

    host.startProbe(
        [&](std::stop_token) {
            taskFinished = true;
            return opa::management::ProbeResult{opa::domain::UnlockObservation{}};
        },
        [&](opa::management::ProbeResult) { completionCalled = true; });

    const auto deadline = std::chrono::steady_clock::now() + 1s;
    while (queue->attempts.load() == 0 && std::chrono::steady_clock::now() < deadline)
    {
        std::this_thread::yield();
    }
    CHECK(taskFinished.load());
    CHECK(queue->attempts.load() == 1);
    CHECK(!completionCalled.load());
}

void TestWorkerLaunchFailureCompletesThroughTheOwnerQueue()
{
    auto queue = std::make_shared<PumpedCompletionQueue>();
    const auto rejectWorker =
        [](opa::management::ScheduledManagementOperationHost::WorkerTask) {
            return false;
        };
    opa::management::ScheduledManagementOperationHost host(queue, rejectWorker);
    bool probeTaskRan = false;
    bool unlockTaskRan = false;
    bool probeFailed = false;
    bool unlockFailed = false;

    host.startProbe(
        [&](std::stop_token) {
            probeTaskRan = true;
            return opa::management::ProbeResult{opa::domain::UnlockObservation{}};
        },
        [&](opa::management::ProbeResult result) {
            probeFailed =
                !result && result.error().code ==
                               opa::application::ErrorCode::PlatformInitialization;
        });
    CHECK(queue->waitForTask(1s));
    CHECK(!probeTaskRan);
    queue->runNext();
    CHECK(probeFailed);

    host.startUnlock(
        [&](std::stop_token) {
            unlockTaskRan = true;
            return opa::management::UnlockResult{opa::domain::UnlockOutcome::Unlocked};
        },
        [&](opa::management::UnlockResult result) {
            unlockFailed =
                !result && result.error().code ==
                               opa::application::ErrorCode::PlatformInitialization;
        });
    CHECK(queue->waitForTask(1s));
    CHECK(!unlockTaskRan);
    queue->runNext();
    CHECK(unlockFailed);
}

void TestRejectedShutdownDrainFallsBackAsynchronouslyExactlyOnce()
{
    auto queue = std::make_shared<RejectingCompletionQueue>();
    opa::management::ScheduledManagementOperationHost host(queue);
    const std::thread::id callerThread = std::this_thread::get_id();
    std::thread::id drainThread;
    std::atomic_int drains = 0;
    bool rejectedTaskStarted = false;

    host.beginShutdown([&] {
        drainThread = std::this_thread::get_id();
        ++drains;
    });
    CHECK(queue->attempts.load() == 1);
    const auto drainDeadline = std::chrono::steady_clock::now() + 1s;
    while (drains.load() == 0 && std::chrono::steady_clock::now() < drainDeadline)
    {
        std::this_thread::yield();
    }
    CHECK(drains.load() == 1);
    CHECK(drainThread != callerThread);

    host.beginShutdown([&] { ++drains; });
    host.startProbe(
        [&](std::stop_token) {
            rejectedTaskStarted = true;
            return opa::management::ProbeResult{opa::domain::UnlockObservation{}};
        },
        [](opa::management::ProbeResult) {});
    CHECK(queue->attempts.load() == 1);
    CHECK(drains.load() == 1);
    CHECK(!rejectedTaskStarted);
}

void TestRejectedQueueStillDrainsAfterOperationLaunchFailure()
{
    auto queue = std::make_shared<RejectingCompletionQueue>();
    const auto rejectWorker =
        [](opa::management::ScheduledManagementOperationHost::WorkerTask) {
            return false;
        };
    opa::management::ScheduledManagementOperationHost host(queue, rejectWorker);
    bool taskRan = false;
    bool normalCompletionCalled = false;
    std::atomic_int drains = 0;

    host.startProbe(
        [&](std::stop_token) {
            taskRan = true;
            return opa::management::ProbeResult{opa::domain::UnlockObservation{}};
        },
        [&](opa::management::ProbeResult) { normalCompletionCalled = true; });
    CHECK(queue->attempts.load() == 1);
    CHECK(!taskRan);
    CHECK(!normalCompletionCalled);

    host.beginShutdown([&] { ++drains; });
    CHECK(queue->attempts.load() == 2);
    const auto drainDeadline = std::chrono::steady_clock::now() + 1s;
    while (drains.load() == 0 && std::chrono::steady_clock::now() < drainDeadline)
    {
        std::this_thread::yield();
    }
    CHECK(drains.load() == 1);
}

void TestEmptyCompletionIsSafeToPump()
{
    auto queue = std::make_shared<PumpedCompletionQueue>();
    opa::management::ScheduledManagementOperationHost host(queue);

    host.startProbe(
        [](std::stop_token) {
            return opa::management::ProbeResult{opa::domain::UnlockObservation{}};
        },
        {});

    CHECK(queue->waitForTask(1s));
    queue->runNext();
}

void TestConsecutiveProbesCompleteOnTheOwnerQueue()
{
    auto queue = std::make_shared<PumpedCompletionQueue>();
    opa::management::ScheduledManagementOperationHost host(queue);
    int completions = 0;

    for (int operation = 0; operation < 2; ++operation)
    {
        host.startProbe(
            [](std::stop_token) {
                return opa::management::ProbeResult{opa::domain::UnlockObservation{}};
            },
            [&](opa::management::ProbeResult result) {
                CHECK(result.has_value());
                ++completions;
            });
        CHECK(queue->waitForTask(1s));
        queue->runNext();
        CHECK(completions == operation + 1);
    }
}

void TestClosedHostCannotAffectReopenedHost()
{
    auto closedQueue = std::make_shared<PumpedCompletionQueue>();
    opa::management::ScheduledManagementOperationHost closedHost(closedQueue);
    bool closedCompletion = false;
    bool closedDrain = false;

    closedHost.startProbe(
        [](std::stop_token) {
            return opa::management::ProbeResult{opa::domain::UnlockObservation{}};
        },
        [&](opa::management::ProbeResult) { closedCompletion = true; });
    CHECK(closedQueue->waitForTask(1s));
    closedHost.beginShutdown([&] { closedDrain = true; });

    auto reopenedQueue = std::make_shared<PumpedCompletionQueue>();
    opa::management::ScheduledManagementOperationHost reopenedHost(reopenedQueue);
    bool reopenedCompletion = false;
    reopenedHost.startProbe(
        [](std::stop_token) {
            return opa::management::ProbeResult{opa::domain::UnlockObservation{}};
        },
        [&](opa::management::ProbeResult) { reopenedCompletion = true; });

    CHECK(reopenedQueue->waitForTask(1s));
    reopenedQueue->runNext();
    CHECK(reopenedCompletion);

    closedQueue->runNext();
    CHECK(!closedCompletion);
    closedQueue->runNext();
    CHECK(closedDrain);
    CHECK(reopenedCompletion);
}

} // namespace

int main()
{
    TestProbeCompletionRunsOnTheQueueOwner();
    TestIdleShutdownQueuesOneDrainAndRejectsNewWork();
    TestInFlightShutdownCancelsAndSuppressesNormalCompletion();
    TestQueuedCompletionIsSuppressedAfterShutdownStarts();
    TestUnlockCancellationCompletesThroughTheQueue();
    TestRejectedNormalCompletionDoesNotRunOnTheWorker();
    TestWorkerLaunchFailureCompletesThroughTheOwnerQueue();
    TestRejectedShutdownDrainFallsBackAsynchronouslyExactlyOnce();
    TestRejectedQueueStillDrainsAfterOperationLaunchFailure();
    TestEmptyCompletionIsSafeToPump();
    TestConsecutiveProbesCompleteOnTheOwnerQueue();
    TestClosedHostCannotAffectReopenedHost();
    if (failures == 0)
    {
        std::cout << "All scheduled operation-host tests passed.\n";
    }
    return failures == 0 ? 0 : 1;
}
