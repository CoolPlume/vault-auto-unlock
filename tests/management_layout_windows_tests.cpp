#include "platform/windows/management_layout_windows.h"

#include "domain/settings.h"
#include "management/presentation_model.h"

#include <cstdlib>
#include <iostream>
#include <string_view>

namespace
{

void Require(const bool condition, const std::string_view message)
{
    if (!condition)
    {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}

opa::windows::WindowsManagementLayout LayoutAt(
    const int width, const opa::domain::SidebarPresentationPreference preference,
    const opa::management::ManagementDestination destination =
        opa::management::ManagementDestination::Overview)
{
    const opa::domain::SidebarPresentationState sidebar =
        opa::domain::ResolveSidebarPresentation(preference, width);
    return opa::windows::ResolveWindowsManagementLayout({
        width,
        680,
        destination,
        sidebar,
    });
}

void TestSharedBreakpoints()
{
    using opa::domain::SidebarPresentationPreference;
    const SidebarPresentationPreference expanded;

    const auto at799 = LayoutAt(799, expanded);
    Require(at799.sidebar.width == 64, "799 must force the compact rail");
    Require(!at799.dividerVisible, "forced compact must hide the divider");

    const auto at800 = LayoutAt(800, expanded);
    Require(at800.sidebar.width == 216, "800 must use the regular default");
    Require(at800.dividerVisible, "expanded form must expose the divider");

    const auto at1119 = LayoutAt(1119, expanded);
    Require(at1119.sidebar.width == 216, "1119 must keep the regular default");

    const auto at1120 = LayoutAt(1120, expanded);
    Require(at1120.sidebar.width == 240, "1120 must use the wide default");
}

void TestUserWidthsAndCompactForm()
{
    using opa::domain::SidebarForm;
    using opa::domain::SidebarPresentationPreference;
    using opa::domain::SidebarPresentationState;
    using opa::management::ManagementDestination;
    const auto minimum = LayoutAt(
        1120, SidebarPresentationPreference{SidebarForm::Expanded, 200});
    Require(minimum.sidebar.width == 200, "minimum expanded width must survive");
    const auto maximum = LayoutAt(
        1120, SidebarPresentationPreference{SidebarForm::Expanded, 300});
    Require(maximum.sidebar.width == 300, "maximum expanded width must survive");
    const auto compact = LayoutAt(
        1120, SidebarPresentationPreference{SidebarForm::Compact, 275});
    Require(compact.sidebar.width == 64, "explicit compact must use the icon rail");
    Require(!compact.dividerVisible, "compact form must not expose a divider");

    SidebarPresentationState defensive;
    defensive.effectiveForm = SidebarForm::Expanded;
    defensive.effectiveWidth = 500;
    const auto clamped = opa::windows::ResolveWindowsManagementLayout({
        1120,
        680,
        ManagementDestination::Overview,
        defensive,
    });
    Require(clamped.sidebar.width == 300,
            "layout must defensively clamp an invalid expanded width");
}

void TestStableRegions()
{
    using opa::domain::SidebarPresentationPreference;
    using opa::management::ManagementDestination;
    for (const ManagementDestination destination : {
             ManagementDestination::Overview,
             ManagementDestination::AutomaticUnlock,
             ManagementDestination::ResidentMode,
             ManagementDestination::Diagnostics,
         })
    {
        const auto layout = LayoutAt(640, SidebarPresentationPreference{},
                                     destination);
        Require(layout.pageHost.right() == layout.draftBar.right(),
                "page host and draft bar must share the right edge");
        Require(layout.pageHost.bottom() == layout.draftBar.y,
                "page host must end exactly where the draft bar begins");
        Require(layout.readingContent.right() <= layout.pageHost.right(),
                "reading content must stay inside the page host");
        Require(layout.sidebar.right() == layout.pageHost.x,
                "sidebar and page host must be adjacent");
        Require(layout.scrollExtent > 0, "every destination needs a scroll extent");
    }
}

} // namespace

int main()
{
    TestSharedBreakpoints();
    TestUserWidthsAndCompactForm();
    TestStableRegions();
    std::cout << "Windows management layout tests passed.\n";
    return 0;
}
