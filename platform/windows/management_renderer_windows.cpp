#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "platform/windows/management_renderer_windows.h"

#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")

namespace opa::windows
{
namespace
{

using Microsoft::WRL::ComPtr;

[[nodiscard]] D2D1_COLOR_F ColorFromSystem(const int index,
                                           const float alpha = 1.0F) noexcept
{
    const COLORREF value = GetSysColor(index);
    return D2D1::ColorF(static_cast<float>(GetRValue(value)) / 255.0F,
                        static_cast<float>(GetGValue(value)) / 255.0F,
                        static_cast<float>(GetBValue(value)) / 255.0F, alpha);
}

[[nodiscard]] bool IsDarkSurface() noexcept
{
    DWORD appsUseLightTheme = 1;
    DWORD size = sizeof(appsUseLightTheme);
    if (RegGetValueW(HKEY_CURRENT_USER,
                     L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr,
                     &appsUseLightTheme, &size) == ERROR_SUCCESS)
    {
        return appsUseLightTheme == 0;
    }
    const COLORREF value = GetSysColor(COLOR_WINDOW);
    const float luminance = 0.2126F * static_cast<float>(GetRValue(value)) +
                            0.7152F * static_cast<float>(GetGValue(value)) +
                            0.0722F * static_cast<float>(GetBValue(value));
    return luminance < 128.0F;
}

[[nodiscard]] D2D1_COLOR_F Teal(const bool dark, const float alpha = 1.0F) noexcept
{
    return dark ? D2D1::ColorF(0.24F, 0.78F, 0.75F, alpha)
                : D2D1::ColorF(0.04F, 0.49F, 0.48F, alpha);
}

[[nodiscard]] D2D1_RECT_F ToRect(const RECT& value) noexcept
{
    return D2D1::RectF(static_cast<float>(value.left),
                       static_cast<float>(value.top),
                       static_cast<float>(value.right),
                       static_cast<float>(value.bottom));
}

[[nodiscard]] bool IsGdiRendererForced() noexcept
{
    wchar_t value[2]{};
    return GetEnvironmentVariableW(L"OPA_FORCE_GDI_RENDERER", value,
                                   static_cast<DWORD>(std::size(value))) > 0;
}

} // namespace

class ManagementWindowRenderer::Impl final
{
  public:
    [[nodiscard]] bool paintWindow(HWND window,
                                   const ManagementWindowVisualState& state)
    {
        PAINTSTRUCT paint{};
        const HDC deviceContext = BeginPaint(window, &paint);
        if (deviceContext == nullptr)
        {
            return false;
        }

        if (IsGdiRendererForced())
        {
            EndPaint(window, &paint);
            return false;
        }

        const bool ready = ensureWindowTarget(window);
        if (!ready)
        {
            EndPaint(window, &paint);
            return false;
        }

        RECT client{};
        GetClientRect(window, &client);
        const bool dark = IsDarkSurface();
        const D2D1_COLOR_F content =
            state.highContrast ? ColorFromSystem(COLOR_WINDOW)
                               : (dark ? D2D1::ColorF(0.075F, 0.085F, 0.09F)
                                       : D2D1::ColorF(0.965F, 0.975F, 0.975F));
        const D2D1_COLOR_F structural =
            state.highContrast
                ? ColorFromSystem(COLOR_BTNFACE)
                : (dark ? D2D1::ColorF(0.055F, 0.16F, 0.17F, 0.78F)
                        : D2D1::ColorF(0.83F, 0.93F, 0.92F, 0.76F));
        const D2D1_COLOR_F draft =
            state.highContrast
                ? ColorFromSystem(COLOR_BTNFACE)
                : (dark ? D2D1::ColorF(0.10F, 0.115F, 0.12F, 0.98F)
                        : D2D1::ColorF(0.985F, 0.99F, 0.99F, 0.98F));
        const D2D1_COLOR_F border = state.highContrast
                                        ? ColorFromSystem(COLOR_WINDOWTEXT)
                                        : Teal(dark, 0.28F);

        ComPtr<ID2D1SolidColorBrush> brush;
        if (FAILED(windowTarget_->CreateSolidColorBrush(
                content, brush.GetAddressOf())) ||
            brush == nullptr)
        {
            windowTarget_.Reset();
            windowHandle_ = nullptr;
            EndPaint(window, &paint);
            return false;
        }
        windowTarget_->BeginDraw();
        windowTarget_->SetTransform(D2D1::Matrix3x2F::Identity());
        const bool revealBackdrop =
            !state.highContrast && !state.solidFallback;
        windowTarget_->Clear(
            revealBackdrop ? D2D1::ColorF(0.0F, 0.0F, 0.0F, 0.0F)
                           : content);

        brush->SetColor(content);
        windowTarget_->FillRectangle(
            D2D1::RectF(static_cast<float>(state.sidebarWidth), 0.0F,
                        static_cast<float>(client.right),
                        static_cast<float>(state.draftTop)),
            brush.Get());

        brush->SetColor(structural);
        windowTarget_->FillRectangle(
            D2D1::RectF(0.0F, 0.0F, static_cast<float>(state.sidebarWidth),
                        static_cast<float>(client.bottom)),
            brush.Get());

        brush->SetColor(draft);
        windowTarget_->FillRectangle(
            D2D1::RectF(static_cast<float>(state.sidebarWidth),
                        static_cast<float>(state.draftTop),
                        static_cast<float>(client.right),
                        static_cast<float>(client.bottom)),
            brush.Get());

        brush->SetColor(border);
        windowTarget_->DrawLine(
            D2D1::Point2F(static_cast<float>(state.sidebarWidth) - 0.5F, 0.0F),
            D2D1::Point2F(static_cast<float>(state.sidebarWidth) - 0.5F,
                          static_cast<float>(client.bottom)),
            brush.Get(), state.highContrast ? 2.0F : 1.0F);
        windowTarget_->DrawLine(
            D2D1::Point2F(static_cast<float>(state.sidebarWidth),
                          static_cast<float>(state.draftTop) + 0.5F),
            D2D1::Point2F(static_cast<float>(client.right),
                          static_cast<float>(state.draftTop) + 0.5F),
            brush.Get(), state.highContrast ? 2.0F : 1.0F);

        const HRESULT result = windowTarget_->EndDraw();
        EndPaint(window, &paint);
        if (FAILED(result))
        {
            windowTarget_.Reset();
            windowHandle_ = nullptr;
            return false;
        }
        return SUCCEEDED(result);
    }

    [[nodiscard]] bool paintPageHost(HWND pageHost, const int contentLeft,
                                     const int contentTop,
                                     const int contentWidth,
                                     const std::wstring_view title,
                                     const std::wstring_view subtitle,
                                     const ManagementWindowVisualState& state)
    {
        PAINTSTRUCT paint{};
        const HDC deviceContext = BeginPaint(pageHost, &paint);
        if (deviceContext == nullptr)
        {
            return false;
        }
        if (IsGdiRendererForced())
        {
            EndPaint(pageHost, &paint);
            return false;
        }
        RECT client{};
        GetClientRect(pageHost, &client);
        const UINT dpi = (std::max)(96U, GetDpiForWindow(pageHost));
        if (!bindDcTarget(deviceContext, client) || !ensureTextFormats(dpi))
        {
            EndPaint(pageHost, &paint);
            return false;
        }

        const bool dark = IsDarkSurface();
        const D2D1_COLOR_F background =
            state.highContrast ? ColorFromSystem(COLOR_WINDOW)
                               : (dark ? D2D1::ColorF(0.075F, 0.085F, 0.09F)
                                       : D2D1::ColorF(0.965F, 0.975F, 0.975F));
        const D2D1_COLOR_F primary =
            state.highContrast ? ColorFromSystem(COLOR_WINDOWTEXT)
                               : (dark ? D2D1::ColorF(0.94F, 0.96F, 0.96F)
                                       : D2D1::ColorF(0.08F, 0.12F, 0.13F));
        const D2D1_COLOR_F secondary =
            state.highContrast ? ColorFromSystem(COLOR_WINDOWTEXT)
                               : (dark ? D2D1::ColorF(0.68F, 0.73F, 0.74F)
                                       : D2D1::ColorF(0.32F, 0.38F, 0.39F));

        ComPtr<ID2D1SolidColorBrush> brush;
        if (FAILED(dcTarget_->CreateSolidColorBrush(
                primary, brush.GetAddressOf())) ||
            brush == nullptr)
        {
            dcTarget_.Reset();
            EndPaint(pageHost, &paint);
            return false;
        }
        dcTarget_->BeginDraw();
        dcTarget_->Clear(background);

        const float left = static_cast<float>((std::max)(0, contentLeft));
        const float right = left + static_cast<float>((std::max)(1, contentWidth));
        brush->SetColor(primary);
        const float top = static_cast<float>(contentTop);
        const float scale = static_cast<float>(dpi) / 96.0F;
        dcTarget_->DrawTextW(title.data(), static_cast<UINT32>(title.size()),
                             titleFormat_.Get(),
                             D2D1::RectF(left, top + 18.0F * scale, right,
                                         top + 54.0F * scale),
                             brush.Get(),
                             D2D1_DRAW_TEXT_OPTIONS_CLIP);
        brush->SetColor(secondary);
        dcTarget_->DrawTextW(subtitle.data(), static_cast<UINT32>(subtitle.size()),
                             bodyFormat_.Get(),
                             D2D1::RectF(left, top + 58.0F * scale, right,
                                         top + 92.0F * scale),
                             brush.Get(),
                             D2D1_DRAW_TEXT_OPTIONS_CLIP);

        const HRESULT result = dcTarget_->EndDraw();
        EndPaint(pageHost, &paint);
        if (FAILED(result))
        {
            dcTarget_.Reset();
            return false;
        }
        return SUCCEEDED(result);
    }

    [[nodiscard]] bool drawNavigationItem(
        const DRAWITEMSTRUCT& item, const wchar_t glyph,
        const std::wstring_view label, const bool selected, const bool compact,
        const ManagementWindowVisualState& state)
    {
        if (IsGdiRendererForced())
        {
            return false;
        }
        if (!bindDcTarget(item.hDC, item.rcItem))
        {
            return false;
        }
        const UINT dpi = (std::max)(96U, GetDpiForWindow(item.hwndItem));
        if (!ensureTextFormats(dpi))
        {
            return false;
        }
        const float scale = static_cast<float>(dpi) / 96.0F;
        const bool dark = IsDarkSurface();
        const bool disabled = (item.itemState & ODS_DISABLED) != 0;
        const bool pressed = (item.itemState & ODS_SELECTED) != 0;
        const D2D1_COLOR_F base =
            state.highContrast
                ? ColorFromSystem(COLOR_BTNFACE)
                : (dark ? D2D1::ColorF(0.055F, 0.16F, 0.17F)
                        : D2D1::ColorF(0.83F, 0.93F, 0.92F));
        const D2D1_COLOR_F background =
            state.highContrast
                ? (selected ? ColorFromSystem(COLOR_HIGHLIGHT)
                            : ColorFromSystem(COLOR_BTNFACE))
                : (selected ? Teal(dark, pressed ? 0.34F : 0.22F)
                            : (pressed ? Teal(dark, 0.13F) : base));
        const D2D1_COLOR_F foreground =
            state.highContrast
                ? ColorFromSystem(selected ? COLOR_HIGHLIGHTTEXT : COLOR_BTNTEXT)
                : (disabled ? (dark ? D2D1::ColorF(0.42F, 0.46F, 0.47F)
                                    : D2D1::ColorF(0.55F, 0.58F, 0.58F))
                            : (selected ? Teal(dark)
                                        : (dark ? D2D1::ColorF(0.90F, 0.93F, 0.93F)
                                                : D2D1::ColorF(0.10F, 0.16F, 0.17F))));

        ComPtr<ID2D1SolidColorBrush> brush;
        if (FAILED(dcTarget_->CreateSolidColorBrush(
                foreground, brush.GetAddressOf())) ||
            brush == nullptr)
        {
            dcTarget_.Reset();
            return false;
        }
        dcTarget_->BeginDraw();
        dcTarget_->Clear(base);
        if (selected || pressed || state.highContrast)
        {
            brush->SetColor(background);
            const D2D1_RECT_F bounds = ToRect(item.rcItem);
            dcTarget_->FillRoundedRectangle(
                D2D1::RoundedRect(
                    D2D1::RectF(bounds.left + 2.0F * scale,
                                bounds.top + 2.0F * scale,
                                bounds.right - 2.0F * scale,
                                bounds.bottom - 2.0F * scale),
                    6.0F * scale, 6.0F * scale),
                brush.Get());
        }

        brush->SetColor(foreground);
        const std::array<wchar_t, 1> glyphText{glyph};
        const D2D1_RECT_F bounds = ToRect(item.rcItem);
        const float glyphLeft =
            compact ? bounds.left : bounds.left + 9.0F * scale;
        const float glyphRight =
            compact ? bounds.right : bounds.left + 41.0F * scale;
        dcTarget_->DrawTextW(glyphText.data(), 1, iconFormat_.Get(),
                             D2D1::RectF(glyphLeft, bounds.top, glyphRight,
                                         bounds.bottom),
                             brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        if (!compact)
        {
            dcTarget_->DrawTextW(
                label.data(), static_cast<UINT32>(label.size()), bodyFormat_.Get(),
                D2D1::RectF(bounds.left + 48.0F * scale, bounds.top,
                            bounds.right - 8.0F * scale, bounds.bottom),
                brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }
        if ((item.itemState & ODS_FOCUS) != 0)
        {
            brush->SetColor(state.highContrast ? ColorFromSystem(COLOR_HIGHLIGHT)
                                               : Teal(dark));
            dcTarget_->DrawRoundedRectangle(
                D2D1::RoundedRect(
                    D2D1::RectF(bounds.left + 3.0F * scale,
                                bounds.top + 3.0F * scale,
                                bounds.right - 3.0F * scale,
                                bounds.bottom - 3.0F * scale),
                    5.0F * scale, 5.0F * scale),
                brush.Get(), 1.5F * scale);
        }

        const HRESULT result = dcTarget_->EndDraw();
        if (FAILED(result))
        {
            dcTarget_.Reset();
            return false;
        }
        return SUCCEEDED(result);
    }

    [[nodiscard]] bool drawDivider(const DRAWITEMSTRUCT& item, const bool active,
                                   const ManagementWindowVisualState& state)
    {
        if (IsGdiRendererForced())
        {
            return false;
        }
        if (!bindDcTarget(item.hDC, item.rcItem))
        {
            return false;
        }
        const bool dark = IsDarkSurface();
        const float scale =
            static_cast<float>((std::max)(96U, GetDpiForWindow(item.hwndItem))) /
            96.0F;
        ComPtr<ID2D1SolidColorBrush> brush;
        const D2D1_COLOR_F base =
            state.highContrast
                ? ColorFromSystem(COLOR_BTNFACE)
                : (dark ? D2D1::ColorF(0.055F, 0.16F, 0.17F)
                        : D2D1::ColorF(0.83F, 0.93F, 0.92F));
        if (FAILED(dcTarget_->CreateSolidColorBrush(
                state.highContrast ? ColorFromSystem(COLOR_WINDOWTEXT)
                                   : Teal(dark, active ? 0.95F : 0.35F),
                brush.GetAddressOf())) ||
            brush == nullptr)
        {
            dcTarget_.Reset();
            return false;
        }
        dcTarget_->BeginDraw();
        dcTarget_->Clear(base);
        const D2D1_RECT_F bounds = ToRect(item.rcItem);
        const float center = std::floor((bounds.left + bounds.right) / 2.0F) + 0.5F;
        dcTarget_->DrawLine(D2D1::Point2F(center, bounds.top + 4.0F * scale),
                            D2D1::Point2F(center, bounds.bottom - 4.0F * scale),
                            brush.Get(), (active ? 2.0F : 1.0F) * scale);
        if ((item.itemState & ODS_FOCUS) != 0)
        {
            dcTarget_->DrawRectangle(
                D2D1::RectF(bounds.left + 1.0F * scale,
                            bounds.top + 1.0F * scale,
                            bounds.right - 1.0F * scale,
                            bounds.bottom - 1.0F * scale),
                brush.Get(), 1.0F * scale);
        }
        const HRESULT result = dcTarget_->EndDraw();
        if (FAILED(result))
        {
            dcTarget_.Reset();
            return false;
        }
        return SUCCEEDED(result);
    }

    void discardDeviceResources() noexcept
    {
        dcTarget_.Reset();
        windowTarget_.Reset();
        windowHandle_ = nullptr;
    }

  private:
    [[nodiscard]] bool ensureFactories()
    {
        if (d2dFactory_ == nullptr)
        {
            if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                                         d2dFactory_.GetAddressOf())))
            {
                return false;
            }
        }
        if (writeFactory_ == nullptr)
        {
            IUnknown* unknown = nullptr;
            const HRESULT result = DWriteCreateFactory(
                DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), &unknown);
            if (FAILED(result) || unknown == nullptr)
            {
                return false;
            }
            writeFactory_.Attach(static_cast<IDWriteFactory*>(unknown));
        }
        return true;
    }

    [[nodiscard]] bool ensureTextFormats(const UINT dpi)
    {
        if (!ensureFactories())
        {
            return false;
        }
        if (titleFormat_ == nullptr || textDpi_ != dpi)
        {
            titleFormat_.Reset();
            bodyFormat_.Reset();
            iconFormat_.Reset();
            const float scale = static_cast<float>(dpi) / 96.0F;
            if (FAILED(writeFactory_->CreateTextFormat(
                    L"Segoe UI Variable Display", nullptr,
                    DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
                    DWRITE_FONT_STRETCH_NORMAL, 22.0F * scale, L"zh-CN",
                    titleFormat_.GetAddressOf())) ||
                FAILED(writeFactory_->CreateTextFormat(
                    L"Segoe UI Variable Text", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                    DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                    14.0F * scale,
                    L"zh-CN", bodyFormat_.GetAddressOf())) ||
                FAILED(writeFactory_->CreateTextFormat(
                    L"Segoe Fluent Icons", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                    DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                    16.0F * scale,
                    L"en-US", iconFormat_.GetAddressOf())))
            {
                return false;
            }
            titleFormat_->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            bodyFormat_->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
            bodyFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            iconFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            iconFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            textDpi_ = dpi;
        }
        return true;
    }

    [[nodiscard]] bool ensureWindowTarget(HWND window)
    {
        if (!ensureFactories())
        {
            return false;
        }
        RECT client{};
        GetClientRect(window, &client);
        const D2D1_SIZE_U size = D2D1::SizeU(
            static_cast<UINT32>((std::max)(1L, client.right - client.left)),
            static_cast<UINT32>((std::max)(1L, client.bottom - client.top)));
        if (windowTarget_ == nullptr || windowHandle_ != window)
        {
            windowTarget_.Reset();
            if (FAILED(d2dFactory_->CreateHwndRenderTarget(
                    D2D1::RenderTargetProperties(
                        D2D1_RENDER_TARGET_TYPE_DEFAULT,
                        D2D1::PixelFormat(DXGI_FORMAT_UNKNOWN,
                                          D2D1_ALPHA_MODE_PREMULTIPLIED)),
                    D2D1::HwndRenderTargetProperties(window, size),
                    windowTarget_.GetAddressOf())))
            {
                return false;
            }
            windowHandle_ = window;
        }
        else if (windowTarget_->GetPixelSize().width != size.width ||
                 windowTarget_->GetPixelSize().height != size.height)
        {
            if (FAILED(windowTarget_->Resize(size)))
            {
                windowTarget_.Reset();
                windowHandle_ = nullptr;
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] bool bindDcTarget(const HDC deviceContext, const RECT& bounds)
    {
        if (deviceContext == nullptr || !ensureFactories())
        {
            return false;
        }
        if (dcTarget_ == nullptr)
        {
            const D2D1_RENDER_TARGET_PROPERTIES properties =
                D2D1::RenderTargetProperties(
                    D2D1_RENDER_TARGET_TYPE_DEFAULT,
                    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                                      D2D1_ALPHA_MODE_PREMULTIPLIED),
                    0.0F, 0.0F, D2D1_RENDER_TARGET_USAGE_GDI_COMPATIBLE);
            if (FAILED(d2dFactory_->CreateDCRenderTarget(
                    &properties, dcTarget_.GetAddressOf())))
            {
                return false;
            }
        }
        return SUCCEEDED(dcTarget_->BindDC(deviceContext, &bounds));
    }

    ComPtr<ID2D1Factory> d2dFactory_;
    ComPtr<IDWriteFactory> writeFactory_;
    ComPtr<ID2D1HwndRenderTarget> windowTarget_;
    ComPtr<ID2D1DCRenderTarget> dcTarget_;
    ComPtr<IDWriteTextFormat> titleFormat_;
    ComPtr<IDWriteTextFormat> bodyFormat_;
    ComPtr<IDWriteTextFormat> iconFormat_;
    UINT textDpi_ = 0;
    HWND windowHandle_ = nullptr;
};

ManagementWindowRenderer::ManagementWindowRenderer()
    : impl_(std::make_unique<Impl>())
{
}

ManagementWindowRenderer::~ManagementWindowRenderer() = default;

void ManagementWindowRenderer::discardDeviceResources() noexcept
{
    impl_->discardDeviceResources();
}

bool ManagementWindowRenderer::paintWindow(
    const HWND window, const ManagementWindowVisualState& state)
{
    return impl_->paintWindow(window, state);
}

bool ManagementWindowRenderer::paintPageHost(
    const HWND pageHost, const int contentLeft, const int contentTop,
    const int contentWidth,
    const std::wstring_view title, const std::wstring_view subtitle,
    const ManagementWindowVisualState& state)
{
    return impl_->paintPageHost(pageHost, contentLeft, contentTop, contentWidth, title,
                                subtitle, state);
}

bool ManagementWindowRenderer::drawNavigationItem(
    const DRAWITEMSTRUCT& item, const wchar_t glyph,
    const std::wstring_view label, const bool selected, const bool compact,
    const ManagementWindowVisualState& state)
{
    return impl_->drawNavigationItem(item, glyph, label, selected, compact, state);
}

bool ManagementWindowRenderer::drawDivider(
    const DRAWITEMSTRUCT& item, const bool active,
    const ManagementWindowVisualState& state)
{
    return impl_->drawDivider(item, active, state);
}

bool ManagementWindowRenderer::paintDivider(
    const HWND divider, const bool active,
    const ManagementWindowVisualState& state)
{
    PAINTSTRUCT paint{};
    const HDC deviceContext = BeginPaint(divider, &paint);
    if (deviceContext == nullptr)
    {
        return false;
    }
    RECT client{};
    GetClientRect(divider, &client);
    DRAWITEMSTRUCT item{};
    item.CtlType = ODT_STATIC;
    item.hwndItem = divider;
    item.hDC = deviceContext;
    item.rcItem = client;
    if (GetFocus() == divider)
    {
        item.itemState |= ODS_FOCUS;
    }
    const bool result = impl_->drawDivider(item, active, state);
    EndPaint(divider, &paint);
    return result;
}

} // namespace opa::windows
