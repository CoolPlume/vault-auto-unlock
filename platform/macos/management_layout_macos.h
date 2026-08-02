#pragma once

#include "domain/settings.h"
#include "management/presentation_model.h"

namespace opa::macos {

struct MacManagementLayoutInput {
    int windowWidth = 960;
    int windowHeight = 680;
    management::ManagementDestination destination =
        management::ManagementDestination::Overview;
    domain::SidebarPresentationState sidebar;
};

struct MacManagementLayout {
    int sidebarWidth = domain::kSidebarDefaultExpandedWidth;
    int pageWidth = 0;
    int pageViewportHeight = 0;
    int readingWidth = 0;
    int readingInset = 0;
    int paneCommandTop = 10;
    int sidebarContentTop = 56;
    int minimumDocumentHeight = 0;
    bool compact = false;
    bool dividerVisible = true;
    bool stackSettingRows = false;

    [[nodiscard]] bool operator==(
        const MacManagementLayout&) const noexcept = default;
};

[[nodiscard]] MacManagementLayout ResolveMacManagementLayout(
    const MacManagementLayoutInput& input) noexcept;

}  // namespace opa::macos
