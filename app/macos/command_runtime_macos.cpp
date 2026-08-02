#include "app/macos/command_runtime_macos.h"

#include "application/application_core.h"
#include "application/capabilities.h"
#include "platform/macos/last_result_store_macos.h"
#include "platform/macos/operation_gate_macos.h"
#include "platform/macos/settings_macos.h"
#include "platform/macos/startup_registration_macos.h"
#include "platform/macos/ui_smoke_mode_macos.h"
#include "platform/macos/unlock_platform_macos.h"

#include <utility>

namespace opa::macos {

struct MacCommandRuntime::Impl final {
    Impl()
        : application(
              settingsStore,
              startupRegistration,
              unlockPlatform,
              operationGate,
              clock,
              &lastResultStore) {}

    MacSettingsStore settingsStore;
    MacStartupRegistration startupRegistration;
    MacUnlockPlatform unlockPlatform;
    MacOperationGate operationGate;
    application::SystemMonotonicClock clock;
    MacLastResultStore lastResultStore;
    application::ApplicationCore application;
};

MacCommandRuntime::MacCommandRuntime()
    : impl_(std::make_unique<Impl>()) {}

MacCommandRuntime::~MacCommandRuntime() = default;

std::expected<void, application::Error>
MacCommandRuntime::prepareStorage() {
    if (EnsureApplicationSupportDirectory()) {
        return {};
    }
    return std::unexpected(application::Error{
        application::ErrorCode::StorageUnavailable,
        "application_support"});
}

AccessibilityAuthorizationState
MacCommandRuntime::observeAccessibility() {
    if (IsMacUiSmokeTestMode()) {
        return {};
    }
    return ObserveAccessibilityAuthorization();
}

std::expected<domain::UnlockObservation, application::Error>
MacCommandRuntime::probe() {
    return impl_->application.probe();
}

std::expected<domain::UnlockOutcome, application::Error>
MacCommandRuntime::unlock(const std::chrono::seconds timeout) {
    return impl_->application.unlock(timeout);
}

void MacCommandRuntime::recordLastResult(
    const std::string_view value) {
    static_cast<void>(impl_->application.recordLastResult(value));
}

}  // namespace opa::macos
