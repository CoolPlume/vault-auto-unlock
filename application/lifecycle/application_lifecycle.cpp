#include "application/lifecycle/application_lifecycle.h"

#include <utility>

namespace opa::application {

ApplicationPresence ApplicationLifecycle::presence() const noexcept {
    return presence_;
}

bool ApplicationLifecycle::configured() const noexcept {
    return presence_ != ApplicationPresence::Unconfigured;
}

bool ApplicationLifecycle::stopping() const noexcept {
    return presence_ == ApplicationPresence::Stopping;
}

bool ApplicationLifecycle::configureHidden() noexcept {
    if (configured() || stopping()) {
        return false;
    }
    presence_ = ApplicationPresence::Hidden;
    return true;
}

bool ApplicationLifecycle::showManagementWindow(
    const bool focusPassword) noexcept {
    if (stopping()) {
        return false;
    }
    presence_ = ApplicationPresence::ManagementWindow;
    focusPasswordRequested_ = focusPasswordRequested_ || focusPassword;
    return true;
}

bool ApplicationLifecycle::enterResidentMode() noexcept {
    if (stopping()) {
        return false;
    }
    presence_ = ApplicationPresence::ResidentSurface;
    return true;
}

bool ApplicationLifecycle::beginShutdown() noexcept {
    if (stopping()) {
        return false;
    }
    presence_ = ApplicationPresence::Stopping;
    focusPasswordRequested_ = false;
    return true;
}

bool ApplicationLifecycle::consumeFocusPasswordRequest() noexcept {
    if (presence_ != ApplicationPresence::ManagementWindow) {
        return false;
    }
    return std::exchange(focusPasswordRequested_, false);
}

}  // namespace opa::application
