#pragma once

namespace opa::windows {

struct ManagementWindowOptions {
    bool startHidden = false;
    bool focusPassword = false;
    bool startUnlockAfterDelay = false;
    bool exitAfterStartupUnlock = false;
};

[[nodiscard]] int RunManagementWindow(
    const ManagementWindowOptions& options);
[[nodiscard]] int RunStartupMode();
void ShowBackgroundNotification(
    const wchar_t* title,
    const wchar_t* message);

}  // namespace opa::windows
