#pragma once

#include "management/presentation_model.h"
#include "domain/settings.h"

namespace opa::windows
{

struct LogicalRect
{
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    [[nodiscard]] constexpr int right() const noexcept
    {
        return x + width;
    }

    [[nodiscard]] constexpr int bottom() const noexcept
    {
        return y + height;
    }

    [[nodiscard]] bool operator==(const LogicalRect&) const noexcept = default;
};

struct WindowsManagementLayoutInput
{
    int windowWidth = 960;
    int windowHeight = 680;
    opa::management::ManagementDestination destination =
        opa::management::ManagementDestination::Overview;
    opa::domain::SidebarPresentationState sidebar;
};

struct WindowsManagementLayout
{
    LogicalRect sidebar;
    LogicalRect paneCommand;
    LogicalRect divider;
    LogicalRect pageHost;
    LogicalRect title;
    LogicalRect readingContent;
    LogicalRect draftBar;
    bool dividerVisible = true;
    bool stackSettingRows = false;
    int scrollExtent = 0;

    [[nodiscard]] bool operator==(
        const WindowsManagementLayout&) const noexcept = default;
};

[[nodiscard]] WindowsManagementLayout ResolveWindowsManagementLayout(
    const WindowsManagementLayoutInput& input) noexcept;

} // namespace opa::windows
