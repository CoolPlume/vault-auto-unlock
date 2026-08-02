#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include <shellapi.h>
#include <windowsx.h>

#include "platform/windows/resident_surface_windows.h"

#include "platform/windows/resources.h"

#include <algorithm>
#include <cwchar>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#pragma comment(lib, "shell32.lib")

namespace opa::windows
{
namespace
{

constexpr wchar_t kWindowClassName[] = L"VaultAutoUnlock.ResidentSurface.v1";
constexpr wchar_t kTaskbarListenerClassName[] = L"VaultAutoUnlock.TaskbarListener.v1";

constexpr UINT kCallbackMessage = WM_APP + 1;
constexpr UINT kIconId = 1;

enum MenuCommand : UINT
{
    MenuOpenManagementWindow = 1,
    MenuUnlockNow,
    MenuDirectQuit,
};

[[nodiscard]] std::wstring LoadResourceString(const HINSTANCE instance,
                                              const UINT identifier)
{
    wchar_t buffer[256] = {};
    const int length =
        LoadStringW(instance, identifier, buffer, static_cast<int>(std::size(buffer)));
    return length > 0 ? std::wstring(buffer, static_cast<std::size_t>(length))
                      : std::wstring{};
}

template <std::size_t Size>
void CopyNotificationText(wchar_t (&destination)[Size],
                          std::wstring_view value) noexcept;

struct ResidentSurfaceState final : std::enable_shared_from_this<ResidentSurfaceState>
{
    explicit ResidentSurfaceState(ResidentSurfaceActions value)
        : actions(std::move(value)), instance(GetModuleHandleW(nullptr)),
          applicationName(LoadResourceString(instance, IDS_BOOTSTRAP_WINDOW_TITLE)),
          openManagementWindow(
              LoadResourceString(instance, IDS_RESIDENT_OPEN_MANAGEMENT)),
          unlockNow(LoadResourceString(instance, IDS_RESIDENT_UNLOCK_NOW)),
          lastResultPrefix(
              LoadResourceString(instance, IDS_RESIDENT_LAST_RESULT_PREFIX)),
          noLastResult(LoadResourceString(instance, IDS_RESIDENT_NO_LAST_RESULT)),
          directQuit(LoadResourceString(instance, IDS_RESIDENT_DIRECT_QUIT)),
          taskbarCreated(RegisterWindowMessageW(L"TaskbarCreated"))
    {
    }

    ResidentSurfaceActions actions;
    HINSTANCE instance = nullptr;
    std::wstring applicationName;
    std::wstring openManagementWindow;
    std::wstring unlockNow;
    std::wstring lastResultPrefix;
    std::wstring noLastResult;
    std::wstring directQuit;
    UINT taskbarCreated = 0;
    HWND window = nullptr;
    HWND taskbarListener = nullptr;
    DWORD ownerThreadId = 0;
    bool requestedVisible = false;
    bool iconAdded = false;
    bool version4 = false;
    bool unlockEnabled = false;
    std::wstring lastResult;
};

LRESULT CALLBACK ResidentSurfaceWindowProc(HWND window, UINT message, WPARAM wParam,
                                           LPARAM lParam) noexcept;
LRESULT CALLBACK TaskbarListenerWindowProc(HWND window, UINT message, WPARAM wParam,
                                           LPARAM lParam) noexcept;

[[nodiscard]] bool EnsureWindowClass(const HINSTANCE instance, const wchar_t* className,
                                     const WNDPROC windowProc) noexcept
{
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.hInstance = instance;
    windowClass.lpfnWndProc = windowProc;
    windowClass.lpszClassName = className;
    if (RegisterClassExW(&windowClass) != 0)
    {
        return true;
    }
    if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
    {
        return false;
    }

    WNDCLASSEXW existing{};
    existing.cbSize = sizeof(existing);
    return GetClassInfoExW(instance, className, &existing) != FALSE &&
           existing.lpfnWndProc == windowProc;
}

[[nodiscard]] NOTIFYICONDATAW IconData(const ResidentSurfaceState& state) noexcept
{
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = state.window;
    data.uID = kIconId;
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    data.uCallbackMessage = kCallbackMessage;
    data.hIcon = LoadIconW(state.instance, MAKEINTRESOURCEW(IDI_APP_ICON));
    CopyNotificationText(data.szTip, state.applicationName);
    return data;
}

[[nodiscard]] bool AddIcon(ResidentSurfaceState& state) noexcept
{
    if (state.window == nullptr || !state.requestedVisible || state.iconAdded)
    {
        return state.iconAdded;
    }

    NOTIFYICONDATAW data = IconData(state);
    if (data.hIcon == nullptr || Shell_NotifyIconW(NIM_ADD, &data) == FALSE)
    {
        return false;
    }

    state.iconAdded = true;
    data.uVersion = NOTIFYICON_VERSION_4;
    state.version4 = Shell_NotifyIconW(NIM_SETVERSION, &data) != FALSE;
    return true;
}

void UpdateIcon(ResidentSurfaceState& state) noexcept
{
    if (state.window == nullptr || !state.requestedVisible)
    {
        return;
    }
    if (!state.iconAdded)
    {
        static_cast<void>(AddIcon(state));
        return;
    }

    NOTIFYICONDATAW data = IconData(state);
    if (data.hIcon != nullptr && Shell_NotifyIconW(NIM_MODIFY, &data) != FALSE)
    {
        return;
    }

    state.iconAdded = false;
    state.version4 = false;
    static_cast<void>(AddIcon(state));
}

void DeleteIcon(ResidentSurfaceState& state) noexcept
{
    if (state.window != nullptr && (state.iconAdded || state.requestedVisible))
    {
        NOTIFYICONDATAW data{};
        data.cbSize = sizeof(data);
        data.hWnd = state.window;
        data.uID = kIconId;
        static_cast<void>(Shell_NotifyIconW(NIM_DELETE, &data));
    }
    state.iconAdded = false;
    state.version4 = false;
}

void RestoreNotificationAreaFocus(const ResidentSurfaceState& state) noexcept
{
    if (state.window == nullptr)
    {
        return;
    }
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = state.window;
    data.uID = kIconId;
    static_cast<void>(Shell_NotifyIconW(NIM_SETFOCUS, &data));
}

[[nodiscard]] bool CreateMessageWindows(ResidentSurfaceState& state) noexcept
{
    if (state.window != nullptr && state.taskbarListener != nullptr)
    {
        return true;
    }
    if (state.instance == nullptr ||
        !EnsureWindowClass(state.instance, kWindowClassName,
                           ResidentSurfaceWindowProc) ||
        !EnsureWindowClass(state.instance, kTaskbarListenerClassName,
                           TaskbarListenerWindowProc))
    {
        return false;
    }

    if (state.window == nullptr)
    {
        const HWND window =
            CreateWindowExW(0, kWindowClassName, state.applicationName.c_str(), 0, 0, 0,
                            0, 0, HWND_MESSAGE, nullptr, state.instance, &state);
        if (window == nullptr)
        {
            return false;
        }
        state.window = window;
        state.ownerThreadId = GetCurrentThreadId();
    }

    if (state.taskbarListener == nullptr)
    {
        const HWND listener =
            CreateWindowExW(WS_EX_TOOLWINDOW, kTaskbarListenerClassName, L"", WS_POPUP,
                            0, 0, 0, 0, nullptr, nullptr, state.instance, &state);
        if (listener == nullptr)
        {
            return false;
        }
        state.taskbarListener = listener;
    }
    return true;
}

[[nodiscard]] std::wstring FromUtf8(const std::string_view value)
{
    if (value.empty())
    {
        return {};
    }
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                                         static_cast<int>(value.size()), nullptr, 0);
    if (size <= 0)
    {
        return {};
    }
    std::wstring converted(static_cast<std::size_t>(size), L'\0');
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                            static_cast<int>(value.size()), converted.data(),
                            size) != size)
    {
        return {};
    }
    return converted;
}

template <std::size_t Size>
void CopyNotificationText(wchar_t (&destination)[Size],
                          const std::wstring_view value) noexcept
{
    static_assert(Size > 0);
    const std::size_t count = std::min(value.size(), Size - 1);
    if (count != 0)
    {
        std::wmemcpy(destination, value.data(), count);
    }
    destination[count] = L'\0';
}

[[nodiscard]] POINT MenuLocation(const ResidentSurfaceState& state,
                                 const WPARAM callbackWParam) noexcept
{
    POINT point{};
    if (state.version4)
    {
        point.x = GET_X_LPARAM(callbackWParam);
        point.y = GET_Y_LPARAM(callbackWParam);
        if (point.x != -1 || point.y != -1)
        {
            return point;
        }

        NOTIFYICONIDENTIFIER identifier{};
        identifier.cbSize = sizeof(identifier);
        identifier.hWnd = state.window;
        identifier.uID = kIconId;
        RECT bounds{};
        if (SUCCEEDED(Shell_NotifyIconGetRect(&identifier, &bounds)))
        {
            point.x = (bounds.left + bounds.right) / 2;
            point.y = (bounds.top + bounds.bottom) / 2;
            return point;
        }
    }
    static_cast<void>(GetCursorPos(&point));
    return point;
}

void Invoke(const std::function<void()>& action)
{
    if (action)
    {
        action();
    }
}

void ShowMenu(const std::shared_ptr<ResidentSurfaceState>& state,
              const WPARAM callbackWParam)
{
    Invoke(state->actions.refresh);
    if (!state->requestedVisible || !state->iconAdded || state->window == nullptr)
    {
        return;
    }

    const HMENU menu = CreatePopupMenu();
    if (menu == nullptr)
    {
        return;
    }

    const UINT openFlags =
        state->actions.openManagementWindow ? MF_STRING : MF_STRING | MF_GRAYED;
    const UINT unlockFlags = state->unlockEnabled && state->actions.unlockNow
                                 ? MF_STRING
                                 : MF_STRING | MF_GRAYED;
    const UINT quitFlags =
        state->actions.directQuit ? MF_STRING : MF_STRING | MF_GRAYED;
    std::wstring lastResult = state->lastResultPrefix;
    lastResult += state->lastResult.empty() ? state->noLastResult : state->lastResult;

    const bool populated =
        AppendMenuW(menu, openFlags, MenuOpenManagementWindow,
                    state->openManagementWindow.c_str()) != FALSE &&
        AppendMenuW(menu, unlockFlags, MenuUnlockNow, state->unlockNow.c_str()) !=
            FALSE &&
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr) != FALSE &&
        AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, lastResult.c_str()) != FALSE &&
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr) != FALSE &&
        AppendMenuW(menu, quitFlags, MenuDirectQuit, state->directQuit.c_str()) !=
            FALSE;
    if (!populated)
    {
        DestroyMenu(menu);
        return;
    }

    const HWND callbackWindow = state->window;
    const HWND menuOwner =
        state->taskbarListener != nullptr ? state->taskbarListener : callbackWindow;
    const POINT point = MenuLocation(*state, callbackWParam);
    static_cast<void>(SetForegroundWindow(menuOwner));
    const UINT command =
        TrackPopupMenuEx(menu,
                         TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_LEFTALIGN |
                             TPM_RETURNCMD | TPM_NONOTIFY,
                         point.x, point.y, menuOwner, nullptr);
    DestroyMenu(menu);
    if (IsWindow(menuOwner) != FALSE)
    {
        static_cast<void>(PostMessageW(menuOwner, WM_NULL, 0, 0));
    }
    RestoreNotificationAreaFocus(*state);

    switch (command)
    {
    case MenuOpenManagementWindow:
        Invoke(state->actions.openManagementWindow);
        return;
    case MenuUnlockNow:
        if (state->unlockEnabled)
        {
            Invoke(state->actions.unlockNow);
        }
        return;
    case MenuDirectQuit:
        Invoke(state->actions.directQuit);
        return;
    default:
        return;
    }
}

[[nodiscard]] std::shared_ptr<ResidentSurfaceState> StateForWindow(
    const HWND window) noexcept
{
    auto* state = reinterpret_cast<ResidentSurfaceState*>(
        GetWindowLongPtrW(window, GWLP_USERDATA));
    return state != nullptr ? state->weak_from_this().lock() : nullptr;
}

[[nodiscard]] bool IsOwnIconCallback(const ResidentSurfaceState& state,
                                     const WPARAM wParam, const LPARAM lParam) noexcept
{
    return state.version4 ? static_cast<UINT>(HIWORD(lParam)) == kIconId
                          : static_cast<UINT>(wParam) == kIconId;
}

LRESULT ResidentSurfaceWindowProcImpl(const HWND window, const UINT message,
                                      const WPARAM wParam, const LPARAM lParam)
{
    if (message == WM_NCCREATE)
    {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        auto* state = static_cast<ResidentSurfaceState*>(create->lpCreateParams);
        if (state == nullptr)
        {
            return FALSE;
        }
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
        state->window = window;
    }

    const std::shared_ptr<ResidentSurfaceState> state = StateForWindow(window);
    if (state)
    {
        if (message == state->taskbarCreated && state->taskbarCreated != 0)
        {
            state->iconAdded = false;
            state->version4 = false;
            static_cast<void>(AddIcon(*state));
            return 0;
        }
        if (message == kCallbackMessage)
        {
            if (!IsOwnIconCallback(*state, wParam, lParam))
            {
                return 0;
            }
            const UINT event = static_cast<UINT>(LOWORD(lParam));
            if (event == WM_LBUTTONUP || event == WM_LBUTTONDBLCLK ||
                event == NIN_SELECT || event == NIN_KEYSELECT ||
                event == NIN_BALLOONUSERCLICK)
            {
                RestoreNotificationAreaFocus(*state);
                Invoke(state->actions.openManagementWindow);
                return 0;
            }
            if (event == WM_RBUTTONUP || event == WM_CONTEXTMENU)
            {
                ShowMenu(state, wParam);
                return 0;
            }
            return 0;
        }
        if (message == WM_NCDESTROY)
        {
            SetWindowLongPtrW(window, GWLP_USERDATA, 0);
            if (state->window == window)
            {
                state->window = nullptr;
                state->ownerThreadId = 0;
                state->iconAdded = false;
                state->version4 = false;
            }
        }
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

LRESULT TaskbarListenerWindowProcImpl(const HWND window, const UINT message,
                                      const WPARAM wParam, const LPARAM lParam)
{
    if (message == WM_NCCREATE)
    {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        auto* state = static_cast<ResidentSurfaceState*>(create->lpCreateParams);
        if (state == nullptr)
        {
            return FALSE;
        }
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
        state->taskbarListener = window;
    }

    const std::shared_ptr<ResidentSurfaceState> state = StateForWindow(window);
    if (state)
    {
        if (message == WM_QUERYENDSESSION)
        {
            return TRUE;
        }
        if (message == WM_ENDSESSION)
        {
            if (wParam != FALSE)
            {
                Invoke(state->actions.systemShutdown);
            }
            return 0;
        }
        if (message == state->taskbarCreated && state->taskbarCreated != 0)
        {
            if (state->window != nullptr)
            {
                static_cast<void>(SendMessageW(state->window, message, wParam, lParam));
            }
            return 0;
        }
        if (message == WM_NCDESTROY)
        {
            SetWindowLongPtrW(window, GWLP_USERDATA, 0);
            if (state->taskbarListener == window)
            {
                state->taskbarListener = nullptr;
            }
        }
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

LRESULT CALLBACK ResidentSurfaceWindowProc(const HWND window, const UINT message,
                                           const WPARAM wParam,
                                           const LPARAM lParam) noexcept
{
    try
    {
        return ResidentSurfaceWindowProcImpl(window, message, wParam, lParam);
    }
    catch (...)
    {
        return message == kCallbackMessage
                   ? 0
                   : DefWindowProcW(window, message, wParam, lParam);
    }
}

LRESULT CALLBACK TaskbarListenerWindowProc(const HWND window, const UINT message,
                                           const WPARAM wParam,
                                           const LPARAM lParam) noexcept
{
    try
    {
        return TaskbarListenerWindowProcImpl(window, message, wParam, lParam);
    }
    catch (...)
    {
        return DefWindowProcW(window, message, wParam, lParam);
    }
}

} // namespace

struct WindowsResidentSurface::Impl final
{
    explicit Impl(ResidentSurfaceActions actions)
        : state(std::make_shared<ResidentSurfaceState>(std::move(actions)))
    {
    }

    std::shared_ptr<ResidentSurfaceState> state;
};

WindowsResidentSurface::WindowsResidentSurface(ResidentSurfaceActions actions)
    : impl_(std::make_unique<Impl>(std::move(actions)))
{
}

WindowsResidentSurface::~WindowsResidentSurface()
{
    hide();
}

WindowsResidentSurface::WindowsResidentSurface(
    WindowsResidentSurface&& other) noexcept = default;

WindowsResidentSurface& WindowsResidentSurface::operator=(
    WindowsResidentSurface&& other) noexcept
{
    if (this != &other)
    {
        hide();
        impl_ = std::move(other.impl_);
    }
    return *this;
}

void WindowsResidentSurface::show()
{
    if (!impl_)
    {
        return;
    }
    const std::shared_ptr<ResidentSurfaceState> state = impl_->state;
    if (state->requestedVisible && state->iconAdded)
    {
        return;
    }

    state->requestedVisible = true;
    if (!CreateMessageWindows(*state))
    {
        state->requestedVisible = false;
        return;
    }
    if (!AddIcon(*state))
    {
        return;
    }

    Invoke(state->actions.refresh);
}

void WindowsResidentSurface::update(const ResidentSurfacePresentation& presentation)
{
    if (!impl_)
    {
        return;
    }
    const std::shared_ptr<ResidentSurfaceState> state = impl_->state;
    if (!state->requestedVisible)
    {
        return;
    }
    state->unlockEnabled = presentation.unlockEnabled;
    state->lastResult = FromUtf8(presentation.lastResult);
    UpdateIcon(*state);
}

void WindowsResidentSurface::notify(std::string title, std::string message,
                                    const bool warning)
{
    if (!impl_)
    {
        return;
    }
    const std::shared_ptr<ResidentSurfaceState> state = impl_->state;
    if (!state->requestedVisible || !state->iconAdded || state->window == nullptr)
    {
        return;
    }

    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = state->window;
    data.uID = kIconId;
    data.uFlags = NIF_INFO;
    data.dwInfoFlags =
        (warning ? NIIF_WARNING : NIIF_INFO) | NIIF_RESPECT_QUIET_TIME | NIIF_NOSOUND;
    const std::wstring wideTitle = FromUtf8(title);
    const std::wstring wideMessage = FromUtf8(message);
    CopyNotificationText(data.szInfoTitle, wideTitle);
    CopyNotificationText(data.szInfo, wideMessage);
    static_cast<void>(Shell_NotifyIconW(NIM_MODIFY, &data));
}

void WindowsResidentSurface::hide() noexcept
{
    if (!impl_)
    {
        return;
    }
    const std::shared_ptr<ResidentSurfaceState> state = impl_->state;
    state->requestedVisible = false;
    DeleteIcon(*state);
    if (state->ownerThreadId == GetCurrentThreadId())
    {
        if (state->taskbarListener != nullptr)
        {
            const HWND listener = state->taskbarListener;
            static_cast<void>(DestroyWindow(listener));
        }
        if (state->window != nullptr)
        {
            const HWND window = state->window;
            static_cast<void>(DestroyWindow(window));
        }
    }
}

bool WindowsResidentSurface::visible() const noexcept
{
    return impl_ && impl_->state->requestedVisible && impl_->state->iconAdded;
}

} // namespace opa::windows
