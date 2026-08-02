#pragma once

#include "management/management_operation_host.h"

#include <functional>
#include <memory>

namespace opa::management
{

class ManagementCompletionQueue
{
  public:
    using Task = std::function<void()>;

    virtual ~ManagementCompletionQueue() = default;

    // Returning false means that task was rejected and will never run.
    [[nodiscard]] virtual bool tryEnqueue(Task task) noexcept = 0;
};

class ScheduledManagementOperationHost final : public ManagementOperationHost
{
  public:
    using WorkerTask = std::function<void()>;
    // Returns true only when the task was accepted exactly once.
    using WorkerLauncher = std::function<bool(WorkerTask)>;

    explicit ScheduledManagementOperationHost(
        std::shared_ptr<ManagementCompletionQueue> queue,
        WorkerLauncher workerLauncher = {});
    ~ScheduledManagementOperationHost() override;

    ScheduledManagementOperationHost(const ScheduledManagementOperationHost&) = delete;
    ScheduledManagementOperationHost& operator=(
        const ScheduledManagementOperationHost&) = delete;

    void startProbe(ProbeTask task, ProbeCompletion completion) override;
    void startUnlock(UnlockTask task, UnlockCompletion completion) override;
    void cancelUnlock() noexcept override;
    void cancelAll() noexcept override;
    void beginShutdown(ShutdownCompletion completion) noexcept override;

  private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
};

} // namespace opa::management
