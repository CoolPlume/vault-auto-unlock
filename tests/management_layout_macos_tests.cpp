#include "platform/macos/management_layout_macos.h"

#include "domain/settings.h"
#include "management/presentation_model.h"

#include <cstdlib>
#include <iostream>
#include <string_view>

namespace {

void Require(const bool condition, const std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}

opa::macos::MacManagementLayout LayoutAt(
    const int width,
    const int height,
    const opa::domain::SidebarPresentationPreference preference,
    const opa::management::ManagementDestination destination =
        opa::management::ManagementDestination::Overview) {
    return opa::macos::ResolveMacManagementLayout({
        width,
        height,
        destination,
        opa::domain::ResolveSidebarPresentation(preference, width),
    });
}

void TestSharedSidebarBreakpoints() {
    using opa::domain::SidebarPresentationPreference;
    const SidebarPresentationPreference expanded;

    const auto at799 = LayoutAt(799, 680, expanded);
    Require(at799.compact, "799 must force the compact Navigation Sidebar");
    Require(at799.sidebarWidth == 64, "compact geometry must remain 64 points");
    Require(!at799.dividerVisible, "forced Compact must disable the divider");

    const auto at800 = LayoutAt(800, 680, expanded);
    Require(!at800.compact, "800 must restore the saved Expanded form");
    Require(at800.sidebarWidth == 216, "800 must use the regular default");

    const auto at1120 = LayoutAt(1120, 720, expanded);
    Require(at1120.sidebarWidth == 240, "1120 must use the wide default");
}

void TestUserPreferenceGeometry() {
    using opa::domain::SidebarForm;
    using opa::domain::SidebarPresentationPreference;
    const auto minimum = LayoutAt(
        1120,
        720,
        SidebarPresentationPreference{SidebarForm::Expanded, 200});
    const auto maximum = LayoutAt(
        1120,
        720,
        SidebarPresentationPreference{SidebarForm::Expanded, 300});
    const auto compact = LayoutAt(
        1120,
        720,
        SidebarPresentationPreference{SidebarForm::Compact, 275});

    Require(minimum.sidebarWidth == 200, "minimum Expanded width must survive");
    Require(maximum.sidebarWidth == 300, "maximum Expanded width must survive");
    Require(compact.sidebarWidth == 64, "explicit Compact must keep the icon rail");
    Require(compact.readingWidth <= 880, "reading content must have a maximum width");
}

void TestResponsiveContentBounds() {
    using opa::management::ManagementDestination;
    const auto minimum = LayoutAt(640, 480, {});
    Require(minimum.pageWidth > 0, "minimum frame must retain a page region");
    Require(minimum.readingInset >= 24, "minimum frame must retain page margins");
    Require(minimum.stackSettingRows, "minimum frame must stack setting rows");

    const auto overview = LayoutAt(960, 680, {});
    Require(
        overview.minimumDocumentHeight <= overview.pageViewportHeight,
        "default Overview must not require scrolling");

    const auto automatic = LayoutAt(
        640,
        480,
        {},
        ManagementDestination::AutomaticUnlock);
    Require(
        automatic.minimumDocumentHeight > automatic.pageViewportHeight,
        "minimum Automatic Unlock page must expose a scroll extent");

    const auto wide = LayoutAt(1440, 900, {});
    Require(wide.readingWidth == 880, "wide forms must stop growing at 880 points");
    Require(wide.readingInset > 24, "wide frames must center the reading column");
}

}  // namespace

int main() {
    TestSharedSidebarBreakpoints();
    TestUserPreferenceGeometry();
    TestResponsiveContentBounds();
    std::cout << "macOS management layout tests passed.\n";
    return 0;
}
