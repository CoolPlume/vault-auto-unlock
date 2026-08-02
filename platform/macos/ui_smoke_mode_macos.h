#pragma once

#include <filesystem>
#include <optional>

#include <sys/types.h>

namespace opa::macos {

enum class MacUiSmokeTestState {
    Disabled,
    Active,
    Invalid,
};

struct MacUiSmokeTestConfiguration final {
    MacUiSmokeTestState state = MacUiSmokeTestState::Disabled;
    std::filesystem::path root;
    dev_t device = 0;
    ino_t inode = 0;

    [[nodiscard]] bool requested() const noexcept {
        return state != MacUiSmokeTestState::Disabled;
    }
};

// Kept separate from the process environment so path validation is testable
// without compiling a test-only mode into a production target.
[[nodiscard]] MacUiSmokeTestConfiguration EvaluateMacUiSmokeTestRoot(
    const char* value) noexcept;

// The process configuration is evaluated once. If a requested root is invalid,
// it remains Invalid and every caller must fail closed instead of falling back
// to the user's real Application Support directory or platform integrations.
[[nodiscard]] const MacUiSmokeTestConfiguration&
MacUiSmokeTestConfigurationForProcess() noexcept;

// Revalidates that the latched directory is still the same private directory.
// A deleted, replaced, permission-broadened, or symlinked root fails closed.
[[nodiscard]] bool IsMacUiSmokeTestRootStillValid(
    const MacUiSmokeTestConfiguration& configuration) noexcept;

// Returns an O_DIRECTORY | O_NOFOLLOW descriptor for the latched root. The
// caller owns the descriptor and must close it. Path replacement after startup
// cannot redirect openat/renameat operations performed through this handle.
[[nodiscard]] int OpenMacUiSmokeTestRootDirectory(
    const MacUiSmokeTestConfiguration& configuration) noexcept;
[[nodiscard]] int OpenMacUiSmokeTestRootDirectory() noexcept;

[[nodiscard]] std::optional<std::filesystem::path>
MacUiSmokeTestRoot() noexcept;

// Invalid is intentionally treated as smoke mode so capability guards stay
// closed even if a caller is reached before the top-level launch rejection.
[[nodiscard]] bool IsMacUiSmokeTestMode() noexcept;
[[nodiscard]] bool HasInvalidMacUiSmokeTestConfiguration() noexcept;

}  // namespace opa::macos
