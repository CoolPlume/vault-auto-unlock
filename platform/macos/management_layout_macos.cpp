#include "platform/macos/management_layout_macos.h"

#include <algorithm>

namespace opa::macos {
namespace {

constexpr int kMinimumWindowWidth = 640;
constexpr int kMinimumWindowHeight = 480;
constexpr int kDraftBarHeight = 64;
constexpr int kContentMargin = 24;
constexpr int kMaximumReadingWidth = 880;

[[nodiscard]] int MinimumDocumentHeight(
    const management::ManagementDestination destination,
    const bool stacked) noexcept {
    switch (destination) {
        case management::ManagementDestination::Overview:
            return 520;
        case management::ManagementDestination::AutomaticUnlock:
            return stacked ? 720 : 610;
        case management::ManagementDestination::ResidentMode:
            return stacked ? 520 : 430;
        case management::ManagementDestination::Diagnostics:
            return 700;
    }
    return 520;
}

}  // namespace

MacManagementLayout ResolveMacManagementLayout(
    const MacManagementLayoutInput& input) noexcept {
    const int windowWidth = std::max(kMinimumWindowWidth, input.windowWidth);
    const int windowHeight = std::max(kMinimumWindowHeight, input.windowHeight);
    const bool compact =
        input.sidebar.effectiveForm == domain::SidebarForm::Compact;
    const int sidebarWidth = compact
        ? domain::kSidebarCompactWidth
        : std::clamp(
              input.sidebar.effectiveWidth,
              domain::kSidebarMinimumExpandedWidth,
              domain::kSidebarMaximumExpandedWidth);
    const int pageWidth = std::max(1, windowWidth - sidebarWidth);
    const int availableReadingWidth =
        std::max(1, pageWidth - 2 * kContentMargin);
    const int readingWidth =
        std::min(kMaximumReadingWidth, availableReadingWidth);
    const int readingInset = std::max(0, (pageWidth - readingWidth) / 2);
    const bool stacked =
        windowWidth < domain::kSidebarForcedCompactBreakpoint ||
        readingWidth < 620;

    MacManagementLayout result;
    result.sidebarWidth = sidebarWidth;
    result.pageWidth = pageWidth;
    result.pageViewportHeight =
        std::max(1, windowHeight - kDraftBarHeight);
    result.readingWidth = readingWidth;
    result.readingInset = readingInset;
    result.paneCommandTop = compact ? 44 : 10;
    result.sidebarContentTop = compact ? 88 : 56;
    result.minimumDocumentHeight =
        MinimumDocumentHeight(input.destination, stacked);
    result.compact = compact;
    result.dividerVisible = !compact;
    result.stackSettingRows = stacked;
    return result;
}

}  // namespace opa::macos
