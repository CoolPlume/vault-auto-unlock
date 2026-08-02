#include "platform/windows/management_layout_windows.h"

#include <algorithm>

namespace opa::windows
{
namespace
{

constexpr int kMinimumWindowWidth = 640;
constexpr int kMinimumWindowHeight = 480;
constexpr int kDraftBarHeight = 64;
constexpr int kContentMargin = 24;
constexpr int kMaximumReadingWidth = 880;

[[nodiscard]] int PageExtent(
    const opa::management::ManagementDestination destination,
    const bool stacked) noexcept
{
    switch (destination)
    {
    case opa::management::ManagementDestination::Overview:
        return 454;
    case opa::management::ManagementDestination::AutomaticUnlock:
        return stacked ? 682 : 570;
    case opa::management::ManagementDestination::ResidentMode:
        return 360;
    case opa::management::ManagementDestination::Diagnostics:
        return 610;
    }
    return 454;
}

} // namespace

WindowsManagementLayout ResolveWindowsManagementLayout(
    const WindowsManagementLayoutInput& input) noexcept
{
    const int windowWidth = (std::max)(kMinimumWindowWidth, input.windowWidth);
    const int windowHeight = (std::max)(kMinimumWindowHeight, input.windowHeight);
    const int sidebarWidth = std::clamp(
        input.sidebar.effectiveWidth, opa::domain::kSidebarCompactWidth,
        opa::domain::kSidebarMaximumExpandedWidth);
    const bool compact =
        input.sidebar.effectiveForm == opa::domain::SidebarForm::Compact;
    const int draftTop = windowHeight - kDraftBarHeight;
    const int pageWidth = (std::max)(1, windowWidth - sidebarWidth);
    const int readingWidth = (std::min)(
        kMaximumReadingWidth,
        (std::max)(320, pageWidth - 2 * kContentMargin));
    const int contentX = sidebarWidth + (pageWidth - readingWidth) / 2;
    const bool stacked = windowWidth < opa::domain::kSidebarForcedCompactBreakpoint ||
                         readingWidth < 620;

    WindowsManagementLayout result;
    result.sidebar = LogicalRect{0, 0, sidebarWidth, windowHeight};
    result.paneCommand = LogicalRect{
        compact ? 12 : sidebarWidth - 48,
        12,
        36,
        36,
    };
    result.divider = LogicalRect{
        sidebarWidth - 4,
        52,
        8,
        (std::max)(1, draftTop - 52),
    };
    result.pageHost = LogicalRect{sidebarWidth, 0, pageWidth, draftTop};
    result.title = LogicalRect{contentX, 18, readingWidth, 74};
    result.readingContent = LogicalRect{
        contentX,
        96,
        readingWidth,
        (std::max)(1, draftTop - 96),
    };
    result.draftBar = LogicalRect{
        sidebarWidth,
        draftTop,
        pageWidth,
        kDraftBarHeight,
    };
    result.dividerVisible = !compact;
    result.stackSettingRows = stacked;
    result.scrollExtent = PageExtent(input.destination, stacked);
    return result;
}

} // namespace opa::windows
