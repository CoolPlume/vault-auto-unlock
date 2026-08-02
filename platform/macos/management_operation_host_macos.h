#pragma once

#include "management/management_operation_host.h"

#include <memory>

namespace opa::macos {

class MacManagementOperationHost final
    : public management::ManagementOperationHost {
public:
    MacManagementOperationHost();
    ~MacManagementOperationHost() override;

    MacManagementOperationHost(
        const MacManagementOperationHost&) = delete;
    MacManagementOperationHost& operator=(
        const MacManagementOperationHost&) = delete;

    void startProbe(
        ProbeTask task,
        ProbeCompletion completion) override;
    void startUnlock(
        UnlockTask task,
        UnlockCompletion completion) override;
    void cancelUnlock() noexcept override;
    void cancelAll() noexcept override;
    void beginShutdown(
        ShutdownCompletion completion) noexcept override;

private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
};

}  // namespace opa::macos
