#pragma once

#include "application/error.h"
#include "domain/unlock_state.h"
#include "platform/macos/accessibility_authorization_macos.h"

#include <chrono>
#include <expected>
#include <memory>
#include <string_view>

namespace opa::macos {

class MacCommandRuntime final {
public:
    MacCommandRuntime();
    ~MacCommandRuntime();

    MacCommandRuntime(const MacCommandRuntime&) = delete;
    MacCommandRuntime& operator=(const MacCommandRuntime&) = delete;

    [[nodiscard]] std::expected<void, application::Error>
    prepareStorage();

    [[nodiscard]] AccessibilityAuthorizationState
    observeAccessibility();

    [[nodiscard]] std::expected<domain::UnlockObservation, application::Error>
    probe();

    [[nodiscard]] std::expected<domain::UnlockOutcome, application::Error>
    unlock(std::chrono::seconds timeout);

    void recordLastResult(std::string_view value);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace opa::macos
