#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "management/management_operation_host.h"

#include <memory>

namespace opa::windows {

class WindowsManagementOperationHost final
    : public management::ManagementOperationHost {
public:
    WindowsManagementOperationHost();
    ~WindowsManagementOperationHost() override;

    WindowsManagementOperationHost(
        const WindowsManagementOperationHost&) = delete;
    WindowsManagementOperationHost& operator=(
        const WindowsManagementOperationHost&) = delete;

    void attach(HWND target) noexcept;
    [[nodiscard]] bool handleMessage(UINT message);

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

}  // namespace opa::windows
