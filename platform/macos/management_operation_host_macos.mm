#include "platform/macos/management_operation_host_macos.h"

#import <Foundation/Foundation.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <stop_token>
#include <utility>

namespace opa::macos {
namespace {

struct ProbeDispatch {
    std::function<bool()> shouldDeliver;
    management::ManagementOperationHost::ProbeCompletion completion;
    management::ProbeResult result;
};

struct UnlockDispatch {
    std::function<bool()> shouldDeliver;
    management::ManagementOperationHost::UnlockCompletion completion;
    management::UnlockResult result;
};

class DispatchGroupLeaveGuard final {
public:
    explicit DispatchGroupLeaveGuard(dispatch_group_t group)
        : group_(group) {}

    ~DispatchGroupLeaveGuard() {
        dispatch_group_leave(group_);
    }

    DispatchGroupLeaveGuard(const DispatchGroupLeaveGuard&) = delete;
    DispatchGroupLeaveGuard& operator=(
        const DispatchGroupLeaveGuard&) = delete;

private:
    dispatch_group_t group_;
};

}  // namespace

struct MacManagementOperationHost::Impl {
    dispatch_queue_t workerQueue = dispatch_queue_create(
        "com.ziruo.vaultautounlock.management-operations",
        DISPATCH_QUEUE_CONCURRENT);
    dispatch_group_t workers = dispatch_group_create();
    std::mutex mutex;
    std::atomic_bool shuttingDown = false;
    std::stop_source probeStopSource;
    std::stop_source unlockStopSource;
    std::uint64_t probeGeneration = 0;
    std::uint64_t unlockGeneration = 0;

    [[nodiscard]] bool shouldDeliverProbe(
        const std::uint64_t generation) {
        const std::scoped_lock lock(mutex);
        return !shuttingDown.load(std::memory_order_acquire) &&
            generation == probeGeneration;
    }

    [[nodiscard]] bool shouldDeliverUnlock(
        const std::uint64_t generation) {
        const std::scoped_lock lock(mutex);
        return !shuttingDown.load(std::memory_order_acquire) &&
            generation == unlockGeneration;
    }
};

MacManagementOperationHost::MacManagementOperationHost()
    : impl_(std::make_shared<Impl>()) {}

MacManagementOperationHost::~MacManagementOperationHost() {
    beginShutdown({});
}

void MacManagementOperationHost::startProbe(
    ProbeTask task,
    ProbeCompletion completion) {
    const std::shared_ptr<Impl> impl = impl_;
    if (!impl) {
        return;
    }

    std::stop_token stopToken;
    std::uint64_t generation = 0;
    {
        const std::scoped_lock lock(impl->mutex);
        if (impl->shuttingDown.load(std::memory_order_acquire)) {
            return;
        }
        impl->probeStopSource.request_stop();
        impl->probeStopSource = std::stop_source{};
        stopToken = impl->probeStopSource.get_token();
        generation = ++impl->probeGeneration;
        dispatch_group_enter(impl->workers);
    }

    auto payload = std::make_shared<ProbeDispatch>(
        ProbeDispatch{
            [impl, generation] {
                return impl->shouldDeliverProbe(generation);
            },
            std::move(completion),
            management::ProbeResult{
                std::unexpected(application::Error{
                    application::ErrorCode::Internal,
                    "Probe did not run."})}});
    dispatch_async(impl->workerQueue, ^{
        DispatchGroupLeaveGuard leaveGuard(impl->workers);
        @autoreleasepool {
            payload->result = task(stopToken);
            dispatch_async(dispatch_get_main_queue(), ^{
                if (payload->shouldDeliver()) {
                    payload->completion(std::move(payload->result));
                }
            });
        }
    });
}

void MacManagementOperationHost::startUnlock(
    UnlockTask task,
    UnlockCompletion completion) {
    const std::shared_ptr<Impl> impl = impl_;
    if (!impl) {
        return;
    }

    std::stop_token stopToken;
    std::uint64_t generation = 0;
    {
        const std::scoped_lock lock(impl->mutex);
        if (impl->shuttingDown.load(std::memory_order_acquire)) {
            return;
        }
        impl->unlockStopSource.request_stop();
        impl->unlockStopSource = std::stop_source{};
        stopToken = impl->unlockStopSource.get_token();
        generation = ++impl->unlockGeneration;
        dispatch_group_enter(impl->workers);
    }

    auto payload = std::make_shared<UnlockDispatch>(
        UnlockDispatch{
            [impl, generation] {
                return impl->shouldDeliverUnlock(generation);
            },
            std::move(completion),
            management::UnlockResult{
                std::unexpected(application::Error{
                    application::ErrorCode::Internal,
                    "Unlock did not run."})}});
    dispatch_async(impl->workerQueue, ^{
        DispatchGroupLeaveGuard leaveGuard(impl->workers);
        @autoreleasepool {
            payload->result = task(stopToken);
            dispatch_async(dispatch_get_main_queue(), ^{
                if (payload->shouldDeliver()) {
                    payload->completion(std::move(payload->result));
                }
            });
        }
    });
}

void MacManagementOperationHost::cancelUnlock() noexcept {
    const std::shared_ptr<Impl> impl = impl_;
    if (!impl) {
        return;
    }
    const std::scoped_lock lock(impl->mutex);
    impl->unlockStopSource.request_stop();
}

void MacManagementOperationHost::cancelAll() noexcept {
    const std::shared_ptr<Impl> impl = impl_;
    if (!impl) {
        return;
    }
    const std::scoped_lock lock(impl->mutex);
    impl->probeStopSource.request_stop();
    impl->unlockStopSource.request_stop();
}

void MacManagementOperationHost::beginShutdown(
    ShutdownCompletion completion) noexcept {
    const std::shared_ptr<Impl> impl = impl_;
    if (!impl) {
        if (completion) {
            dispatch_async(dispatch_get_main_queue(), ^{
                completion();
            });
        }
        return;
    }

    {
        const std::scoped_lock lock(impl->mutex);
        if (!impl->shuttingDown.exchange(
                true,
                std::memory_order_acq_rel)) {
            impl->probeStopSource.request_stop();
            impl->unlockStopSource.request_stop();
        }
    }

    if (completion) {
        auto sharedCompletion =
            std::make_shared<ShutdownCompletion>(
                std::move(completion));
        dispatch_group_notify(
            impl->workers,
            dispatch_get_main_queue(), ^{
                (*sharedCompletion)();
            });
    }
}

}  // namespace opa::macos
