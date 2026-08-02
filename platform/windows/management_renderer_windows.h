#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include <memory>
#include <string_view>

namespace opa::windows
{

struct ManagementWindowVisualState
{
    int sidebarWidth = 216;
    int draftTop = 0;
    bool compactSidebar = false;
    bool highContrast = false;
    bool solidFallback = false;
};

class ManagementWindowRenderer final
{
  public:
    ManagementWindowRenderer();
    ~ManagementWindowRenderer();

    ManagementWindowRenderer(const ManagementWindowRenderer&) = delete;
    ManagementWindowRenderer& operator=(const ManagementWindowRenderer&) = delete;

    void discardDeviceResources() noexcept;

    [[nodiscard]] bool paintWindow(HWND window,
                                   const ManagementWindowVisualState& state);
    [[nodiscard]] bool paintPageHost(HWND pageHost, int contentLeft,
                                     int contentTop, int contentWidth,
                                     std::wstring_view title,
                                     std::wstring_view subtitle,
                                     const ManagementWindowVisualState& state);
    [[nodiscard]] bool drawNavigationItem(const DRAWITEMSTRUCT& item,
                                          wchar_t glyph,
                                          std::wstring_view label, bool selected,
                                          bool compact,
                                          const ManagementWindowVisualState& state);
    [[nodiscard]] bool drawDivider(const DRAWITEMSTRUCT& item, bool active,
                                   const ManagementWindowVisualState& state);
    [[nodiscard]] bool paintDivider(HWND divider, bool active,
                                    const ManagementWindowVisualState& state);

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace opa::windows
