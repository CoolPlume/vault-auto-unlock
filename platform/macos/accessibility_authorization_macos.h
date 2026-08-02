#pragma once

#include "platform/macos/settings_macos.h"

#include <optional>

namespace opa::macos {

enum class AccessibilityGuidance {
    Granted,
    FirstAuthorization,
    PermissionRecovery,
};

struct AccessibilityAuthorizationState {
    bool trusted = false;
    bool historyObserved = false;
    std::optional<AccessibilityAuthorizationHistoryError> historyError;
};

struct AccessibilityAuthorizationSessionState {
    bool trustedObserved = false;
    std::optional<AccessibilityAuthorizationHistoryError>
        pendingWriteError;
};

[[nodiscard]] AccessibilityGuidance AccessibilityGuidanceFor(
    const AccessibilityAuthorizationState& state) noexcept;

[[nodiscard]] bool AccessibilityGuidanceMayRequestAuthorization(
    AccessibilityGuidance guidance) noexcept;

[[nodiscard]] AccessibilityAuthorizationState
ObserveAccessibilityAuthorization();

[[nodiscard]] AccessibilityAuthorizationState
ObserveAccessibilityAuthorization(
    bool trusted,
    MacAccessibilityAuthorizationHistoryStore& history);

[[nodiscard]] AccessibilityAuthorizationState
RecordInitialAccessibilityAuthorizationResult(
    bool trusted,
    MacAccessibilityAuthorizationHistoryStore& history);

[[nodiscard]] AccessibilityAuthorizationState
ApplyAccessibilityAuthorizationObservation(
    AccessibilityAuthorizationState state,
    AccessibilityAuthorizationSessionState& session);

[[nodiscard]] AccessibilityAuthorizationState
RequestInitialAccessibilityAuthorization();

}  // namespace opa::macos
