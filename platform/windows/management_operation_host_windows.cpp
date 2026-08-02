#include "platform/windows/management_operation_host_windows.h"

#include <deque>
#include <functional>
#include <mutex>
#include <stop_token>
#include <thread>
#include <utility>

namespace opa::windows {
namespace {

constexpr UINT kMessageOperationCompleted = WM_APP + 6;

}  // namespace

struct WindowsManagementOperationHost::Impl {
    using Completion = std::function<void()>;

    void postCompletions(
        const HWND completionTarget) const noexcept {
        if (completionTarget != nullptr) {
            static_cast<void>(PostMessageW(
                completionTarget,
                kMessageOperationCompleted,
                0,
                0));
        }
    }

    void finishWorker(
        Completion completion,
        const bool probe) noexcept {
        HWND completionTarget = nullptr;
        {
            const std::scoped_lock lock(mutex);
            if (probe) {
                probeRunning = false;
            } else {
                unlockRunning = false;
            }
            if (activeWorkers > 0) {
                --activeWorkers;
            }

            try {
                if (!shuttingDown && target != nullptr && completion) {
                    completions.push_back(std::move(completion));
                    completionTarget = target;
                } else if (shuttingDown && activeWorkers == 0 &&
                           shutdownCompletion) {
                    completions.clear();
                    completions.push_back(
                        std::move(shutdownCompletion));
                    completionTarget = target;
                }
            } catch (...) {
                completions.clear();
            }
        }
        postCompletions(completionTarget);
    }

    std::mutex mutex;
    HWND target = nullptr;
    std::stop_source probeStopSource;
    std::stop_source unlockStopSource;
    bool probeRunning = false;
    bool unlockRunning = false;
    bool shuttingDown = false;
    std::size_t activeWorkers = 0;
    std::deque<Completion> completions;
    ShutdownCompletion shutdownCompletion;
};

WindowsManagementOperationHost::WindowsManagementOperationHost()
    : impl_(std::make_shared<Impl>()) {}

WindowsManagementOperationHost::~WindowsManagementOperationHost() {
    beginShutdown({});
    attach(nullptr);
}

void WindowsManagementOperationHost::attach(const HWND target) noexcept {
    if (impl_) {
        const std::scoped_lock lock(impl_->mutex);
        impl_->target = target;
    }
}

bool WindowsManagementOperationHost::handleMessage(
    const UINT message) {
    if (!impl_ || message != kMessageOperationCompleted) {
        return false;
    }

    std::deque<Impl::Completion> completions;
    bool shutdownBatch = false;
    {
        const std::scoped_lock lock(impl_->mutex);
        shutdownBatch = impl_->shuttingDown;
        completions.swap(impl_->completions);
    }
    for (auto& completion : completions) {
        if (completion) {
            completion();
        }
        if (!shutdownBatch) {
            const std::scoped_lock lock(impl_->mutex);
            if (impl_->shuttingDown) {
                break;
            }
        }
    }
    return true;
}

void WindowsManagementOperationHost::startProbe(
    ProbeTask task,
    ProbeCompletion completion) {
    const std::shared_ptr<Impl> impl = impl_;
    if (!impl) {
        return;
    }

    std::stop_token stopToken;
    {
        const std::scoped_lock lock(impl->mutex);
        if (impl->shuttingDown || impl->target == nullptr ||
            impl->probeRunning) {
            return;
        }
        impl->probeStopSource = std::stop_source{};
        stopToken = impl->probeStopSource.get_token();
        impl->probeRunning = true;
        ++impl->activeWorkers;
    }

    try {
        std::thread(
            [impl,
             stopToken,
             task = std::move(task),
             completion = std::move(completion)]() mutable {
                management::ProbeResult result =
                    std::unexpected(opa::application::Error{
                        opa::application::ErrorCode::PlatformInitialization,
                        "probe_worker_exception"});
                try {
                    result = task(stopToken);
                } catch (...) {
                }
                impl->finishWorker(
                    [completion = std::move(completion),
                     result = std::move(result)]() mutable {
                        completion(std::move(result));
                    },
                    true);
            }).detach();
    } catch (...) {
        impl->finishWorker({}, true);
    }
}

void WindowsManagementOperationHost::startUnlock(
    UnlockTask task,
    UnlockCompletion completion) {
    const std::shared_ptr<Impl> impl = impl_;
    if (!impl) {
        return;
    }

    std::stop_token stopToken;
    {
        const std::scoped_lock lock(impl->mutex);
        if (impl->shuttingDown || impl->target == nullptr ||
            impl->unlockRunning) {
            return;
        }
        impl->unlockStopSource = std::stop_source{};
        stopToken = impl->unlockStopSource.get_token();
        impl->unlockRunning = true;
        ++impl->activeWorkers;
    }

    try {
        std::thread(
            [impl,
             stopToken,
             task = std::move(task),
             completion = std::move(completion)]() mutable {
                management::UnlockResult result =
                    std::unexpected(opa::application::Error{
                        opa::application::ErrorCode::PlatformInitialization,
                        "unlock_worker_exception"});
                try {
                    result = task(stopToken);
                } catch (...) {
                }
                impl->finishWorker(
                    [completion = std::move(completion),
                     result = std::move(result)]() mutable {
                        completion(std::move(result));
                    },
                    false);
            }).detach();
    } catch (...) {
        impl->finishWorker({}, false);
    }
}

void WindowsManagementOperationHost::cancelUnlock() noexcept {
    std::stop_source stopSource;
    if (const std::shared_ptr<Impl> impl = impl_) {
        {
            const std::scoped_lock lock(impl->mutex);
            stopSource = impl->unlockStopSource;
        }
        static_cast<void>(stopSource.request_stop());
    }
}

void WindowsManagementOperationHost::cancelAll() noexcept {
    std::stop_source probeStopSource;
    std::stop_source unlockStopSource;
    if (const std::shared_ptr<Impl> impl = impl_) {
        {
            const std::scoped_lock lock(impl->mutex);
            probeStopSource = impl->probeStopSource;
            unlockStopSource = impl->unlockStopSource;
        }
        static_cast<void>(probeStopSource.request_stop());
        static_cast<void>(unlockStopSource.request_stop());
    }
}

void WindowsManagementOperationHost::beginShutdown(
    ShutdownCompletion completion) noexcept {
    const std::shared_ptr<Impl> impl = impl_;
    if (!impl) {
        return;
    }

    std::stop_source probeStopSource;
    std::stop_source unlockStopSource;
    ShutdownCompletion immediateCompletion;
    {
        const std::scoped_lock lock(impl->mutex);
        if (impl->shuttingDown) {
            return;
        }
        impl->shuttingDown = true;
        impl->completions.clear();
        probeStopSource = impl->probeStopSource;
        unlockStopSource = impl->unlockStopSource;
        if (impl->activeWorkers == 0) {
            immediateCompletion = std::move(completion);
        } else {
            impl->shutdownCompletion = std::move(completion);
        }
    }
    static_cast<void>(probeStopSource.request_stop());
    static_cast<void>(unlockStopSource.request_stop());
    if (immediateCompletion) {
        immediateCompletion();
    }
}

}  // namespace opa::windows
