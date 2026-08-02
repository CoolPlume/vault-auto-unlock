#include "platform/macos/management_operation_host_macos.h"

#include "domain/unlock_state.h"

#import <Foundation/Foundation.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <thread>

namespace {

using namespace std::chrono_literals;

bool Expect(const bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
    }
    return condition;
}

template <typename Predicate>
bool WaitFor(
    Predicate predicate,
    const std::chrono::steady_clock::duration timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!predicate() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(1ms);
    }
    return predicate();
}

template <typename Predicate>
bool RunMainQueueUntil(
    Predicate predicate,
    const std::chrono::steady_clock::duration timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!predicate() && std::chrono::steady_clock::now() < deadline) {
        @autoreleasepool {
            [NSRunLoop.currentRunLoop
                runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.005]];
        }
    }
    return predicate();
}

bool TestShutdownReturnsBeforeProbeDrainsAndCompletesOnMainQueue() {
    std::atomic_bool taskStarted = false;
    std::atomic_bool cancellationObserved = false;
    std::atomic_bool releaseTask = false;
    std::atomic_bool normalCompletionCalled = false;
    std::atomic_bool shutdownCompletionCalled = false;
    std::atomic_bool shutdownCompletionOnMainQueue = false;

    std::mutex watchdogMutex;
    std::condition_variable watchdogCondition;
    bool watchdogCancelled = false;
    std::jthread watchdog([&] {
        std::unique_lock lock(watchdogMutex);
        if (!watchdogCondition.wait_for(
                lock,
                1s,
                [&watchdogCancelled] {
                    return watchdogCancelled;
                })) {
            releaseTask = true;
        }
    });

    opa::macos::MacManagementOperationHost host;
    host.startProbe(
        [&](const std::stop_token stopToken) {
            taskStarted = true;
            while (!stopToken.stop_requested()) {
                std::this_thread::yield();
            }
            cancellationObserved = true;
            while (!releaseTask) {
                std::this_thread::yield();
            }
            return opa::management::ProbeResult{
                opa::domain::UnlockObservation{}};
        },
        [&](opa::management::ProbeResult) {
            normalCompletionCalled = true;
        });

    bool ok = Expect(
        WaitFor([&taskStarted] { return taskStarted.load(); }, 500ms),
        "probe task starts");

    const auto shutdownStarted = std::chrono::steady_clock::now();
    host.beginShutdown([&] {
        shutdownCompletionOnMainQueue = NSThread.isMainThread;
        shutdownCompletionCalled = true;
    });
    const auto shutdownElapsed =
        std::chrono::steady_clock::now() - shutdownStarted;

    ok = Expect(
             shutdownElapsed < 100ms,
             "beginShutdown returns without waiting for the probe") &&
        ok;
    ok = Expect(
             !releaseTask,
             "beginShutdown returns before the cooperative probe drains") &&
        ok;
    ok = Expect(
             !shutdownCompletionCalled,
             "shutdown completion waits for the probe to drain") &&
        ok;
    ok = Expect(
             WaitFor(
                 [&cancellationObserved] {
                     return cancellationObserved.load();
                 },
                 500ms),
             "shutdown requests probe cancellation") &&
        ok;

    releaseTask = true;
    {
        const std::scoped_lock lock(watchdogMutex);
        watchdogCancelled = true;
    }
    watchdogCondition.notify_one();

    ok = Expect(
             RunMainQueueUntil(
                 [&shutdownCompletionCalled] {
                     return shutdownCompletionCalled.load();
                 },
                 1s),
             "shutdown completion runs after the probe drains") &&
        ok;
    ok = Expect(
             shutdownCompletionOnMainQueue,
             "shutdown completion runs on the main queue") &&
        ok;
    ok = Expect(
             !normalCompletionCalled,
             "shutdown suppresses the probe's normal completion") &&
        ok;
    return ok;
}

bool TestIdleShutdownCompletionIsDeferredAndRejectsNewWork() {
    std::atomic_bool shutdownCompletionCalled = false;
    std::atomic_bool shutdownCompletionOnMainQueue = false;
    std::atomic_bool rejectedTaskStarted = false;

    opa::macos::MacManagementOperationHost host;
    host.beginShutdown([&] {
        shutdownCompletionOnMainQueue = NSThread.isMainThread;
        shutdownCompletionCalled = true;
    });

    bool ok = Expect(
        !shutdownCompletionCalled,
        "idle shutdown completion is not called inline");
    ok = Expect(
             RunMainQueueUntil(
                 [&shutdownCompletionCalled] {
                     return shutdownCompletionCalled.load();
                 },
                 500ms),
             "idle shutdown completion is dispatched") &&
        ok;
    ok = Expect(
             shutdownCompletionOnMainQueue,
             "idle shutdown completion runs on the main queue") &&
        ok;

    host.startProbe(
        [&](std::stop_token) {
            rejectedTaskStarted = true;
            return opa::management::ProbeResult{
                opa::domain::UnlockObservation{}};
        },
        [](opa::management::ProbeResult) {});
    static_cast<void>(RunMainQueueUntil(
        [&rejectedTaskStarted] {
            return rejectedTaskStarted.load();
        },
        25ms));
    ok = Expect(
             !rejectedTaskStarted,
             "operations started after shutdown are rejected") &&
        ok;
    return ok;
}

}  // namespace

int main() {
    @autoreleasepool {
        if (!TestShutdownReturnsBeforeProbeDrainsAndCompletesOnMainQueue() ||
            !TestIdleShutdownCompletionIsDeferredAndRejectsNewWork()) {
            return 1;
        }
    }
    std::cout << "All macOS Management Operation Host tests passed.\n";
    return 0;
}
