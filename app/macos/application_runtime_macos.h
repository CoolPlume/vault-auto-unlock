#pragma once

#include "application/error.h"
#include "application/lifecycle/application_lifecycle.h"
#include "application/startup/startup_registration.h"
#include "management/management_operation_host.h"
#include "platform/macos/accessibility_authorization_macos.h"

#include <expected>
#include <functional>
#include <memory>
#include <string_view>

namespace opa::management {
class ManagementSession;
}

namespace opa::macos {

struct MacSettingsLocations;

class MacApplicationRuntime final {
public:
    MacApplicationRuntime();
    ~MacApplicationRuntime();

    MacApplicationRuntime(const MacApplicationRuntime&) = delete;
    MacApplicationRuntime& operator=(const MacApplicationRuntime&) = delete;

    [[nodiscard]] application::ApplicationLifecycle& lifecycle() noexcept;
    [[nodiscard]] management::ManagementSession& session() noexcept;
    [[nodiscard]] const management::ManagementSession& session()
        const noexcept;

    [[nodiscard]] const AccessibilityAuthorizationState& accessibility()
        const noexcept;
    [[nodiscard]] const MacSettingsLocations& storageLocations()
        const noexcept;
    const AccessibilityAuthorizationState& observeAccessibility();
    const AccessibilityAuthorizationState& requestInitialAccessibility();
    const AccessibilityAuthorizationState& applyAccessibility(
        AccessibilityAuthorizationState state);

    [[nodiscard]] std::expected<void, application::Error> recordLastResult(
        std::string_view value);
    [[nodiscard]] std::expected<application::StartupState, application::Error>
    disableStartupForUninstall();
    [[nodiscard]] std::function<void()> makeShutdownTimeoutRecorder() const;
    void beginOperationShutdown(
        management::ManagementOperationHost::ShutdownCompletion completion)
        noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace opa::macos
