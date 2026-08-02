#include "platform/macos/accessibility_authorization_macos.h"

#import <ApplicationServices/ApplicationServices.h>
#import <Foundation/Foundation.h>

namespace opa::macos {

AccessibilityGuidance AccessibilityGuidanceFor(
    const AccessibilityAuthorizationState& state) noexcept {
    if (state.trusted) {
        return AccessibilityGuidance::Granted;
    }
    return state.historyObserved || state.historyError
        ? AccessibilityGuidance::PermissionRecovery
        : AccessibilityGuidance::FirstAuthorization;
}

bool AccessibilityGuidanceMayRequestAuthorization(
    const AccessibilityGuidance guidance) noexcept {
    return guidance == AccessibilityGuidance::FirstAuthorization;
}

AccessibilityAuthorizationState ObserveAccessibilityAuthorization() {
    MacAccessibilityAuthorizationHistoryStore history;
    return ObserveAccessibilityAuthorization(
        AXIsProcessTrusted(), history);
}

AccessibilityAuthorizationState ObserveAccessibilityAuthorization(
    const bool trusted,
    MacAccessibilityAuthorizationHistoryStore& history) {
    AccessibilityAuthorizationState state;
    state.trusted = trusted;
    if (trusted) {
        auto recorded = history.recordObserved();
        state.historyObserved = true;
        if (!recorded) {
            state.historyError = std::move(recorded.error());
        }
        return state;
    }

    auto observed = history.observed();
    if (observed) {
        state.historyObserved = *observed;
    } else {
        state.historyError = std::move(observed.error());
    }
    return state;
}

AccessibilityAuthorizationState
RecordInitialAccessibilityAuthorizationResult(
    const bool trusted,
    MacAccessibilityAuthorizationHistoryStore& history) {
    return ObserveAccessibilityAuthorization(trusted, history);
}

AccessibilityAuthorizationState ApplyAccessibilityAuthorizationObservation(
    AccessibilityAuthorizationState state,
    AccessibilityAuthorizationSessionState& session) {
    if (state.trusted) {
        session.trustedObserved = true;
        session.pendingWriteError = state.historyError;
    }
    if (session.trustedObserved) {
        state.historyObserved = true;
    }
    if (!state.historyError && session.pendingWriteError) {
        state.historyError = session.pendingWriteError;
    }
    return state;
}

AccessibilityAuthorizationState
RequestInitialAccessibilityAuthorization() {
    NSDictionary* options = @{
        (__bridge NSString*)kAXTrustedCheckOptionPrompt : @YES
    };
    MacAccessibilityAuthorizationHistoryStore history;
    return RecordInitialAccessibilityAuthorizationResult(
        AXIsProcessTrustedWithOptions(
            (__bridge CFDictionaryRef)options),
        history);
}

}  // namespace opa::macos
