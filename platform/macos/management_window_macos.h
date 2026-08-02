#pragma once

#include <string_view>

namespace opa::macos {

struct ManagementWindowOptions {
    bool startHidden = false;
    bool focusPassword = false;
    bool startupMode = false;
    bool detectLoginItemLaunch = false;
};

[[nodiscard]] int RunManagementApplication(
    const ManagementWindowOptions& options);

void ShowBackgroundNotification(
    std::string_view title,
    std::string_view message,
    bool mayRequestAuthorization = false);

}  // namespace opa::macos
