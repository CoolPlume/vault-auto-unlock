#include "app/macos/application_runtime_macos.h"

#include "application/capabilities.h"
#include "management/management_session.h"
#include "platform/macos/last_result_store_macos.h"
#include "platform/macos/management_operation_host_macos.h"
#include "platform/macos/operation_gate_macos.h"
#include "platform/macos/settings_macos.h"
#include "platform/macos/startup_registration_macos.h"
#include "platform/macos/ui_smoke_mode_macos.h"
#include "platform/macos/unlock_platform_macos.h"

#include <utility>

namespace opa::macos {

struct MacApplicationRuntime::Impl final {
    Impl()
        : lastResultStore(std::make_shared<MacLastResultStore>()),
          session(
              settingsStore,
              startupRegistration,
              unlockPlatform,
              operationGate,
              clock,
              operationHost,
              lastResultStore.get()) {}

    application::ApplicationLifecycle lifecycle;
    MacSettingsStore settingsStore;
    MacStartupRegistration startupRegistration;
    MacUnlockPlatform unlockPlatform;
    MacOperationGate operationGate;
    application::SystemMonotonicClock clock;
    MacManagementOperationHost operationHost;
    std::shared_ptr<MacLastResultStore> lastResultStore;
    management::ManagementSession session;
    AccessibilityAuthorizationState accessibility;
    AccessibilityAuthorizationSessionState accessibilitySession;
};

MacApplicationRuntime::MacApplicationRuntime()
    : impl_(std::make_unique<Impl>()) {}

MacApplicationRuntime::~MacApplicationRuntime() {
    if (impl_) {
        impl_->session.beginShutdown({});
    }
}

application::ApplicationLifecycle&
MacApplicationRuntime::lifecycle() noexcept {
    return impl_->lifecycle;
}

management::ManagementSession& MacApplicationRuntime::session() noexcept {
    return impl_->session;
}

const management::ManagementSession& MacApplicationRuntime::session()
    const noexcept {
    return impl_->session;
}

const AccessibilityAuthorizationState&
MacApplicationRuntime::accessibility() const noexcept {
    return impl_->accessibility;
}

const MacSettingsLocations& MacApplicationRuntime::storageLocations()
    const noexcept {
    return impl_->settingsStore.locations();
}

const AccessibilityAuthorizationState&
MacApplicationRuntime::observeAccessibility() {
    if (IsMacUiSmokeTestMode()) {
        return applyAccessibility(AccessibilityAuthorizationState{});
    }
    return applyAccessibility(ObserveAccessibilityAuthorization());
}

const AccessibilityAuthorizationState&
MacApplicationRuntime::requestInitialAccessibility() {
    if (IsMacUiSmokeTestMode()) {
        return applyAccessibility(AccessibilityAuthorizationState{});
    }
    return applyAccessibility(RequestInitialAccessibilityAuthorization());
}

const AccessibilityAuthorizationState&
MacApplicationRuntime::applyAccessibility(
    AccessibilityAuthorizationState state) {
    impl_->accessibility = ApplyAccessibilityAuthorizationObservation(
        std::move(state), impl_->accessibilitySession);
    switch (AccessibilityGuidanceFor(impl_->accessibility)) {
        case AccessibilityGuidance::Granted:
            impl_->session.accessibilityUpdated(
                management::AccessibilityReadiness::Granted);
            break;
        case AccessibilityGuidance::FirstAuthorization:
            impl_->session.accessibilityUpdated(
                management::AccessibilityReadiness::FirstAuthorizationRequired);
            break;
        case AccessibilityGuidance::PermissionRecovery:
            impl_->session.accessibilityUpdated(
                management::AccessibilityReadiness::RecoveryRequired);
            break;
    }
    return impl_->accessibility;
}

std::expected<void, application::Error>
MacApplicationRuntime::recordLastResult(
    const std::string_view value) {
    return impl_->session.recordLastResult(value);
}

std::expected<application::StartupState, application::Error>
MacApplicationRuntime::disableStartupForUninstall() {
    return impl_->startupRegistration.apply(false);
}

std::function<void()>
MacApplicationRuntime::makeShutdownTimeoutRecorder() const {
    const std::shared_ptr<MacLastResultStore> store =
        impl_->lastResultStore;
    return [store] {
        static_cast<void>(store->record("shutdown_timeout"));
    };
}

void MacApplicationRuntime::beginOperationShutdown(
    management::ManagementOperationHost::ShutdownCompletion completion)
    noexcept {
    impl_->session.beginShutdown(std::move(completion));
}

}  // namespace opa::macos
