#pragma once

namespace opa::domain
{

enum class CurrentState
{
    NotRunning,
    Locked,
    Unlocked,
    Unsupported,
    Indeterminate,
};

enum class UnlockOutcome
{
    Unlocked,
    AlreadyUnlocked,
    AlreadyRunning,
};

enum class LockTargetReadiness
{
    None,
    Ready,
    TemporarilyUnavailable,
};

enum class IndeterminateReason
{
    None,
    Ambiguous,
    Unclassified,
};

struct UnlockDiagnostics
{
    int verifiedProcessCount = 0;
    int visibleWindowCount = 0;
    int rawPasswordElementCount = 0;
    int compatibleTargetCount = 0;
    int supportedLockWindowCount = 0;
    int knownUnlockedWindowCount = 0;
    int submitElementCount = 0;
};

struct UnlockObservation
{
    CurrentState state = CurrentState::NotRunning;
    LockTargetReadiness readiness = LockTargetReadiness::None;
    IndeterminateReason indeterminateReason = IndeterminateReason::None;
    UnlockDiagnostics diagnostics;
};

} // namespace opa::domain
