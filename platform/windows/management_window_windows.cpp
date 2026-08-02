#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <ole2.h>
#include <shellapi.h>
#include <UIAutomationClient.h>
#include <UIAutomationCore.h>
#include <UIAutomationCoreApi.h>
#include <uxtheme.h>

#include "application/launch/launch_plan.h"
#include "entrypoints/cli/cli_contract.h"
#include "management/management_session.h"
#include "platform/windows/management_layout_windows.h"
#include "platform/windows/management_operation_host_windows.h"
#include "platform/windows/management_renderer_windows.h"
#include "platform/windows/management_window_windows.h"

#include "platform/windows/application_services_windows.h"
#include "platform/windows/application_windows.h"
#include "platform/windows/resources.h"
#include "platform/windows/settings_windows.h"
#include "platform/windows/startup_windows.h"
#include "platform/windows/unlock_platform_windows.h"
#include "secure_storage.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cwchar>
#include <expected>
#include <filesystem>
#include <initializer_list>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "uxtheme.lib")

namespace opa::windows
{
namespace
{

constexpr wchar_t kWindowClassName[] = L"VaultAutoUnlock.ManagementWindow.v1";
constexpr wchar_t kPageHostClassName[] =
    L"VaultAutoUnlock.ManagementPageHost.v1";
constexpr wchar_t kUiMutexName[] = L"Local\\VaultAutoUnlock-ManagementWindow-v1";
constexpr wchar_t kNavigationSelectedProperty[] =
    L"VaultAutoUnlock.NavigationSelected";
constexpr wchar_t kWindowTitle[] = L"Vault Auto Unlock";

constexpr UINT kMessageShowWindow = WM_APP + 3;
constexpr UINT kMessageTray = WM_APP + 4;
constexpr UINT kMessageStartUnlock = WM_APP + 5;
constexpr UINT kMessageShutdownDrained = WM_APP + 7;

constexpr UINT_PTR kTimerProbe = 1;
constexpr UINT_PTR kTimerStartupUnlock = 2;
constexpr UINT_PTR kTimerSavedFeedback = 3;
constexpr UINT_PTR kTimerSidebarAnimation = 4;
constexpr UINT kTrayIconId = 1;
constexpr std::chrono::seconds kShutdownDeadline{2};

constexpr int kCompactNavigationWidth = opa::domain::kSidebarCompactWidth;
constexpr int kRegularNavigationWidth = opa::domain::kSidebarDefaultExpandedWidth;
constexpr int kDraftBarHeight = 64;

enum ControlId : int
{
    IdBanner = 100,
    IdStatusSummary,
    IdLastResult,
    IdRefresh,
    IdTechnicalToggle,
    IdTechnicalDetails,

    IdPassword,
    IdPasswordConfirm,
    IdShowPassword,
    IdClearPassword,

    IdLoginUnlock,
    IdResidentStartup,
    IdLoginDelay,
    IdUnlockTimeout,

    IdClosePreference,
    IdSaveApply,
    IdUnlockNow,
    IdCancelUnlock,
    IdRepairStartup,
    IdReloadSettings,
    IdOpenFolder,
    IdResetSettings,

    IdNavigationOverview,
    IdNavigationAutomaticUnlock,
    IdNavigationResidentMode,
    IdNavigationDiagnostics,
    IdOverviewAction,
    IdDiscardDraft,
    IdCopyDiagnostics,
    IdPageHost,
    IdSidebarToggle,
    IdSidebarDivider,

    IdTrayOpen = 1000,
    IdTrayUnlock,
    IdTrayExit,
};

struct Controls
{
    HWND sidebarToggle = nullptr;
    HWND sidebarDivider = nullptr;
    HWND productName = nullptr;
    HWND navigationOverview = nullptr;
    HWND navigationAutomaticUnlock = nullptr;
    HWND navigationResidentMode = nullptr;
    HWND navigationDiagnostics = nullptr;
    HWND pageHost = nullptr;
    HWND pageTitle = nullptr;
    HWND pageSubtitle = nullptr;

    HWND banner = nullptr;
    HWND statusGroup = nullptr;
    HWND statusSummary = nullptr;
    HWND loginBehaviorSummary = nullptr;
    HWND credentialSummary = nullptr;
    HWND firstConfiguration = nullptr;
    HWND lastResult = nullptr;
    HWND refresh = nullptr;
    HWND overviewAction = nullptr;
    HWND technicalToggle = nullptr;
    HWND technicalDetails = nullptr;
    HWND diagnosticsSummary = nullptr;
    HWND diagnosticsPaths = nullptr;
    HWND copyDiagnostics = nullptr;

    HWND passwordGroup = nullptr;
    HWND password = nullptr;
    HWND passwordConfirm = nullptr;
    HWND showPassword = nullptr;
    HWND clearPassword = nullptr;
    HWND passwordValidation = nullptr;
    HWND passwordSecurity = nullptr;

    HWND startupGroup = nullptr;
    HWND loginUnlock = nullptr;
    HWND residentStartup = nullptr;
    HWND loginDelay = nullptr;
    HWND loginDelaySpin = nullptr;
    HWND loginDelayValidation = nullptr;
    HWND unlockTimeout = nullptr;
    HWND unlockTimeoutSpin = nullptr;
    HWND unlockTimeoutValidation = nullptr;

    HWND preferencesGroup = nullptr;
    HWND closePreference = nullptr;
    HWND residentSummary = nullptr;

    HWND actionGroup = nullptr;
    HWND draftStatus = nullptr;
    HWND saveApply = nullptr;
    HWND discardDraft = nullptr;
    HWND unlockNow = nullptr;
    HWND cancelUnlock = nullptr;
    HWND repairStartup = nullptr;
    HWND reloadSettings = nullptr;
    HWND openFolder = nullptr;
    HWND resetSettings = nullptr;
};

class NavigationAutomationProvider final : public IRawElementProviderSimple,
                                           public IInvokeProvider,
                                           public ISelectionItemProvider
{
  public:
    explicit NavigationAutomationProvider(const HWND window) noexcept
        : window_(window)
    {
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(const IID& interfaceId,
                                              void** object) override
    {
        if (object == nullptr)
        {
            return E_POINTER;
        }
        *object = nullptr;
        if (interfaceId == __uuidof(IUnknown) ||
            interfaceId == __uuidof(IRawElementProviderSimple))
        {
            *object = static_cast<IRawElementProviderSimple*>(this);
        }
        else if (interfaceId == __uuidof(IInvokeProvider))
        {
            *object = static_cast<IInvokeProvider*>(this);
        }
        else if (interfaceId == __uuidof(ISelectionItemProvider))
        {
            *object = static_cast<ISelectionItemProvider*>(this);
        }
        else
        {
            return E_NOINTERFACE;
        }
        AddRef();
        return S_OK;
    }

    ULONG STDMETHODCALLTYPE AddRef() override
    {
        return ++referenceCount_;
    }

    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG remaining = --referenceCount_;
        if (remaining == 0)
        {
            delete this;
        }
        return remaining;
    }

    HRESULT STDMETHODCALLTYPE get_ProviderOptions(
        ProviderOptions* options) override
    {
        if (options == nullptr)
        {
            return E_POINTER;
        }
        *options = ProviderOptions_ServerSideProvider;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetPatternProvider(const PATTERNID patternId,
                                                 IUnknown** provider) override
    {
        if (provider == nullptr)
        {
            return E_POINTER;
        }
        *provider = nullptr;
        if (patternId == UIA_InvokePatternId)
        {
            return QueryInterface(__uuidof(IInvokeProvider),
                                  reinterpret_cast<void**>(provider));
        }
        if (patternId == UIA_SelectionItemPatternId)
        {
            return QueryInterface(__uuidof(ISelectionItemProvider),
                                  reinterpret_cast<void**>(provider));
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetPropertyValue(const PROPERTYID propertyId,
                                               VARIANT* value) override
    {
        if (value == nullptr)
        {
            return E_POINTER;
        }
        VariantInit(value);
        switch (propertyId)
        {
        case UIA_ControlTypePropertyId:
            value->vt = VT_I4;
            value->lVal = UIA_ButtonControlTypeId;
            break;
        case UIA_NamePropertyId: {
            wchar_t text[128]{};
            GetWindowTextW(window_, text, static_cast<int>(std::size(text)));
            value->vt = VT_BSTR;
            value->bstrVal = SysAllocString(text);
            if (value->bstrVal == nullptr)
            {
                value->vt = VT_EMPTY;
                return E_OUTOFMEMORY;
            }
            break;
        }
        case UIA_AutomationIdPropertyId: {
            const std::wstring id = std::to_wstring(GetDlgCtrlID(window_));
            value->vt = VT_BSTR;
            value->bstrVal = SysAllocString(id.c_str());
            if (value->bstrVal == nullptr)
            {
                value->vt = VT_EMPTY;
                return E_OUTOFMEMORY;
            }
            break;
        }
        case UIA_IsKeyboardFocusablePropertyId:
            value->vt = VT_BOOL;
            value->boolVal = VARIANT_TRUE;
            break;
        case UIA_IsEnabledPropertyId:
            value->vt = VT_BOOL;
            value->boolVal = IsWindowEnabled(window_) ? VARIANT_TRUE
                                                      : VARIANT_FALSE;
            break;
        case UIA_IsControlElementPropertyId:
        case UIA_IsContentElementPropertyId:
            value->vt = VT_BOOL;
            value->boolVal = VARIANT_TRUE;
            break;
        default:
            break;
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(
        IRawElementProviderSimple** provider) override
    {
        if (!IsWindow(window_))
        {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        return UiaHostProviderFromHwnd(window_, provider);
    }

    HRESULT STDMETHODCALLTYPE Invoke() override
    {
        if (!IsWindow(window_))
        {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        if (!IsWindowEnabled(window_))
        {
            return UIA_E_ELEMENTNOTENABLED;
        }
        return PostMessageW(GetParent(window_), WM_COMMAND,
                            MAKEWPARAM(GetDlgCtrlID(window_), BN_CLICKED),
                            reinterpret_cast<LPARAM>(window_))
                   ? S_OK
                   : HRESULT_FROM_WIN32(GetLastError());
    }

    HRESULT STDMETHODCALLTYPE Select() override
    {
        return Invoke();
    }

    HRESULT STDMETHODCALLTYPE AddToSelection() override
    {
        return UIA_E_INVALIDOPERATION;
    }

    HRESULT STDMETHODCALLTYPE RemoveFromSelection() override
    {
        return UIA_E_INVALIDOPERATION;
    }

    HRESULT STDMETHODCALLTYPE get_IsSelected(BOOL* selected) override
    {
        if (selected == nullptr)
        {
            return E_POINTER;
        }
        if (!IsWindow(window_))
        {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        *selected = GetPropW(window_, kNavigationSelectedProperty) != nullptr;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_SelectionContainer(
        IRawElementProviderSimple** provider) override
    {
        if (provider == nullptr)
        {
            return E_POINTER;
        }
        const HWND parent = GetParent(window_);
        if (parent == nullptr)
        {
            *provider = nullptr;
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        return UiaHostProviderFromHwnd(parent, provider);
    }

  private:
    std::atomic<ULONG> referenceCount_{1};
    HWND window_ = nullptr;
};

class DividerAutomationProvider final : public IRawElementProviderSimple,
                                        public IRangeValueProvider
{
  public:
    explicit DividerAutomationProvider(const HWND window) noexcept
        : window_(window)
    {
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(const IID& interfaceId,
                                              void** object) override
    {
        if (object == nullptr)
        {
            return E_POINTER;
        }
        *object = nullptr;
        if (interfaceId == __uuidof(IUnknown) ||
            interfaceId == __uuidof(IRawElementProviderSimple))
        {
            *object = static_cast<IRawElementProviderSimple*>(this);
        }
        else if (interfaceId == __uuidof(IRangeValueProvider))
        {
            *object = static_cast<IRangeValueProvider*>(this);
        }
        else
        {
            return E_NOINTERFACE;
        }
        AddRef();
        return S_OK;
    }

    ULONG STDMETHODCALLTYPE AddRef() override
    {
        return ++referenceCount_;
    }

    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG remaining = --referenceCount_;
        if (remaining == 0)
        {
            delete this;
        }
        return remaining;
    }

    HRESULT STDMETHODCALLTYPE get_ProviderOptions(
        ProviderOptions* options) override
    {
        if (options == nullptr)
        {
            return E_POINTER;
        }
        *options = ProviderOptions_ServerSideProvider;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetPatternProvider(const PATTERNID patternId,
                                                 IUnknown** provider) override
    {
        if (provider == nullptr)
        {
            return E_POINTER;
        }
        *provider = nullptr;
        if (patternId == UIA_RangeValuePatternId)
        {
            return QueryInterface(__uuidof(IRangeValueProvider),
                                  reinterpret_cast<void**>(provider));
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetPropertyValue(const PROPERTYID propertyId,
                                               VARIANT* value) override
    {
        if (value == nullptr)
        {
            return E_POINTER;
        }
        VariantInit(value);
        switch (propertyId)
        {
        case UIA_ControlTypePropertyId:
            value->vt = VT_I4;
            value->lVal = UIA_SliderControlTypeId;
            break;
        case UIA_NamePropertyId: {
            wchar_t text[128]{};
            GetWindowTextW(window_, text, static_cast<int>(std::size(text)));
            value->vt = VT_BSTR;
            value->bstrVal = SysAllocString(text);
            if (value->bstrVal == nullptr)
            {
                value->vt = VT_EMPTY;
                return E_OUTOFMEMORY;
            }
            break;
        }
        case UIA_AutomationIdPropertyId: {
            const std::wstring id = std::to_wstring(GetDlgCtrlID(window_));
            value->vt = VT_BSTR;
            value->bstrVal = SysAllocString(id.c_str());
            if (value->bstrVal == nullptr)
            {
                value->vt = VT_EMPTY;
                return E_OUTOFMEMORY;
            }
            break;
        }
        case UIA_IsKeyboardFocusablePropertyId:
        case UIA_IsControlElementPropertyId:
        case UIA_IsContentElementPropertyId:
            value->vt = VT_BOOL;
            value->boolVal = VARIANT_TRUE;
            break;
        case UIA_IsEnabledPropertyId:
            value->vt = VT_BOOL;
            value->boolVal = IsWindowEnabled(window_) ? VARIANT_TRUE
                                                      : VARIANT_FALSE;
            break;
        default:
            break;
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(
        IRawElementProviderSimple** provider) override
    {
        if (!IsWindow(window_))
        {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        return UiaHostProviderFromHwnd(window_, provider);
    }

    HRESULT STDMETHODCALLTYPE SetValue(const double value) override
    {
        if (!IsWindow(window_))
        {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        if (!IsWindowEnabled(window_) || !IsWindowVisible(window_))
        {
            return UIA_E_ELEMENTNOTENABLED;
        }
        if (!std::isfinite(value) ||
            value < opa::domain::kSidebarMinimumExpandedWidth ||
            value > opa::domain::kSidebarMaximumExpandedWidth)
        {
            return E_INVALIDARG;
        }
        const int width = static_cast<int>(std::lround(value));
        SendMessageW(window_, TBM_SETPOS, TRUE, width);
        SendMessageW(GetParent(window_), WM_VSCROLL,
                     MAKEWPARAM(TB_THUMBPOSITION, width),
                     reinterpret_cast<LPARAM>(window_));
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_Value(double* value) override
    {
        if (value == nullptr)
        {
            return E_POINTER;
        }
        if (!IsWindow(window_))
        {
            return UIA_E_ELEMENTNOTAVAILABLE;
        }
        *value = static_cast<double>(
            SendMessageW(window_, TBM_GETPOS, 0, 0));
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_IsReadOnly(BOOL* readOnly) override
    {
        if (readOnly == nullptr)
        {
            return E_POINTER;
        }
        *readOnly = IsWindowEnabled(window_) && IsWindowVisible(window_)
                        ? FALSE
                        : TRUE;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_Maximum(double* value) override
    {
        return SetNumber(value, opa::domain::kSidebarMaximumExpandedWidth);
    }

    HRESULT STDMETHODCALLTYPE get_Minimum(double* value) override
    {
        return SetNumber(value, opa::domain::kSidebarMinimumExpandedWidth);
    }

    HRESULT STDMETHODCALLTYPE get_LargeChange(double* value) override
    {
        return SetNumber(value, 16);
    }

    HRESULT STDMETHODCALLTYPE get_SmallChange(double* value) override
    {
        return SetNumber(value, 8);
    }

  private:
    static HRESULT SetNumber(double* target, const double value) noexcept
    {
        if (target == nullptr)
        {
            return E_POINTER;
        }
        *target = value;
        return S_OK;
    }

    std::atomic<ULONG> referenceCount_{1};
    HWND window_ = nullptr;
};

[[nodiscard]] std::wstring ToWideDiagnostic(const opa::application::Error& error,
                                            const std::wstring_view fallback)
{
    std::wstring converted;
    if (!error.diagnostic.empty() && Utf8ToWide(error.diagnostic, converted))
    {
        return converted;
    }
    return std::wstring(fallback);
}

[[nodiscard]] StartupInspection ToWindowsStartupState(
    const opa::application::StartupState& state)
{
    StartupInspection converted;
    converted.desired = state.desired;
    converted.present = state.present;
    converted.matches = state.matches;
    static_cast<void>(Utf8ToWide(state.diagnostic, converted.actualCommand));
    return converted;
}

std::wstring GetControlText(const HWND control)
{
    if (control == nullptr)
    {
        return {};
    }
    const int length = GetWindowTextLengthW(control);
    if (length <= 0 || length > 32768)
    {
        return {};
    }
    std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
    const int copied = GetWindowTextW(control, text.data(), length + 1);
    if (copied < 0)
    {
        return {};
    }
    text.resize(static_cast<std::size_t>(copied));
    return text;
}

bool IsChecked(const HWND control) noexcept
{
    return SendMessageW(control, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

void SetChecked(const HWND control, const bool checked) noexcept
{
    SendMessageW(control, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
}

std::wstring ResultDescription(const int result)
{
    switch (result)
    {
    case 0:
        return L"操作成功，或 1Password 已经解锁";
    case 4:
        return L"尚未保存密码";
    case 5:
        return L"检测到多个可能的密码框，已停止";
    case 6:
        return L"检测到当前版本不支持的密码框";
    case 7:
        return L"等待锁屏密码框超时";
    case 8:
        return L"密码框在输入前发生变化";
    case 9:
        return L"密码框在写入前发生变化";
    case 10:
        return L"无法设置密码";
    case 11:
        return L"无法安全提交密码";
    case 13:
        return L"已提交密码，但未确认解锁成功";
    case 14:
        return L"操作已取消";
    case 17:
        return L"未检测到可信的 1Password 进程";
    case 64:
        return L"命令或设置无效";
    case 70:
        return L"程序初始化失败";
    default:
        return L"操作失败，请打开管理窗口查看诊断与下一步";
    }
}

[[nodiscard]] std::wstring StatusDescription(const std::string_view value)
{
    if (value == "unlock_success" || value == "already_unlocked")
    {
        return L"解锁操作成功";
    }
    if (value == "already_running")
    {
        return L"已有一次解锁操作在进行";
    }
    if (value == "credential_missing")
    {
        return L"尚未保存密码";
    }
    if (value == "permission_required")
    {
        return L"需要系统授权";
    }
    if (value == "settings_missing")
    {
        return L"尚未创建 Settings File";
    }
    if (value == "settings_invalid")
    {
        return L"Settings File 内容无效";
    }
    if (value == "settings_saved")
    {
        return L"设置已保存";
    }
    if (value == "startup_repaired")
    {
        return L"Windows 启动项已修复";
    }
    if (value == "startup_disabled")
    {
        return L"登录启动已关闭";
    }
    if (value == "startup_settings_unavailable")
    {
        return L"登录启动设置不可用";
    }
    if (value == "invalid_command" || value == "setup_requires_gui")
    {
        return L"命令或设置无效";
    }
    if (value == "ambiguous_password_fields")
    {
        return L"检测到多个可能的密码框，已停止";
    }
    if (value == "password_field_unsupported")
    {
        return L"当前 1Password 密码框不受支持";
    }
    if (value == "timeout_no_password_field")
    {
        return L"等待受支持的锁屏超时";
    }
    if (value == "cancelled")
    {
        return L"解锁操作已取消";
    }
    if (value == "unlock_not_confirmed")
    {
        return L"已提交密码，但未确认解锁成功";
    }
    if (value == "unsupported_platform")
    {
        return L"当前 Windows 版本不受支持";
    }
    if (value == "shutdown_timeout")
    {
        return L"退出时后台操作未在 2 秒内结束";
    }
    if (value == "probe_not_running")
    {
        return L"未检测到可信的 1Password";
    }
    if (value == "probe_locked" ||
        value == "probe_locked_temporarily_unavailable")
    {
        return L"1Password 当前已锁定";
    }
    if (value == "probe_unlocked")
    {
        return L"1Password 当前已解锁";
    }
    if (value == "probe_unsupported")
    {
        return L"当前 1Password 界面不受支持";
    }
    if (value.starts_with("probe_indeterminate_"))
    {
        return L"暂时无法确定 1Password 状态";
    }
    if (value.starts_with("probe_verified_"))
    {
        return L"状态检测已完成";
    }
    if (value.starts_with("fatal_") || value.starts_with("set_value_failed_") ||
        value == "submit_failed" || value == "target_changed_before_write" ||
        value == "target_revalidation_failed")
    {
        return L"操作失败，请打开管理窗口查看诊断";
    }
    return L"尚无可读的最近结果";
}

using ProbeResult = std::expected<opa::domain::UnlockObservation, opa::application::Error>;

std::wstring ProbeSummary(const std::optional<ProbeResult>& result)
{
    if (!result)
    {
        return L"尚未检测";
    }
    if (!result->has_value())
    {
        return ToWideDiagnostic(result->error(), L"状态检测失败");
    }

    const opa::domain::UnlockObservation& observation = result->value();
    switch (observation.state)
    {
    case opa::domain::CurrentState::NotRunning:
        return L"未检测到可信的 1Password";
    case opa::domain::CurrentState::Locked:
        if (observation.readiness == opa::domain::LockTargetReadiness::TemporarilyUnavailable)
        {
            return L"1Password 正在完成解锁转换";
        }
        return L"发现受支持的锁屏，可以尝试解锁";
    case opa::domain::CurrentState::Unlocked:
        return L"1Password 已运行，当前已解锁";
    case opa::domain::CurrentState::Unsupported:
        return L"检测到密码框，但当前版本不支持";
    case opa::domain::CurrentState::Indeterminate:
        return L"1Password 已运行，当前状态无法确定";
    }
    return L"状态无法确定";
}

std::wstring ProbeTechnicalState(const std::optional<ProbeResult>& result)
{
    if (!result)
    {
        return L"尚未检测";
    }
    if (!result->has_value())
    {
        return ToWideDiagnostic(result->error(), L"状态检测失败");
    }

    const opa::domain::UnlockObservation& observation = result->value();
    switch (observation.state)
    {
    case opa::domain::CurrentState::NotRunning:
        return L"not_running";
    case opa::domain::CurrentState::Locked:
        return observation.readiness ==
                       opa::domain::LockTargetReadiness::TemporarilyUnavailable
                   ? L"locked_temporarily_unavailable"
                   : L"locked_ready";
    case opa::domain::CurrentState::Unlocked:
        return L"unlocked";
    case opa::domain::CurrentState::Unsupported:
        return L"unsupported";
    case opa::domain::CurrentState::Indeterminate:
        return observation.indeterminateReason == opa::domain::IndeterminateReason::Ambiguous
                   ? L"indeterminate_ambiguous"
                   : L"indeterminate_unclassified";
    }
    return L"indeterminate_unclassified";
}

std::wstring LastResultText(
    const opa::management::ManagementPresentationState& state)
{
    if (state.lastResultError)
    {
        return L"最近结果：暂不可用（读取或保存失败）";
    }
    if (state.lastResult.empty())
    {
        return L"最近结果：暂无";
    }
    return L"最近结果：" + StatusDescription(state.lastResult);
}

bool SettingsEqual(const AppSettings& left, const AppSettings& right) noexcept
{
    return left.password == right.password && left.loginUnlock == right.loginUnlock &&
           left.residentStartup == right.residentStartup &&
           left.loginDelaySeconds == right.loginDelaySeconds &&
           left.unlockTimeoutSeconds == right.unlockTimeoutSeconds &&
           left.closePreference == right.closePreference;
}

void SetAccessibleName(const HWND control, const wchar_t* name) noexcept
{
    if (control == nullptr || name == nullptr)
    {
        return;
    }
    SetWindowTextW(control, name);
}

void CopyNotificationText(wchar_t* destination, const std::size_t destinationCount,
                          const wchar_t* source) noexcept
{
    if (destination == nullptr || destinationCount == 0)
    {
        return;
    }
    destination[0] = L'\0';
    if (source == nullptr)
    {
        return;
    }
    wcsncpy_s(destination, destinationCount, source, _TRUNCATE);
}

[[nodiscard]] constexpr std::size_t DestinationIndex(
    const opa::management::ManagementDestination destination) noexcept
{
    return static_cast<std::size_t>(destination);
}

[[nodiscard]] const wchar_t* DestinationTitle(
    const opa::management::ManagementDestination destination) noexcept
{
    switch (destination)
    {
    case opa::management::ManagementDestination::Overview:
        return L"概览";
    case opa::management::ManagementDestination::AutomaticUnlock:
        return L"自动解锁";
    case opa::management::ManagementDestination::ResidentMode:
        return L"驻留模式";
    case opa::management::ManagementDestination::Diagnostics:
        return L"诊断与维护";
    }
    return L"概览";
}

[[nodiscard]] const wchar_t* DestinationSubtitle(
    const opa::management::ManagementDestination destination) noexcept
{
    switch (destination)
    {
    case opa::management::ManagementDestination::Overview:
        return L"查看当前状态和建议的下一步。";
    case opa::management::ManagementDestination::AutomaticUnlock:
        return L"管理 Automatic Unlock 的密码、登录行为和等待时间。";
    case opa::management::ManagementDestination::ResidentMode:
        return L"设置登录后驻留和关闭 Management Window 时的行为。";
    case opa::management::ManagementDestination::Diagnostics:
        return L"查看技术状态、Settings File 和可恢复操作。";
    }
    return L"";
}

[[nodiscard]] const wchar_t* ActionLabel(const opa::management::PresentationAction action) noexcept
{
    switch (action)
    {
    case opa::management::PresentationAction::InspectDamagedSettings:
        return L"检查损坏设置";
    case opa::management::PresentationAction::FocusPassword:
        return L"设置密码";
    case opa::management::PresentationAction::RequestFirstAuthorization:
        return L"授予辅助功能权限";
    case opa::management::PresentationAction::RecoverPermission:
        return L"修复辅助功能权限";
    case opa::management::PresentationAction::RepairStartup:
        return L"修复登录项";
    case opa::management::PresentationAction::InspectStartup:
        return L"查看登录项详情";
    case opa::management::PresentationAction::CancelUnlock:
        return L"取消解锁";
    case opa::management::PresentationAction::InspectTarget:
        return L"查看识别详情";
    case opa::management::PresentationAction::ManualUnlockTest:
        return L"手动解锁测试";
    case opa::management::PresentationAction::SaveAndApply:
        return L"保存并应用";
    case opa::management::PresentationAction::None:
        return L"";
    }
    return L"";
}

[[nodiscard]] const wchar_t* OverviewTitle(
    const opa::management::OverviewCondition condition) noexcept
{
    switch (condition)
    {
    case opa::management::OverviewCondition::SettingsUnavailable:
        return L"Settings File 需要恢复";
    case opa::management::OverviewCondition::CredentialMissing:
        return L"还需要保存密码";
    case opa::management::OverviewCondition::FirstAuthorizationRequired:
        return L"需要辅助功能权限";
    case opa::management::OverviewCondition::PermissionRecoveryRequired:
        return L"辅助功能权限需要修复";
    case opa::management::OverviewCondition::StartupDrift:
        return L"登录项与设置不一致";
    case opa::management::OverviewCondition::StartupInspectionFailed:
        return L"无法检查登录项";
    case opa::management::OverviewCondition::UnlockRunning:
        return L"正在尝试解锁";
    case opa::management::OverviewCondition::UnlockCancelling:
        return L"正在取消解锁";
    case opa::management::OverviewCondition::UnsupportedTarget:
        return L"当前 1Password 界面不受支持";
    case opa::management::OverviewCondition::IndeterminateTarget:
        return L"暂时无法确定 1Password 状态";
    case opa::management::OverviewCondition::NotRunningOrLocked:
        return L"已准备好执行解锁";
    case opa::management::OverviewCondition::Ready:
        return L"当前状态正常";
    }
    return L"当前状态";
}

[[nodiscard]] const wchar_t* OverviewBody(
    const opa::management::OverviewCondition condition) noexcept
{
    switch (condition)
    {
    case opa::management::OverviewCondition::SettingsUnavailable:
        return L"设置无法安全读取，请先查看恢复选项。";
    case opa::management::OverviewCondition::CredentialMissing:
        return L"设置并保存密码后才能进行 Automatic Unlock。";
    case opa::management::OverviewCondition::StartupDrift:
        return L"已保存的登录行为与 Windows 启动项不匹配。";
    case opa::management::OverviewCondition::StartupInspectionFailed:
        return L"设置仍已保留，但当前无法确认 Windows 启动项。";
    case opa::management::OverviewCondition::UnlockRunning:
        return L"操作在后台进行，窗口仍可以滚动和查看状态。";
    case opa::management::OverviewCondition::UnlockCancelling:
        return L"已发送取消请求，正在完成必要的清理。";
    case opa::management::OverviewCondition::UnsupportedTarget:
        return L"不会向无法验证的密码框写入或提交密码。";
    case opa::management::OverviewCondition::IndeterminateTarget:
        return L"可以使用刷新命令重新检查，不会自动提交。";
    case opa::management::OverviewCondition::NotRunningOrLocked:
        return L"可以执行 Manual Unlock Test，验证已保存的设置。";
    case opa::management::OverviewCondition::Ready:
        return L"1Password 已解锁，登录行为和本地设置可用。";
    case opa::management::OverviewCondition::FirstAuthorizationRequired:
    case opa::management::OverviewCondition::PermissionRecoveryRequired:
        return L"完成平台权限后才能安全执行 Automatic Unlock。";
    }
    return L"";
}

class WindowState final
{
  public:
    WindowState(const HINSTANCE instance, SettingsLoadResult initialSettings,
                const ManagementWindowOptions launchOptions,
                management::ManagementSession& session,
                WindowsManagementOperationHost& operationHost)
        : instance_(instance), session_(session), operationHost_(operationHost),
          loadResult_(std::move(initialSettings)), options_(launchOptions)
    {
        session_.setEffectSink([this](management::ManagementEffect effect) {
            HandleManagementEffect(std::move(effect));
        });
    }

    WindowState(const WindowState&) = delete;
    WindowState& operator=(const WindowState&) = delete;

    ~WindowState()
    {
        session_.shutdownOperations();
        if (font_ != nullptr && ownsFont_)
        {
            DeleteObject(font_);
        }
        if (titleFont_ != nullptr)
        {
            DeleteObject(titleFont_);
        }
        if (navigationFont_ != nullptr)
        {
            DeleteObject(navigationFont_);
        }
    }

    void Attach(const HWND window)
    {
        window_ = window;
        operationHost_.attach(window);
        dpi_ = GetDpiForWindow(window_);
        if (dpi_ == 0)
        {
            dpi_ = 96;
        }
        session_.enter(options_.focusPassword
                           ? opa::management::ManagementEntryIntent::SetupCommand
                           : opa::management::ManagementEntryIntent::ManualOpen);
        UpdateEnergySaverState();
        ApplyWindowMaterial();
        CreateControls();
        LoadInitialSettings();
        static_cast<void>(session_.loadLastResult());
        CreateUiFont();
        ApplyFont();
        Layout();
        RefreshLastResult();
        UpdateStartupState();
        UpdateControlState();
        UpdatePagePresentation();

        if (options_.exitAfterStartupUnlock &&
            (!session_.state().settingsUsable ||
             !session_.state().settingsExist))
        {
            static_cast<void>(session_.recordLastResult(
                "startup_settings_unavailable"));
            RefreshLastResult();
            BeginTermination(
                session_.state().settingsExist ? 64 : 4);
            return;
        }

        SetTimer(window_, kTimerProbe, 2000, nullptr);
        if (options_.startHidden &&
            !options_.exitAfterStartupUnlock)
        {
            AddTrayIcon();
        }
        if (options_.startUnlockAfterDelay && session_.state().settingsUsable)
        {
            const UINT delay = static_cast<UINT>(
                (std::max)(1, session_.state().savedSettings.loginDelaySeconds * 1000));
            SetTimer(window_, kTimerStartupUnlock, delay, nullptr);
        }
        if (!options_.startHidden)
        {
            StartProbe();
        }
    }

    LRESULT HandleMessage(const UINT message, const WPARAM wParam, const LPARAM lParam)
    {
        if (operationHost_.handleMessage(message))
        {
            return 0;
        }
        switch (message)
        {
        case WM_COMMAND:
            return HandleCommand(wParam, lParam);
        case WM_NOTIFY:
            return HandleNotify(reinterpret_cast<const NMHDR*>(lParam));
        case WM_DRAWITEM: {
            const auto* item = reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
            if (item != nullptr && item->CtlID == IdSidebarDivider)
            {
                return DrawSidebarDivider(item);
            }
            return DrawNavigation(item);
        }
        case WM_PAINT:
            PaintWindow();
            return 0;
        case WM_PRINTCLIENT:
            return EraseBackground(reinterpret_cast<HDC>(wParam));
        case WM_ERASEBKGND:
            return 1;
        case WM_CTLCOLORSTATIC: {
            const HDC deviceContext = reinterpret_cast<HDC>(wParam);
            const HWND control = reinterpret_cast<HWND>(lParam);
            if (control == controls_.productName || control == controls_.actionGroup ||
                control == controls_.draftStatus)
            {
                SetBkMode(deviceContext, TRANSPARENT);
                SetTextColor(deviceContext, GetSysColor(COLOR_WINDOWTEXT));
                return reinterpret_cast<LRESULT>(GetStockObject(HOLLOW_BRUSH));
            }
            const int backgroundColor =
                control == controls_.pageHost ? COLOR_WINDOW : COLOR_BTNFACE;
            SetBkMode(deviceContext, OPAQUE);
            SetBkColor(deviceContext, GetSysColor(backgroundColor));
            SetTextColor(deviceContext, GetSysColor(COLOR_WINDOWTEXT));
            return reinterpret_cast<LRESULT>(GetSysColorBrush(backgroundColor));
        }
        case WM_TIMER:
            HandleTimer(wParam);
            return 0;
        case WM_SIZE:
            if (wParam == SIZE_MINIMIZED)
            {
                MaskPassword();
            }
            Layout();
            return 0;
        case WM_ACTIVATE:
            if (LOWORD(wParam) == WA_INACTIVE)
            {
                MaskPassword();
            }
            return 0;
        case WM_DPICHANGED:
            HandleDpiChanged(wParam, lParam);
            return 0;
        case WM_GETMINMAXINFO:
            HandleMinMaxInfo(lParam);
            return 0;
        case WM_SETTINGCHANGE:
        case WM_THEMECHANGED:
        case WM_SYSCOLORCHANGE:
        case WM_DWMCOMPOSITIONCHANGED:
            ApplyWindowMaterial();
            renderer_.discardDeviceResources();
            Layout();
            InvalidateRect(window_, nullptr, TRUE);
            return 0;
        case WM_DISPLAYCHANGE:
            Layout();
            return 0;
        case WM_POWERBROADCAST:
            return HandlePowerBroadcast(wParam);
        case WM_VSCROLL:
            if (reinterpret_cast<HWND>(lParam) == controls_.sidebarDivider)
            {
                HandleSidebarDividerScroll(wParam);
                return 0;
            }
            HandleVerticalScroll(wParam);
            return 0;
        case WM_MOUSEWHEEL:
            HandleMouseWheel(wParam);
            return 0;
        case WM_CLOSE:
            HandleClose(false);
            return 0;
        case WM_DESTROY:
            KillTimer(window_, kTimerProbe);
            KillTimer(window_, kTimerStartupUnlock);
            KillTimer(window_, kTimerSavedFeedback);
            KillTimer(window_, kTimerSidebarAnimation);
            session_.cancelAll();
            RemoveTrayIcon();
            operationHost_.attach(nullptr);
            PostQuitMessage(exitCode_);
            return 0;
        case kMessageShowWindow:
            ShowManagementWindow();
            return 0;
        case kMessageStartUnlock:
            StartUnlock(false, false);
            return 0;
        case kMessageTray:
            HandleTrayMessage(lParam);
            return 0;
        case kMessageShutdownDrained:
            FinishTermination();
            return 0;
        default:
            break;
        }
        return DefWindowProcW(window_, message, wParam, lParam);
    }

    HWND passwordControl() const noexcept
    {
        return controls_.password;
    }

    bool attached() const noexcept
    {
        return window_ != nullptr;
    }

  private:
    static constexpr UINT_PTR kPageHostSubclassId = 1;
    static constexpr UINT_PTR kSidebarDividerSubclassId = 2;
    static constexpr UINT_PTR kNavigationButtonSubclassId = 3;

    int Scale(const int logical) const noexcept
    {
        return MulDiv(logical, static_cast<int>(dpi_), 96);
    }

    static LRESULT CALLBACK PageHostSubclassProcedure(
        const HWND window, const UINT message, const WPARAM wParam, const LPARAM lParam,
        const UINT_PTR subclassId, const DWORD_PTR referenceData)
    {
        auto* state = reinterpret_cast<WindowState*>(referenceData);
        if (state == nullptr)
        {
            return DefSubclassProc(window, message, wParam, lParam);
        }
        switch (message)
        {
        case WM_COMMAND:
            return SendMessageW(state->window_, message, wParam, lParam);
        case WM_VSCROLL:
            if (lParam == 0)
            {
                state->HandleVerticalScroll(wParam);
                return 0;
            }
            break;
        case WM_MOUSEWHEEL:
            state->HandleMouseWheel(wParam);
            return 0;
        case WM_CTLCOLORSTATIC: {
            const HDC deviceContext = reinterpret_cast<HDC>(wParam);
            SetBkMode(deviceContext, OPAQUE);
            SetBkColor(deviceContext, GetSysColor(COLOR_WINDOW));
            SetTextColor(deviceContext, GetSysColor(COLOR_WINDOWTEXT));
            return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
        }
        case WM_ERASEBKGND: {
            return 1;
        }
        case WM_PAINT:
            state->PaintPageHost();
            return 0;
        case WM_PRINTCLIENT:
            state->PaintPageHostFallback(reinterpret_cast<HDC>(wParam));
            return 0;
        case WM_NCDESTROY:
            RemoveWindowSubclass(window, PageHostSubclassProcedure, subclassId);
            break;
        default:
            break;
        }
        return DefSubclassProc(window, message, wParam, lParam);
    }

    static LRESULT CALLBACK SidebarDividerSubclassProcedure(
        const HWND window, const UINT message, const WPARAM wParam,
        const LPARAM lParam, const UINT_PTR subclassId,
        const DWORD_PTR referenceData)
    {
        auto* state = reinterpret_cast<WindowState*>(referenceData);
        if (state == nullptr)
        {
            return DefSubclassProc(window, message, wParam, lParam);
        }
        if (message == WM_GETOBJECT &&
            lParam == static_cast<LPARAM>(UiaRootObjectId))
        {
            auto* provider =
                new (std::nothrow) DividerAutomationProvider(window);
            if (provider == nullptr)
            {
                return 0;
            }
            const LRESULT result =
                UiaReturnRawElementProvider(window, wParam, lParam, provider);
            provider->Release();
            return result;
        }
        switch (message)
        {
        case WM_SETCURSOR:
            SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
            return TRUE;
        case WM_PAINT:
            if (!state->renderer_.paintDivider(
                    window, state->dividerDragging_, state->VisualState()))
            {
                state->PaintSidebarDividerFallback(window);
            }
            return 0;
        case WM_PRINTCLIENT:
            state->DrawSidebarDividerFallback(
                window, reinterpret_cast<HDC>(wParam));
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
            InvalidateRect(window, nullptr, TRUE);
            break;
        case WM_LBUTTONDOWN:
            SetFocus(window);
            if (state->BeginSidebarDrag())
            {
                SetCapture(window);
            }
            return 0;
        case WM_MOUSEMOVE:
            if (state->dividerDragging_ && GetCapture() == window)
            {
                state->UpdateSidebarDrag();
                return 0;
            }
            break;
        case WM_LBUTTONUP:
            if (state->dividerDragging_ && GetCapture() == window)
            {
                state->CommitSidebarDrag();
                return 0;
            }
            break;
        case WM_CAPTURECHANGED:
            if (state->dividerDragging_)
            {
                state->CancelSidebarDrag();
            }
            break;
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE && state->dividerDragging_)
            {
                state->CancelSidebarDrag();
                return 0;
            }
            if (wParam == VK_LEFT || wParam == VK_RIGHT || wParam == VK_HOME ||
                wParam == VK_END)
            {
                state->AdjustSidebarWidth(static_cast<UINT>(wParam));
                return 0;
            }
            break;
        case WM_GETDLGCODE:
            return DLGC_WANTARROWS;
        case WM_NCDESTROY:
            RemoveWindowSubclass(window, SidebarDividerSubclassProcedure,
                                 subclassId);
            break;
        default:
            break;
        }
        return DefSubclassProc(window, message, wParam, lParam);
    }

    static LRESULT CALLBACK NavigationButtonSubclassProcedure(
        const HWND window, const UINT message, const WPARAM wParam,
        const LPARAM lParam, const UINT_PTR subclassId, const DWORD_PTR)
    {
        if (message == WM_GETOBJECT &&
            lParam == static_cast<LPARAM>(UiaRootObjectId))
        {
            auto* provider =
                new (std::nothrow) NavigationAutomationProvider(window);
            if (provider == nullptr)
            {
                return 0;
            }
            const LRESULT result =
                UiaReturnRawElementProvider(window, wParam, lParam, provider);
            provider->Release();
            return result;
        }
        if (message == WM_NCDESTROY)
        {
            RemovePropW(window, kNavigationSelectedProperty);
            RemoveWindowSubclass(window, NavigationButtonSubclassProcedure,
                                 subclassId);
        }
        return DefSubclassProc(window, message, wParam, lParam);
    }

    void ApplyWindowMaterial()
    {
        HIGHCONTRASTW contrast{};
        contrast.cbSize = sizeof(contrast);
        const bool highContrast =
            SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast,
                                  0) &&
            (contrast.dwFlags & HCF_HIGHCONTRASTON) != 0;
        BOOL composition = FALSE;
        const bool compositionAvailable =
            SUCCEEDED(DwmIsCompositionEnabled(&composition)) && composition;
        wchar_t forcedSolid[4]{};
        const bool forceSolid =
            GetEnvironmentVariableW(L"OPA_FORCE_SOLID_UI", forcedSolid,
                                    static_cast<DWORD>(std::size(forcedSolid))) > 0;
        wchar_t forcedGdi[4]{};
        const bool forceGdi =
            GetEnvironmentVariableW(L"OPA_FORCE_GDI_RENDERER", forcedGdi,
                                    static_cast<DWORD>(std::size(forcedGdi))) > 0;

        DWM_SYSTEMBACKDROP_TYPE backdrop =
            highContrast || !compositionAvailable || forceSolid || forceGdi
                ? DWMSBT_NONE
                : DWMSBT_MAINWINDOW;
        const HRESULT backdropResult =
            DwmSetWindowAttribute(window_, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop,
                                  sizeof(backdrop));
        if (FAILED(backdropResult) && backdrop != DWMSBT_NONE)
        {
            backdrop = DWMSBT_NONE;
            static_cast<void>(DwmSetWindowAttribute(
                window_, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop)));
        }
        BOOL redirectionBitmapHasAlpha = backdrop != DWMSBT_NONE;
        const HRESULT alphaResult = DwmSetWindowAttribute(
            window_, DWMWA_REDIRECTIONBITMAP_ALPHA,
            &redirectionBitmapHasAlpha, sizeof(redirectionBitmapHasAlpha));
        if (backdrop != DWMSBT_NONE && FAILED(alphaResult))
        {
            backdrop = DWMSBT_NONE;
            redirectionBitmapHasAlpha = FALSE;
            static_cast<void>(DwmSetWindowAttribute(
                window_, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop)));
            static_cast<void>(DwmSetWindowAttribute(
                window_, DWMWA_REDIRECTIONBITMAP_ALPHA,
                &redirectionBitmapHasAlpha, sizeof(redirectionBitmapHasAlpha)));
        }
        DWORD appsUseLightTheme = 1;
        DWORD themeValueSize = sizeof(appsUseLightTheme);
        const bool hasThemePreference =
            RegGetValueW(
                HKEY_CURRENT_USER,
                L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr,
                &appsUseLightTheme, &themeValueSize) == ERROR_SUCCESS;
        const COLORREF windowColor = GetSysColor(COLOR_WINDOW);
        const int luminance = 54 * static_cast<int>(GetRValue(windowColor)) +
                              183 * static_cast<int>(GetGValue(windowColor)) +
                              19 * static_cast<int>(GetBValue(windowColor));
        const BOOL darkMode = hasThemePreference ? appsUseLightTheme == 0
                                                 : luminance < 128 * 256;
        static_cast<void>(DwmSetWindowAttribute(
            window_, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkMode, sizeof(darkMode)));
        const DWM_WINDOW_CORNER_PREFERENCE corners = DWMWCP_ROUND;
        static_cast<void>(DwmSetWindowAttribute(
            window_, DWMWA_WINDOW_CORNER_PREFERENCE, &corners, sizeof(corners)));
        const MARGINS margins = backdrop == DWMSBT_NONE
                                    ? MARGINS{0, 0, 0, 0}
                                    : MARGINS{-1, -1, -1, -1};
        if (FAILED(DwmExtendFrameIntoClientArea(window_, &margins)) &&
            backdrop != DWMSBT_NONE)
        {
            backdrop = DWMSBT_NONE;
            redirectionBitmapHasAlpha = FALSE;
            static_cast<void>(DwmSetWindowAttribute(
                window_, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop)));
            static_cast<void>(DwmSetWindowAttribute(
                window_, DWMWA_REDIRECTIONBITMAP_ALPHA,
                &redirectionBitmapHasAlpha, sizeof(redirectionBitmapHasAlpha)));
            const MARGINS solidMargins{0, 0, 0, 0};
            static_cast<void>(
                DwmExtendFrameIntoClientArea(window_, &solidMargins));
        }
        highContrast_ = highContrast;
        solidFallback_ = backdrop == DWMSBT_NONE;
        if (sidebarAnimationActive_ && !SidebarAnimationsEnabled())
        {
            sidebarAnimationActive_ = false;
            KillTimer(window_, kTimerSidebarAnimation);
        }
    }

    [[nodiscard]] ManagementWindowVisualState VisualState() const
    {
        RECT client{};
        GetClientRect(window_, &client);
        ManagementWindowVisualState state;
        state.sidebarWidth = Scale(navigationWidth_);
        state.draftTop =
            (std::max)(0, static_cast<int>(client.bottom) - Scale(kDraftBarHeight));
        state.compactSidebar = navigationWidth_ == kCompactNavigationWidth;
        state.highContrast = highContrast_;
        state.solidFallback = solidFallback_;
        return state;
    }

    void PaintWindow()
    {
        if (renderer_.paintWindow(window_, VisualState()))
        {
            return;
        }
        const HDC deviceContext = GetDC(window_);
        if (deviceContext != nullptr)
        {
            EraseBackground(deviceContext);
            ReleaseDC(window_, deviceContext);
        }
    }

    void PaintPageHost()
    {
        const opa::management::ManagementDestination destination =
            session_.presentation().destination;
        if (renderer_.paintPageHost(
                controls_.pageHost, Scale(pageContentLeft_),
                Scale(-scrollPosition_), Scale(pageContentWidth_),
                DestinationTitle(destination), DestinationSubtitle(destination),
                VisualState()))
        {
            return;
        }
        const HDC deviceContext = GetDC(controls_.pageHost);
        if (deviceContext == nullptr)
        {
            return;
        }
        PaintPageHostFallback(deviceContext);
        ReleaseDC(controls_.pageHost, deviceContext);
    }

    void PaintPageHostFallback(const HDC deviceContext)
    {
        if (deviceContext == nullptr)
        {
            return;
        }
        const opa::management::ManagementDestination destination =
            session_.presentation().destination;
        RECT client{};
        GetClientRect(controls_.pageHost, &client);
        FillRect(deviceContext, &client, GetSysColorBrush(COLOR_WINDOW));
        SetBkMode(deviceContext, TRANSPARENT);
        SetTextColor(deviceContext, GetSysColor(COLOR_WINDOWTEXT));
        RECT title{
            Scale(pageContentLeft_),
            Scale(18 - scrollPosition_),
            Scale(pageContentLeft_ + pageContentWidth_),
            Scale(54 - scrollPosition_),
        };
        const HGDIOBJ oldFont = SelectObject(
            deviceContext, titleFont_ != nullptr ? titleFont_ : font_);
        DrawTextW(deviceContext, DestinationTitle(destination), -1, &title,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        RECT subtitle{
            title.left,
            Scale(58 - scrollPosition_),
            title.right,
            Scale(92 - scrollPosition_),
        };
        SelectObject(deviceContext, font_);
        DrawTextW(deviceContext, DestinationSubtitle(destination), -1, &subtitle,
                  DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
        SelectObject(deviceContext, oldFont);
    }

    void PaintSidebarDividerFallback(const HWND divider) const
    {
        const HDC deviceContext = GetDC(divider);
        if (deviceContext == nullptr)
        {
            return;
        }
        DrawSidebarDividerFallback(divider, deviceContext);
        ReleaseDC(divider, deviceContext);
    }

    void DrawSidebarDividerFallback(const HWND divider,
                                    const HDC deviceContext) const
    {
        if (deviceContext == nullptr)
        {
            return;
        }
        RECT bounds{};
        GetClientRect(divider, &bounds);
        FillRect(deviceContext, &bounds, GetSysColorBrush(COLOR_BTNFACE));
        const int center = (bounds.left + bounds.right) / 2;
        const int color = highContrast_ ? COLOR_WINDOWTEXT : COLOR_3DSHADOW;
        const int thickness = dividerDragging_ ? Scale(2) : Scale(1);
        HPEN pen = CreatePen(PS_SOLID, (std::max)(1, thickness),
                             GetSysColor(color));
        if (pen != nullptr)
        {
            const HGDIOBJ oldPen = SelectObject(deviceContext, pen);
            MoveToEx(deviceContext, center, bounds.top + Scale(4), nullptr);
            LineTo(deviceContext, center, bounds.bottom - Scale(4));
            SelectObject(deviceContext, oldPen);
            DeleteObject(pen);
        }
        if (GetFocus() == divider)
        {
            InflateRect(&bounds, -1, -1);
            DrawFocusRect(deviceContext, &bounds);
        }
    }

    LRESULT EraseBackground(const HDC deviceContext) const
    {
        if (deviceContext == nullptr)
        {
            return 0;
        }
        RECT client{};
        GetClientRect(window_, &client);
        FillRect(deviceContext, &client,
                 GetSysColorBrush(highContrast_ ? COLOR_WINDOW : COLOR_BTNFACE));
        RECT content = client;
        content.left = Scale(navigationWidth_);
        content.bottom -= Scale(kDraftBarHeight);
        FillRect(deviceContext, &content, GetSysColorBrush(COLOR_WINDOW));
        return 1;
    }

    LRESULT DrawNavigation(const DRAWITEMSTRUCT* item)
    {
        if (item == nullptr || item->CtlType != ODT_BUTTON)
        {
            return FALSE;
        }
        opa::management::ManagementDestination destination;
        wchar_t glyph = L'\0';
        switch (item->CtlID)
        {
        case IdNavigationOverview:
            destination = opa::management::ManagementDestination::Overview;
            glyph = L'\xE80F';
            break;
        case IdNavigationAutomaticUnlock:
            destination = opa::management::ManagementDestination::AutomaticUnlock;
            glyph = L'\xE72E';
            break;
        case IdNavigationResidentMode:
            destination = opa::management::ManagementDestination::ResidentMode;
            glyph = L'\xE7F4';
            break;
        case IdNavigationDiagnostics:
            destination = opa::management::ManagementDestination::Diagnostics;
            glyph = L'\xE713';
            break;
        default:
            return FALSE;
        }

        wchar_t label[64]{};
        GetWindowTextW(item->hwndItem, label, static_cast<int>(std::size(label)));
        const bool selected = session_.presentation().destination == destination;
        const bool compact = navigationWidth_ == kCompactNavigationWidth;
        if (renderer_.drawNavigationItem(*item, glyph, label, selected, compact,
                                         VisualState()))
        {
            return TRUE;
        }

        RECT bounds = item->rcItem;
        const bool disabled = (item->itemState & ODS_DISABLED) != 0;
        const bool pressed = (item->itemState & ODS_SELECTED) != 0;
        if (pressed)
        {
            FillRect(item->hDC, &bounds, GetSysColorBrush(COLOR_3DSHADOW));
        }
        else if (selected)
        {
            FillRect(item->hDC, &bounds, GetSysColorBrush(COLOR_HIGHLIGHT));
        }
        else if (FAILED(DrawThemeParentBackground(item->hwndItem, item->hDC, &bounds)))
        {
            FillRect(item->hDC, &bounds, GetSysColorBrush(COLOR_BTNFACE));
        }
        SetBkMode(item->hDC, TRANSPARENT);
        SetTextColor(item->hDC, GetSysColor(selected ? COLOR_HIGHLIGHTTEXT
                                                     : (disabled ? COLOR_GRAYTEXT
                                                                 : COLOR_BTNTEXT)));

        RECT glyphBounds = bounds;
        if (!compact)
        {
            glyphBounds.left += Scale(12);
            glyphBounds.right = glyphBounds.left + Scale(28);
        }
        const HFONT oldFont = static_cast<HFONT>(SelectObject(
            item->hDC, navigationFont_ != nullptr ? navigationFont_ : font_));
        DrawTextW(item->hDC, &glyph, 1, &glyphBounds,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

        if (!compact)
        {
            RECT labelBounds = bounds;
            labelBounds.left += Scale(48);
            labelBounds.right -= Scale(10);
            SelectObject(item->hDC, font_);
            DrawTextW(item->hDC, label, -1, &labelBounds,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        }
        SelectObject(item->hDC, oldFont);
        if ((item->itemState & ODS_FOCUS) != 0)
        {
            InflateRect(&bounds, -Scale(3), -Scale(3));
            DrawFocusRect(item->hDC, &bounds);
        }
        return TRUE;
    }

    LRESULT DrawSidebarDivider(const DRAWITEMSTRUCT* item)
    {
        if (item == nullptr || item->CtlType != ODT_BUTTON)
        {
            return FALSE;
        }
        if (renderer_.drawDivider(*item, dividerDragging_, VisualState()))
        {
            return TRUE;
        }
        RECT bounds = item->rcItem;
        FillRect(item->hDC, &bounds, GetSysColorBrush(COLOR_BTNFACE));
        const int center = (bounds.left + bounds.right) / 2;
        HPEN pen = CreatePen(PS_SOLID, 1, GetSysColor(COLOR_3DSHADOW));
        const HGDIOBJ oldPen = SelectObject(item->hDC, pen);
        MoveToEx(item->hDC, center, bounds.top + Scale(4), nullptr);
        LineTo(item->hDC, center, bounds.bottom - Scale(4));
        SelectObject(item->hDC, oldPen);
        DeleteObject(pen);
        if ((item->itemState & ODS_FOCUS) != 0)
        {
            InflateRect(&bounds, -1, -1);
            DrawFocusRect(item->hDC, &bounds);
        }
        return TRUE;
    }

    LRESULT HandleNotify(const NMHDR* notification)
    {
        if (notification == nullptr ||
            notification->hwndFrom != controls_.sidebarToggle ||
            notification->code != NM_CUSTOMDRAW)
        {
            return CDRF_DODEFAULT;
        }
        const auto* custom = reinterpret_cast<const NMCUSTOMDRAW*>(notification);
        if (custom->dwDrawStage != CDDS_PREPAINT)
        {
            return CDRF_DODEFAULT;
        }
        DRAWITEMSTRUCT item{};
        item.CtlType = ODT_BUTTON;
        item.hwndItem = notification->hwndFrom;
        item.hDC = custom->hdc;
        item.rcItem = custom->rc;
        if ((custom->uItemState & CDIS_SELECTED) != 0)
        {
            item.itemState |= ODS_SELECTED;
        }
        if ((custom->uItemState & CDIS_DISABLED) != 0)
        {
            item.itemState |= ODS_DISABLED;
        }
        if ((custom->uItemState & CDIS_FOCUS) != 0)
        {
            item.itemState |= ODS_FOCUS;
        }
        const bool compactPreference =
            session_.state().currentSidebarPresentation.form ==
            opa::domain::SidebarForm::Compact;
        const wchar_t glyph = compactPreference ? L'\xE76C' : L'\xE76B';
        return renderer_.drawNavigationItem(item, glyph, L"", false, true,
                                             VisualState())
                   ? CDRF_SKIPDEFAULT
                   : CDRF_DODEFAULT;
    }

    HWND CreateControl(const DWORD extendedStyle, const wchar_t* className,
                       const wchar_t* text, const DWORD style, const int id)
    {
        const HWND control = CreateWindowExW(
            extendedStyle, className, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0,
            window_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance_,
            nullptr);
        if (control != nullptr)
        {
            allControls_.push_back(control);
        }
        return control;
    }

    HWND CreateLabel(const wchar_t* text)
    {
        return CreateControl(0, L"STATIC", text, SS_LEFT, 0);
    }

    HWND CreateGroup(const wchar_t* text)
    {
        return CreateControl(0, L"BUTTON", text, BS_GROUPBOX, 0);
    }

    HWND CreateButton(const wchar_t* text, const int id)
    {
        return CreateControl(0, L"BUTTON", text, WS_TABSTOP | BS_PUSHBUTTON, id);
    }

    HWND CreateNavigationButton(const wchar_t* text, const int id)
    {
        const HWND control =
            CreateControl(0, L"BUTTON", text, WS_TABSTOP | BS_OWNERDRAW, id);
        if (control != nullptr)
        {
            SetWindowSubclass(control, NavigationButtonSubclassProcedure,
                              kNavigationButtonSubclassId, 0);
        }
        return control;
    }

    void AddTooltip(const HWND control, const wchar_t* text) const
    {
        if (tooltip_ == nullptr || control == nullptr || text == nullptr)
        {
            return;
        }
        TTTOOLINFOW information{};
        information.cbSize = sizeof(information);
        information.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
        information.hwnd = GetParent(control);
        if (information.hwnd == nullptr)
        {
            information.hwnd = window_;
        }
        information.uId = reinterpret_cast<UINT_PTR>(control);
        information.lpszText = const_cast<wchar_t*>(text);
        SendMessageW(tooltip_, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&information));
    }

    void CreateControls()
    {
        tooltip_ = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr,
                                   WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                                   CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                                   CW_USEDEFAULT, window_, nullptr, instance_, nullptr);
        if (tooltip_ != nullptr)
        {
            SetWindowPos(tooltip_, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            SendMessageW(tooltip_, TTM_SETMAXTIPWIDTH, 0, Scale(320));
        }

        controls_.sidebarToggle = CreateControl(
            0, L"BUTTON", L"", WS_TABSTOP | BS_AUTOCHECKBOX | BS_PUSHLIKE,
            IdSidebarToggle);
        controls_.sidebarDivider = CreateControl(
            0, TRACKBAR_CLASSW, L"调整侧边栏宽度",
            WS_TABSTOP | TBS_VERT | TBS_NOTICKS, IdSidebarDivider);
        if (controls_.sidebarDivider != nullptr)
        {
            SendMessageW(controls_.sidebarDivider, TBM_SETRANGEMIN, FALSE,
                         opa::domain::kSidebarMinimumExpandedWidth);
            SendMessageW(controls_.sidebarDivider, TBM_SETRANGEMAX, FALSE,
                         opa::domain::kSidebarMaximumExpandedWidth);
            SetWindowSubclass(controls_.sidebarDivider,
                              SidebarDividerSubclassProcedure,
                              kSidebarDividerSubclassId,
                              reinterpret_cast<DWORD_PTR>(this));
        }
        controls_.productName = CreateLabel(kWindowTitle);
        controls_.navigationOverview =
            CreateNavigationButton(L"概览", IdNavigationOverview);
        controls_.navigationAutomaticUnlock =
            CreateNavigationButton(L"自动解锁", IdNavigationAutomaticUnlock);
        controls_.navigationResidentMode =
            CreateNavigationButton(L"驻留模式", IdNavigationResidentMode);
        controls_.navigationDiagnostics =
            CreateNavigationButton(L"诊断与维护", IdNavigationDiagnostics);
        controls_.pageHost =
            CreateControl(WS_EX_CONTROLPARENT, kPageHostClassName, L"",
                          WS_CLIPCHILDREN | WS_CLIPSIBLINGS | WS_VSCROLL,
                          IdPageHost);
        if (controls_.pageHost != nullptr)
        {
            SetWindowSubclass(controls_.pageHost, PageHostSubclassProcedure,
                              kPageHostSubclassId, reinterpret_cast<DWORD_PTR>(this));
        }
        controls_.pageTitle = CreateLabel(L"概览");
        controls_.pageSubtitle = CreateLabel(L"查看当前状态和建议的下一步。");
        ShowWindow(controls_.pageTitle, SW_HIDE);
        ShowWindow(controls_.pageSubtitle, SW_HIDE);

        controls_.banner =
            CreateControl(0, L"STATIC", L"正在加载设置…", SS_LEFT, IdBanner);

        controls_.statusGroup = CreateGroup(L"当前状态");
        controls_.statusSummary = CreateLabel(L"正在检测 1Password…");
        controls_.loginBehaviorSummary = CreateLabel(L"登录行为：均未启用");
        controls_.credentialSummary = CreateLabel(L"凭据与平台：尚未保存密码");
        controls_.firstConfiguration = CreateLabel(L"");
        controls_.lastResult = CreateLabel(L"最近结果：暂无");
        controls_.refresh = CreateButton(L"刷新状态", IdRefresh);
        controls_.overviewAction = CreateButton(L"设置密码", IdOverviewAction);
        controls_.technicalToggle =
            CreateControl(0, L"BUTTON", L"显示技术详情", WS_TABSTOP | BS_AUTOCHECKBOX,
                          IdTechnicalToggle);
        controls_.technicalDetails = CreateControl(
            WS_EX_CLIENTEDGE, L"EDIT", L"",
            ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | WS_VSCROLL,
            IdTechnicalDetails);
        controls_.diagnosticsSummary = CreateLabel(L"诊断摘要不包含保存的密码。");
        controls_.diagnosticsPaths = CreateLabel(L"");
        controls_.copyDiagnostics = CreateButton(L"复制诊断", IdCopyDiagnostics);

        controls_.passwordGroup = CreateGroup(L"密码管理");
        passwordLabel_ = CreateLabel(L"密码");
        controls_.password =
            CreateControl(WS_EX_CLIENTEDGE, L"EDIT", L"",
                          WS_TABSTOP | ES_AUTOHSCROLL | ES_PASSWORD, IdPassword);
        confirmLabel_ = CreateLabel(L"确认密码");
        controls_.passwordConfirm =
            CreateControl(WS_EX_CLIENTEDGE, L"EDIT", L"",
                          WS_TABSTOP | ES_AUTOHSCROLL | ES_PASSWORD, IdPasswordConfirm);
        controls_.showPassword = CreateControl(
            0, L"BUTTON", L"显示密码", WS_TABSTOP | BS_AUTOCHECKBOX, IdShowPassword);
        controls_.clearPassword = CreateButton(L"清除密码", IdClearPassword);
        controls_.passwordValidation = CreateLabel(L"");
        controls_.passwordSecurity = CreateLabel(
            L"已保存的密码位于本地 Settings File，当前没有 Credential-at-Rest "
            L"Protection。\r\n"
            L"本工具为独立第三方项目，与 1Password / AgileBits 无隶属关系。");
        SendMessageW(controls_.password, EM_SETCUEBANNER, TRUE,
                     reinterpret_cast<LPARAM>(L"输入 1Password 密码"));
        SendMessageW(controls_.passwordConfirm, EM_SETCUEBANNER, TRUE,
                     reinterpret_cast<LPARAM>(L"再次输入相同密码"));

        controls_.startupGroup = CreateGroup(L"登录行为与高级设置");
        controls_.loginUnlock =
            CreateControl(0, L"BUTTON", L"登录后自动解锁", WS_TABSTOP | BS_AUTOCHECKBOX,
                          IdLoginUnlock);
        controls_.residentStartup =
            CreateControl(0, L"BUTTON", L"登录后启动托盘", WS_TABSTOP | BS_AUTOCHECKBOX,
                          IdResidentStartup);
        delayLabel_ = CreateLabel(L"登录后等待（秒）");
        controls_.loginDelay =
            CreateControl(WS_EX_CLIENTEDGE, L"EDIT", L"20",
                          WS_TABSTOP | ES_NUMBER | ES_AUTOHSCROLL, IdLoginDelay);
        controls_.loginDelaySpin = CreateControl(
            0, UPDOWN_CLASSW, L"",
            UDS_ALIGNRIGHT | UDS_SETBUDDYINT | UDS_ARROWKEYS | UDS_NOTHOUSANDS, 0);
        SendMessageW(controls_.loginDelaySpin, UDM_SETBUDDY,
                     reinterpret_cast<WPARAM>(controls_.loginDelay), 0);
        SendMessageW(controls_.loginDelaySpin, UDM_SETRANGE32, 0, 600);
        controls_.loginDelayValidation = CreateLabel(L"");
        timeoutLabel_ = CreateLabel(L"解锁最长等待（秒）");
        controls_.unlockTimeout =
            CreateControl(WS_EX_CLIENTEDGE, L"EDIT", L"90",
                          WS_TABSTOP | ES_NUMBER | ES_AUTOHSCROLL, IdUnlockTimeout);
        controls_.unlockTimeoutSpin = CreateControl(
            0, UPDOWN_CLASSW, L"",
            UDS_ALIGNRIGHT | UDS_SETBUDDYINT | UDS_ARROWKEYS | UDS_NOTHOUSANDS, 0);
        SendMessageW(controls_.unlockTimeoutSpin, UDM_SETBUDDY,
                     reinterpret_cast<WPARAM>(controls_.unlockTimeout), 0);
        SendMessageW(controls_.unlockTimeoutSpin, UDM_SETRANGE32, 10, 180);
        controls_.unlockTimeoutValidation = CreateLabel(L"");

        controls_.preferencesGroup = CreateGroup(L"窗口设置");
        closeLabel_ = CreateLabel(L"关闭窗口时");
        controls_.closePreference = CreateControl(
            WS_EX_CLIENTEDGE, WC_COMBOBOXW, L"",
            WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, IdClosePreference);
        SendMessageW(controls_.closePreference, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"每次询问"));
        SendMessageW(controls_.closePreference, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"退出程序"));
        SendMessageW(controls_.closePreference, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(L"驻留托盘"));
        controls_.residentSummary =
            CreateLabel(L"Resident Startup 仅让应用登录后进入通知区，不会隐式启用 "
                        L"Automatic Unlock。");

        controls_.actionGroup = CreateLabel(L"");
        controls_.draftStatus = CreateLabel(L"所有修改已保存");
        controls_.unlockNow = CreateButton(L"手动解锁测试", IdUnlockNow);
        controls_.cancelUnlock = CreateButton(L"取消解锁", IdCancelUnlock);
        controls_.saveApply = CreateButton(L"保存并应用", IdSaveApply);
        controls_.discardDraft = CreateButton(L"放弃修改", IdDiscardDraft);
        controls_.repairStartup = CreateButton(L"修复登录项", IdRepairStartup);
        controls_.reloadSettings = CreateButton(L"重新加载", IdReloadSettings);
        controls_.openFolder = CreateButton(L"打开所在目录", IdOpenFolder);
        controls_.resetSettings = CreateButton(L"重置设置", IdResetSettings);

        ReparentPageControls();
        AddTooltip(controls_.navigationOverview, L"概览");
        AddTooltip(controls_.navigationAutomaticUnlock, L"自动解锁");
        AddTooltip(controls_.navigationResidentMode, L"驻留模式");
        AddTooltip(controls_.navigationDiagnostics, L"诊断与维护");
        AddTooltip(controls_.sidebarToggle, L"在展开与紧凑侧边栏之间切换");
        AddTooltip(controls_.sidebarDivider, L"拖动或使用方向键调整侧边栏宽度");
        AddTooltip(controls_.refresh, L"重新检查 1Password 当前状态");
        AddTooltip(controls_.showPassword, L"显示或隐藏密码");
        AddTooltip(controls_.copyDiagnostics, L"复制不包含密码的诊断摘要");

        for (const HWND control : allControls_)
        {
            SetWindowTheme(control, L"Explorer", nullptr);
        }
        ShowWindow(controls_.statusGroup, SW_HIDE);
        ShowWindow(controls_.passwordGroup, SW_HIDE);
        ShowWindow(controls_.startupGroup, SW_HIDE);
        ShowWindow(controls_.preferencesGroup, SW_HIDE);
        ShowWindow(controls_.technicalDetails, SW_HIDE);
        ShowWindow(controls_.resetSettings, SW_HIDE);
    }

    void ReparentPageControls() const
    {
        if (controls_.pageHost == nullptr)
        {
            return;
        }
        const std::array pageControls = {
            controls_.pageTitle,
            controls_.pageSubtitle,
            controls_.banner,
            controls_.statusGroup,
            controls_.statusSummary,
            controls_.loginBehaviorSummary,
            controls_.credentialSummary,
            controls_.firstConfiguration,
            controls_.lastResult,
            controls_.refresh,
            controls_.overviewAction,
            controls_.technicalToggle,
            controls_.technicalDetails,
            controls_.diagnosticsSummary,
            controls_.diagnosticsPaths,
            controls_.copyDiagnostics,
            controls_.passwordGroup,
            passwordLabel_,
            controls_.password,
            confirmLabel_,
            controls_.passwordConfirm,
            controls_.showPassword,
            controls_.clearPassword,
            controls_.passwordValidation,
            controls_.passwordSecurity,
            controls_.startupGroup,
            controls_.loginUnlock,
            controls_.residentStartup,
            delayLabel_,
            controls_.loginDelay,
            controls_.loginDelaySpin,
            controls_.loginDelayValidation,
            timeoutLabel_,
            controls_.unlockTimeout,
            controls_.unlockTimeoutSpin,
            controls_.unlockTimeoutValidation,
            controls_.preferencesGroup,
            closeLabel_,
            controls_.closePreference,
            controls_.residentSummary,
            controls_.unlockNow,
            controls_.cancelUnlock,
            controls_.repairStartup,
            controls_.reloadSettings,
            controls_.openFolder,
            controls_.resetSettings,
        };
        for (const HWND control : pageControls)
        {
            if (control != nullptr)
            {
                SetParent(control, controls_.pageHost);
            }
        }
    }

    void CreateUiFont()
    {
        if (font_ != nullptr && ownsFont_)
        {
            DeleteObject(font_);
        }
        if (titleFont_ != nullptr)
        {
            DeleteObject(titleFont_);
            titleFont_ = nullptr;
        }
        if (navigationFont_ != nullptr)
        {
            DeleteObject(navigationFont_);
            navigationFont_ = nullptr;
        }
        font_ = nullptr;
        ownsFont_ = false;
        NONCLIENTMETRICSW metrics{};
        metrics.cbSize = sizeof(metrics);
        if (SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics),
                                       &metrics, 0, dpi_))
        {
            font_ = CreateFontIndirectW(&metrics.lfMessageFont);
        }
        if (font_ == nullptr)
        {
            font_ = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
            ownsFont_ = false;
        }
        else
        {
            ownsFont_ = true;
        }
        titleFont_ = CreateFontW(
            -Scale(22), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Variable Display");
        navigationFont_ = CreateFontW(
            -Scale(16), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_DONTCARE, L"Segoe Fluent Icons");
    }

    void ApplyFont()
    {
        for (const HWND control : allControls_)
        {
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
        }
        if (titleFont_ != nullptr)
        {
            SendMessageW(controls_.pageTitle, WM_SETFONT,
                         reinterpret_cast<WPARAM>(titleFont_), TRUE);
        }
    }

    void MovePageLogical(const HWND control, const int x, const int y, const int width,
                         const int height) const
    {
        if (control == nullptr)
        {
            return;
        }
        MoveWindow(control, Scale(x - navigationWidth_), Scale(y - scrollPosition_),
                   Scale(width), Scale(height), TRUE);
    }

    void MoveFixedLogical(const HWND control, const int x, const int y, const int width,
                          const int height) const
    {
        if (control == nullptr)
        {
            return;
        }
        MoveWindow(control, Scale(x), Scale(y), Scale(width), Scale(height), TRUE);
    }

    static void SetVisible(const std::initializer_list<HWND> controls,
                           const bool visible)
    {
        for (const HWND control : controls)
        {
            if (control != nullptr)
            {
                ShowWindow(control, visible ? SW_SHOW : SW_HIDE);
            }
        }
    }

    void SetPageVisibility(const opa::management::ManagementDestination destination)
    {
        SetVisible(
            {
                controls_.banner,
                controls_.statusSummary,
                controls_.loginBehaviorSummary,
                controls_.credentialSummary,
                controls_.firstConfiguration,
                controls_.lastResult,
                controls_.refresh,
                controls_.overviewAction,
                passwordLabel_,
                controls_.password,
                confirmLabel_,
                controls_.passwordConfirm,
                controls_.showPassword,
                controls_.clearPassword,
                controls_.passwordValidation,
                controls_.passwordSecurity,
                controls_.loginUnlock,
                delayLabel_,
                controls_.loginDelay,
                controls_.loginDelaySpin,
                controls_.loginDelayValidation,
                timeoutLabel_,
                controls_.unlockTimeout,
                controls_.unlockTimeoutSpin,
                controls_.unlockTimeoutValidation,
                controls_.unlockNow,
                controls_.cancelUnlock,
                controls_.residentStartup,
                controls_.residentSummary,
                closeLabel_,
                controls_.closePreference,
                controls_.diagnosticsSummary,
                controls_.diagnosticsPaths,
                controls_.copyDiagnostics,
                controls_.repairStartup,
                controls_.reloadSettings,
                controls_.openFolder,
                controls_.technicalToggle,
                controls_.technicalDetails,
                controls_.resetSettings,
            },
            false);

        switch (destination)
        {
        case opa::management::ManagementDestination::Overview:
            SetVisible(
                {
                    controls_.banner,
                    controls_.statusSummary,
                    controls_.loginBehaviorSummary,
                    controls_.credentialSummary,
                    controls_.firstConfiguration,
                    controls_.lastResult,
                    controls_.refresh,
                    controls_.overviewAction,
                },
                true);
            break;
        case opa::management::ManagementDestination::AutomaticUnlock:
            SetVisible(
                {
                    passwordLabel_,
                    controls_.password,
                    confirmLabel_,
                    controls_.passwordConfirm,
                    controls_.showPassword,
                    controls_.clearPassword,
                    controls_.passwordValidation,
                    controls_.passwordSecurity,
                    controls_.loginUnlock,
                    delayLabel_,
                    controls_.loginDelay,
                    controls_.loginDelaySpin,
                    controls_.loginDelayValidation,
                    timeoutLabel_,
                    controls_.unlockTimeout,
                    controls_.unlockTimeoutSpin,
                    controls_.unlockTimeoutValidation,
                    controls_.unlockNow,
                    controls_.cancelUnlock,
                },
                true);
            break;
        case opa::management::ManagementDestination::ResidentMode:
            SetVisible(
                {
                    controls_.residentStartup,
                    controls_.residentSummary,
                    closeLabel_,
                    controls_.closePreference,
                },
                true);
            break;
        case opa::management::ManagementDestination::Diagnostics:
            SetVisible(
                {
                    controls_.diagnosticsSummary,
                    controls_.diagnosticsPaths,
                    controls_.copyDiagnostics,
                    controls_.repairStartup,
                    controls_.reloadSettings,
                    controls_.openFolder,
                    controls_.technicalToggle,
                },
                true);
            ShowWindow(controls_.technicalDetails,
                       IsChecked(controls_.technicalToggle) ? SW_SHOW : SW_HIDE);
            ShowWindow(controls_.resetSettings,
                       session_.state().settingsUsable ? SW_HIDE : SW_SHOW);
            break;
        }
    }

    void Layout()
    {
        if (window_ == nullptr)
        {
            return;
        }
        RECT client{};
        GetClientRect(window_, &client);
        const int clientWidth = (std::max)(640, MulDiv(client.right - client.left, 96,
                                                       static_cast<int>(dpi_)));
        const int clientHeight = (std::max)(480, MulDiv(client.bottom - client.top, 96,
                                                        static_cast<int>(dpi_)));
        const opa::management::ManagementPresentation responsivePresentation =
            session_.presentation(clientWidth);
        opa::domain::SidebarPresentationState layoutSidebar =
            responsivePresentation.sidebar;
        if (sidebarAnimationActive_)
        {
            layoutSidebar.effectiveWidth = std::clamp(
                static_cast<int>(std::lround(animatedSidebarWidth_)),
                opa::domain::kSidebarCompactWidth,
                opa::domain::kSidebarMaximumExpandedWidth);
            layoutSidebar.effectiveForm =
                layoutSidebar.effectiveWidth == opa::domain::kSidebarCompactWidth
                    ? opa::domain::SidebarForm::Compact
                    : opa::domain::SidebarForm::Expanded;
        }
        const WindowsManagementLayout shellLayout =
            ResolveWindowsManagementLayout({
                clientWidth,
                clientHeight,
                responsivePresentation.destination,
                layoutSidebar,
            });
        navigationWidth_ = shellLayout.sidebar.width;
        const bool compactNavigation =
            navigationWidth_ == opa::domain::kSidebarCompactWidth;
        const bool compactPreference =
            session_.state().currentSidebarPresentation.form ==
            opa::domain::SidebarForm::Compact;
        const int draftTop = shellLayout.draftBar.y;

        const LogicalRect pane = shellLayout.paneCommand;
        MoveFixedLogical(controls_.sidebarToggle, pane.x, pane.y, pane.width,
                         pane.height);
        SetChecked(controls_.sidebarToggle, compactPreference);
        const int sidebarToggleMode =
            responsivePresentation.sidebar.forcedCompact && !compactPreference
                ? 2
                : (compactPreference ? 1 : 0);
        if (!renderedSidebarToggleMode_ ||
            *renderedSidebarToggleMode_ != sidebarToggleMode)
        {
            const wchar_t* accessibleName =
                sidebarToggleMode == 2
                    ? L"侧边栏因窗口宽度受限而临时收起；选择紧凑侧边栏"
                    : (compactPreference ? L"展开侧边栏" : L"收起侧边栏");
            SetAccessibleName(controls_.sidebarToggle, accessibleName);
            renderedSidebarToggleMode_ = sidebarToggleMode;
        }

        const LogicalRect divider = shellLayout.divider;
        MoveFixedLogical(controls_.sidebarDivider, divider.x, divider.y,
                         divider.width, divider.height);
        SendMessageW(controls_.sidebarDivider, TBM_SETPOS, TRUE,
                     responsivePresentation.sidebar.effectiveExpandedWidth);
        ShowWindow(controls_.sidebarDivider,
                   shellLayout.dividerVisible &&
                           navigationWidth_ >= opa::domain::kSidebarMinimumExpandedWidth
                       ? SW_SHOW
                       : SW_HIDE);

        // Windows keeps the product identity in the native caption; do not
        // repeat it inside the unified sidebar/title structure.
        ShowWindow(controls_.productName, SW_HIDE);

        const int navigationX = compactNavigation ? 8 : 12;
        const int navigationButtonWidth =
            compactNavigation ? 48 : navigationWidth_ - 24;
        MoveFixedLogical(controls_.navigationOverview, navigationX, 76,
                         navigationButtonWidth, 44);
        MoveFixedLogical(controls_.navigationAutomaticUnlock, navigationX, 128,
                         navigationButtonWidth, 44);
        MoveFixedLogical(controls_.navigationResidentMode, navigationX, 180,
                         navigationButtonWidth, 44);
        MoveFixedLogical(controls_.navigationDiagnostics, navigationX,
                         (std::max)(240, draftTop - 60), navigationButtonWidth, 44);

        const int availableContentWidth = shellLayout.pageHost.width;
        const int readingWidth = shellLayout.readingContent.width;
        const int contentX = shellLayout.readingContent.x;
        pageContentLeft_ = contentX - navigationWidth_;
        pageContentWidth_ = readingWidth;
        const int contentTop = 20;
        MoveFixedLogical(controls_.pageHost, navigationWidth_, 0, availableContentWidth,
                         draftTop);
        MovePageLogical(controls_.pageTitle, contentX, contentTop, readingWidth, 34);
        MovePageLogical(controls_.pageSubtitle, contentX, contentTop + 40, readingWidth,
                        38);

        MoveFixedLogical(controls_.actionGroup, navigationWidth_, draftTop,
                         availableContentWidth, kDraftBarHeight);
        MoveFixedLogical(controls_.draftStatus, contentX, draftTop + 21,
                         (std::max)(140, readingWidth - 300), 24);
        MoveFixedLogical(controls_.discardDraft, contentX + readingWidth - 270,
                         draftTop + 15, 118, 34);
        MoveFixedLogical(controls_.saveApply, contentX + readingWidth - 144,
                         draftTop + 15, 144, 34);

        const int pageX = contentX;
        const int pageTop = 96;
        const auto destination = session_.presentation().destination;
        SetPageVisibility(destination);

        int pageHeight = 0;
        switch (destination)
        {
        case opa::management::ManagementDestination::Overview: {
            const bool first = session_.presentation().firstConfiguration.active;
            MovePageLogical(controls_.banner, pageX, pageTop, readingWidth, 72);
            if (first)
            {
                MovePageLogical(controls_.firstConfiguration, pageX, pageTop + 88,
                                readingWidth, 154);
                MovePageLogical(controls_.lastResult, pageX, pageTop + 258,
                                readingWidth, 42);
                pageHeight = 326;
            }
            else
            {
                ShowWindow(controls_.firstConfiguration, SW_HIDE);
                MovePageLogical(controls_.statusSummary, pageX, pageTop + 90,
                                readingWidth, 34);
                MovePageLogical(controls_.loginBehaviorSummary, pageX, pageTop + 132,
                                readingWidth, 34);
                MovePageLogical(controls_.credentialSummary, pageX, pageTop + 174,
                                readingWidth, 34);
                MovePageLogical(controls_.lastResult, pageX, pageTop + 226,
                                readingWidth, 42);
                pageHeight = 294;
            }
            MovePageLogical(controls_.refresh, pageX, pageTop + pageHeight, 112, 34);
            MovePageLogical(controls_.overviewAction, pageX + readingWidth - 176,
                            pageTop + pageHeight, 176, 34);
            pageHeight += 58;
            break;
        }
        case opa::management::ManagementDestination::AutomaticUnlock: {
            const int fieldWidth = (std::max)(180, readingWidth - 184);
            MovePageLogical(passwordLabel_, pageX, pageTop, 160, 24);
            MovePageLogical(controls_.password, pageX, pageTop + 28, fieldWidth, 32);
            MovePageLogical(controls_.showPassword, pageX + fieldWidth + 8,
                            pageTop + 28, 80, 32);
            MovePageLogical(controls_.clearPassword, pageX + fieldWidth + 96,
                            pageTop + 28, 88, 32);
            MovePageLogical(confirmLabel_, pageX, pageTop + 76, 160, 24);
            MovePageLogical(controls_.passwordConfirm, pageX, pageTop + 104,
                            readingWidth, 32);
            MovePageLogical(controls_.passwordValidation, pageX, pageTop + 142,
                            readingWidth, 30);
            MovePageLogical(controls_.passwordSecurity, pageX, pageTop + 184,
                            readingWidth, 58);
            MovePageLogical(controls_.loginUnlock, pageX, pageTop + 266, readingWidth,
                            28);
            const bool stackNumbers = readingWidth < 620;
            MovePageLogical(delayLabel_, pageX, pageTop + 310, 190, 24);
            MovePageLogical(controls_.loginDelay, pageX, pageTop + 338, 112, 32);
            MovePageLogical(controls_.loginDelaySpin, pageX + 88, pageTop + 338, 24,
                            32);
            MovePageLogical(controls_.loginDelayValidation, pageX, pageTop + 374,
                            stackNumbers ? readingWidth : readingWidth / 2 - 16, 28);
            const int timeoutX = stackNumbers ? pageX : pageX + readingWidth / 2;
            const int timeoutY = stackNumbers ? pageTop + 414 : pageTop + 310;
            MovePageLogical(timeoutLabel_, timeoutX, timeoutY, 190, 24);
            MovePageLogical(controls_.unlockTimeout, timeoutX, timeoutY + 28, 112, 32);
            MovePageLogical(controls_.unlockTimeoutSpin, timeoutX + 88, timeoutY + 28,
                            24, 32);
            MovePageLogical(controls_.unlockTimeoutValidation, timeoutX, timeoutY + 64,
                            stackNumbers ? readingWidth : readingWidth / 2, 28);
            const int actionY = stackNumbers ? pageTop + 526 : pageTop + 418;
            MovePageLogical(controls_.unlockNow, pageX, actionY, 150, 34);
            MovePageLogical(controls_.cancelUnlock, pageX + 158, actionY, 118, 34);
            pageHeight = actionY - pageTop + 58;
            break;
        }
        case opa::management::ManagementDestination::ResidentMode:
            MovePageLogical(controls_.residentStartup, pageX, pageTop, readingWidth,
                            30);
            MovePageLogical(controls_.residentSummary, pageX, pageTop + 48,
                            readingWidth, 58);
            MovePageLogical(closeLabel_, pageX, pageTop + 134, 200, 24);
            MovePageLogical(controls_.closePreference, pageX, pageTop + 164,
                            (std::min)(320, readingWidth), 220);
            pageHeight = 230;
            break;
        case opa::management::ManagementDestination::Diagnostics: {
            MovePageLogical(controls_.diagnosticsSummary, pageX, pageTop,
                            readingWidth - 132, 42);
            MovePageLogical(controls_.copyDiagnostics, pageX + readingWidth - 124,
                            pageTop, 124, 34);
            MovePageLogical(controls_.diagnosticsPaths, pageX, pageTop + 58,
                            readingWidth, 72);
            MovePageLogical(controls_.openFolder, pageX, pageTop + 142, 124, 34);
            MovePageLogical(controls_.reloadSettings, pageX + 132, pageTop + 142, 112,
                            34);
            MovePageLogical(controls_.repairStartup, pageX + 252, pageTop + 142, 124,
                            34);
            MovePageLogical(controls_.technicalToggle, pageX, pageTop + 198, 150, 28);
            const bool technicalVisible = IsChecked(controls_.technicalToggle);
            if (technicalVisible)
            {
                MovePageLogical(controls_.technicalDetails, pageX, pageTop + 234,
                                readingWidth, 154);
            }
            const int resetY = technicalVisible ? pageTop + 420 : pageTop + 264;
            MovePageLogical(controls_.resetSettings, pageX, resetY, 174, 34);
            pageHeight = resetY - pageTop + 58;
            break;
        }
        }

        contentViewportHeight_ = (std::max)(1, draftTop);
        contentHeight_ = pageTop + pageHeight;
        UpdateScrollInfo();
        InvalidateRect(controls_.pageHost, nullptr, TRUE);
        InvalidateRect(window_, nullptr, TRUE);
    }

    void UpdateScrollInfo()
    {
        if (controls_.pageHost == nullptr)
        {
            return;
        }
        SCROLLINFO info{};
        info.cbSize = sizeof(info);
        info.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
        info.nMin = 0;
        info.nMax = (std::max)(0, contentHeight_ - 1);
        info.nPage = static_cast<UINT>((std::max)(0, contentViewportHeight_));
        info.nPos = scrollPosition_;
        SetScrollInfo(controls_.pageHost, SB_VERT, &info, TRUE);

        SCROLLINFO current{};
        current.cbSize = sizeof(current);
        current.fMask = SIF_POS;
        GetScrollInfo(controls_.pageHost, SB_VERT, &current);
        if (current.nPos != scrollPosition_)
        {
            scrollPosition_ = current.nPos;
            Layout();
        }
    }

    void LoadInitialSettings()
    {
        loadingControls_ = true;
        if (loadResult_.status == SettingsLoadStatus::Loaded)
        {
            session_.loadSettings(
                opa::application::StoredSettings{loadResult_.settings, true});
            bannerOverride_.clear();
        }
        else if (loadResult_.status == SettingsLoadStatus::Missing)
        {
            session_.loadSettings(
                opa::application::StoredSettings{AppSettings{}, false});
            bannerOverride_ = L"尚未完成配置。填写设置后点击“保存并应用”。";
        }
        else
        {
            bannerOverride_ = loadResult_.error.empty()
                                  ? L"settings.ini 无法读取，请修复或重置。"
                                  : loadResult_.error;
            std::string diagnostic;
            static_cast<void>(WideToUtf8(loadResult_.error, diagnostic));
            session_.failSettings(
                opa::application::Error{opa::application::ErrorCode::InvalidSettings, std::move(diagnostic)});
        }
        FillControls(session_.state().savedSettings);
        loadingControls_ = false;
        UpdateBanner();
    }

    void FillControls(const AppSettings& settings)
    {
        loadingControls_ = true;
        std::wstring password;
        if (!Utf8ToWide(settings.password, password))
        {
            password.clear();
        }
        SetWindowTextW(controls_.password, password.c_str());
        SetWindowTextW(controls_.passwordConfirm, password.c_str());
        SetChecked(controls_.loginUnlock, settings.loginUnlock);
        SetChecked(controls_.residentStartup, settings.residentStartup);
        SetWindowTextW(controls_.loginDelay,
                       std::to_wstring(settings.loginDelaySeconds).c_str());
        SetWindowTextW(controls_.unlockTimeout,
                       std::to_wstring(settings.unlockTimeoutSeconds).c_str());
        SendMessageW(controls_.closePreference, CB_SETCURSEL,
                     static_cast<WPARAM>(settings.closePreference), 0);
        MaskPassword();
        loadingControls_ = false;
    }

    bool ReadIntControl(const HWND control, const wchar_t* label, int& value,
                        std::wstring& error) const
    {
        const std::wstring text = GetControlText(control);
        if (text.empty())
        {
            error = std::wstring(label) + L"不能为空";
            return false;
        }
        wchar_t* end = nullptr;
        const long parsed = wcstol(text.c_str(), &end, 10);
        if (end == text.c_str() || end == nullptr || *end != L'\0' ||
            parsed < (std::numeric_limits<int>::min)() ||
            parsed > (std::numeric_limits<int>::max)())
        {
            error = std::wstring(label) + L"必须是整数";
            return false;
        }
        value = static_cast<int>(parsed);
        return true;
    }

    bool ReadControls(AppSettings& settings, std::wstring& error) const
    {
        error.clear();
        settings = session_.state().savedSettings;

        const std::wstring password = GetControlText(controls_.password);
        const std::wstring confirmation = GetControlText(controls_.passwordConfirm);
        if (password != confirmation)
        {
            error = L"两次输入的密码不一致";
            return false;
        }
        if (!WideToUtf8(password, settings.password))
        {
            error = L"密码包含无法保存的字符";
            return false;
        }

        settings.loginUnlock = IsChecked(controls_.loginUnlock);
        settings.residentStartup = IsChecked(controls_.residentStartup);
        if (!ReadIntControl(controls_.loginDelay, L"登录后等待时间",
                            settings.loginDelaySeconds, error) ||
            !ReadIntControl(controls_.unlockTimeout, L"解锁最长等待时间",
                            settings.unlockTimeoutSeconds, error))
        {
            return false;
        }

        const LRESULT selection =
            SendMessageW(controls_.closePreference, CB_GETCURSEL, 0, 0);
        if (selection < 0 || selection > 2)
        {
            error = L"请选择关闭窗口时的行为";
            return false;
        }
        settings.closePreference = static_cast<ClosePreference>(selection);
        return ValidateSettings(settings, error);
    }

    bool IsDirty() const
    {
        if (!session_.state().settingsUsable)
        {
            return false;
        }
        AppSettings current;
        std::wstring ignored;
        if (!ReadControls(current, ignored))
        {
            return true;
        }
        return !SettingsEqual(current, session_.state().savedSettings);
    }

    void RefreshLastResult()
    {
        const std::wstring text =
            LastResultText(session_.state());
        SetWindowTextW(controls_.lastResult, text.c_str());
    }

    void UpdateStartupState()
    {
        if (!session_.state().settingsUsable)
        {
            startupInspection_ = {};
            startupInspection_.error = L"设置文件不可用，无法检查启动项";
        }
        else
        {
            auto startup = session_.refreshStartup();
            if (startup)
            {
                startupInspection_ = ToWindowsStartupState(*startup);
            }
            else
            {
                startupInspection_ = {};
                startupInspection_.desired =
                    session_.state().savedSettings.loginUnlock ||
                    session_.state().savedSettings.residentStartup;
                startupInspection_.error =
                    ToWideDiagnostic(startup.error(), L"无法检查 Windows 启动项");
            }
        }
        UpdateTechnicalDetails();
        UpdateBanner();
    }

    void UpdateTechnicalDetails()
    {
        opa::domain::UnlockDiagnostics diagnostics;
        if (lastProbe_ && lastProbe_->has_value())
        {
            diagnostics = lastProbe_->value().diagnostics;
        }
        std::wstring text;
        text.reserve(512);
        text.append(L"可信进程：");
        text.append(std::to_wstring(diagnostics.verifiedProcessCount));
        text.append(L"\r\n原始密码元素：");
        text.append(std::to_wstring(diagnostics.rawPasswordElementCount));
        text.append(L"\r\n兼容目标：");
        text.append(std::to_wstring(diagnostics.compatibleTargetCount));
        text.append(L"\r\n锁屏窗口：");
        text.append(std::to_wstring(diagnostics.supportedLockWindowCount));
        text.append(L"\r\n已解锁窗口：");
        text.append(std::to_wstring(diagnostics.knownUnlockedWindowCount));
        text.append(L"\r\n语义状态：");
        text.append(ProbeTechnicalState(lastProbe_));
        text.append(L"\r\n启动项：");
        if (!startupInspection_.error.empty())
        {
            text.append(startupInspection_.error);
        }
        else if (startupInspection_.matches)
        {
            text.append(L"与设置一致");
        }
        else if (startupInspection_.present)
        {
            text.append(L"存在，但与设置不一致");
        }
        else
        {
            text.append(L"缺失，与设置不一致");
        }
        SetWindowTextW(controls_.technicalDetails, text.c_str());
    }

    void UpdateBanner()
    {
        const opa::management::ManagementPresentation view = session_.presentation();
        std::wstring banner = OverviewTitle(view.overview);
        banner.append(L"\r\n");
        banner.append(OverviewBody(view.overview));
        if (!bannerOverride_.empty())
        {
            banner = bannerOverride_;
        }
        SetWindowTextW(controls_.banner, banner.c_str());

        const wchar_t* stateMark =
            view.currentState == opa::domain::CurrentState::Unlocked
                ? L"✓ "
                : (view.currentState == opa::domain::CurrentState::Unsupported ||
                           view.currentState == opa::domain::CurrentState::Indeterminate ||
                           view.currentStateFailed
                       ? L"! "
                       : L"○ ");
        SetWindowTextW(
            controls_.statusSummary,
            (std::wstring(stateMark) + L"1Password：" + ProbeSummary(lastProbe_))
                .c_str());

        const AppSettings& saved = session_.state().savedSettings;
        std::wstring login = saved.loginUnlock || saved.residentStartup
                                 ? L"✓ 登录行为："
                                 : L"– 登录行为：";
        if (saved.loginUnlock && saved.residentStartup)
        {
            login.append(L"Login Unlock 与 Resident Startup 均已启用");
        }
        else if (saved.loginUnlock)
        {
            login.append(L"仅启用 Login Unlock");
        }
        else if (saved.residentStartup)
        {
            login.append(L"仅启用 Resident Startup");
        }
        else
        {
            login.append(L"均未启用（有效选择）");
        }
        SetWindowTextW(controls_.loginBehaviorSummary, login.c_str());

        const std::wstring credential =
            session_.state().settingsExist && !saved.password.empty()
                ? L"✓ 凭据与平台：密码已保存，本地未受静态保护"
                : L"○ 凭据与平台：尚未保存密码";
        SetWindowTextW(controls_.credentialSummary, credential.c_str());

        const opa::management::FirstConfigurationState& first = view.firstConfiguration;
        std::wstring checklist;
        checklist.reserve(320);
        checklist.append(first.passwordReady ? L"✓ " : L"○ ");
        checklist.append(L"设置并保存密码\r\n");
        checklist.append(first.loginBehaviorChosen ? L"✓ " : L"– ");
        checklist.append(L"登录行为：");
        checklist.append(first.loginBehaviorChosen ? L"已选择"
                                                   : L"均未启用（有效的中性选择）");
        checklist.append(L"\r\n");
        checklist.append(first.settingsApplied ? L"✓ " : L"○ ");
        checklist.append(L"保存并应用设置\r\n");
        checklist.append(first.manualTestAvailable ? L"○ " : L"– ");
        checklist.append(L"执行 Manual Unlock Test（建议）");
        SetWindowTextW(controls_.firstConfiguration, checklist.c_str());

        currentOverviewAction_ = view.contextualAction;
        SetWindowTextW(controls_.overviewAction, ActionLabel(currentOverviewAction_));
        EnableWindow(controls_.overviewAction, view.contextualActionEnabled);
    }

    void UpdateDraftFeedback()
    {
        const opa::management::DraftPhase phase = session_.presentation().draftPhase;
        const wchar_t* status = L"所有修改已保存";
        bool showActions = false;
        switch (phase)
        {
        case opa::management::DraftPhase::Dirty:
            status = L"有未保存修改";
            showActions = true;
            break;
        case opa::management::DraftPhase::Invalid:
            status = L"请修正标记的字段";
            showActions = true;
            break;
        case opa::management::DraftPhase::Saving:
            status = L"正在保存并应用…";
            showActions = true;
            break;
        case opa::management::DraftPhase::Saved:
            status = L"已保存并应用";
            break;
        case opa::management::DraftPhase::Clean:
            break;
        }
        SetWindowTextW(controls_.draftStatus, status);
        ShowWindow(controls_.saveApply, showActions ? SW_SHOW : SW_HIDE);
        ShowWindow(controls_.discardDraft, showActions ? SW_SHOW : SW_HIDE);
        SendMessageW(controls_.saveApply, BM_SETSTYLE,
                     showActions ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON, TRUE);
        SendMessageW(controls_.overviewAction, BM_SETSTYLE,
                     showActions ? BS_PUSHBUTTON : BS_DEFPUSHBUTTON, TRUE);
    }

    void UpdateInlineValidation()
    {
        std::wstring passwordError;
        const std::wstring password = GetControlText(controls_.password);
        const std::wstring confirmation = GetControlText(controls_.passwordConfirm);
        if (password != confirmation)
        {
            passwordError = L"两次输入的密码不一致";
        }
        else
        {
            std::string encoded;
            if (!WideToUtf8(password, encoded))
            {
                passwordError = L"密码包含无法保存的字符";
            }
            else if (IsChecked(controls_.loginUnlock) && encoded.empty())
            {
                passwordError = L"启用 Login Unlock 前需要输入密码";
            }
        }
        SetWindowTextW(controls_.passwordValidation, passwordError.c_str());

        int value = 0;
        std::wstring delayError;
        if (ReadIntControl(controls_.loginDelay, L"登录后等待时间", value,
                           delayError) &&
            (value < 0 || value > 600))
        {
            delayError = L"请输入 0 到 600 秒";
        }
        SetWindowTextW(controls_.loginDelayValidation, delayError.c_str());

        std::wstring timeoutError;
        if (ReadIntControl(controls_.unlockTimeout, L"解锁最长等待时间", value,
                           timeoutError) &&
            (value < 10 || value > 180))
        {
            timeoutError = L"请输入 10 到 180 秒";
        }
        SetWindowTextW(controls_.unlockTimeoutValidation, timeoutError.c_str());
    }

    void SetNavigationSelected(const HWND control, const bool selected) const
    {
        if (control == nullptr)
        {
            return;
        }
        const bool wasSelected =
            GetPropW(control, kNavigationSelectedProperty) != nullptr;
        if (selected)
        {
            SetPropW(control, kNavigationSelectedProperty,
                     reinterpret_cast<HANDLE>(static_cast<INT_PTR>(1)));
        }
        else
        {
            RemovePropW(control, kNavigationSelectedProperty);
        }
        if (wasSelected != selected)
        {
            NotifyWinEvent(selected ? EVENT_OBJECT_SELECTION
                                    : EVENT_OBJECT_SELECTIONREMOVE,
                           control, OBJID_CLIENT, CHILDID_SELF);
        }
    }

    void UpdatePagePresentation()
    {
        const opa::management::ManagementPresentation view = session_.presentation();
        SetWindowTextW(controls_.pageTitle, DestinationTitle(view.destination));
        SetWindowTextW(controls_.pageSubtitle, DestinationSubtitle(view.destination));
        const std::wstring paths = L"Settings File：" + SettingsPath().wstring() +
                                   L"\r\nLast Result：" + StatusPath().wstring();
        SetWindowTextW(controls_.diagnosticsPaths, paths.c_str());
        UpdateBanner();
        UpdateDraftFeedback();
        UpdateInlineValidation();
        Layout();
        if (view.destination == opa::management::ManagementDestination::Overview &&
            currentOverviewAction_ == opa::management::PresentationAction::None)
        {
            ShowWindow(controls_.overviewAction, SW_HIDE);
        }
        SetNavigationSelected(
            controls_.navigationOverview,
            view.destination == opa::management::ManagementDestination::Overview);
        SetNavigationSelected(
            controls_.navigationAutomaticUnlock,
            view.destination == opa::management::ManagementDestination::AutomaticUnlock);
        SetNavigationSelected(
            controls_.navigationResidentMode,
            view.destination == opa::management::ManagementDestination::ResidentMode);
        SetNavigationSelected(
            controls_.navigationDiagnostics,
            view.destination == opa::management::ManagementDestination::Diagnostics);
        InvalidateRect(controls_.navigationOverview, nullptr, TRUE);
        InvalidateRect(controls_.navigationAutomaticUnlock, nullptr, TRUE);
        InvalidateRect(controls_.navigationResidentMode, nullptr, TRUE);
        InvalidateRect(controls_.navigationDiagnostics, nullptr, TRUE);
    }

    void UpdateControlState()
    {
        const bool editing = session_.state().settingsUsable &&
                             !session_.state().unlockRunning &&
                             session_.state().draftPhase != opa::management::DraftPhase::Saving;
        const std::vector<HWND> editable = {
            controls_.password,        controls_.passwordConfirm,
            controls_.showPassword,    controls_.clearPassword,
            controls_.loginUnlock,     controls_.residentStartup,
            controls_.loginDelay,      controls_.loginDelaySpin,
            controls_.unlockTimeout,   controls_.unlockTimeoutSpin,
            controls_.closePreference,
        };
        for (const HWND control : editable)
        {
            EnableWindow(control, editing);
        }
        const bool loginUnlockEnabled = editing && IsChecked(controls_.loginUnlock);
        EnableWindow(controls_.loginDelay, loginUnlockEnabled);
        EnableWindow(controls_.loginDelaySpin, loginUnlockEnabled);
        EnableWindow(controls_.saveApply,
                     session_.state().settingsUsable &&
                         !session_.state().unlockRunning && session_.state().dirty &&
                         session_.state().draftValid &&
                         session_.state().draftPhase != opa::management::DraftPhase::Saving);
        EnableWindow(controls_.discardDraft,
                     session_.state().dirty &&
                         session_.state().draftPhase != opa::management::DraftPhase::Saving);
        EnableWindow(controls_.unlockNow,
                     session_.state().settingsUsable &&
                         session_.state().settingsExist &&
                         !session_.state().unlockRunning && !session_.state().dirty &&
                         !session_.state().savedSettings.password.empty());
        EnableWindow(controls_.cancelUnlock, session_.state().unlockRunning);
        const bool canRepair =
            session_.state().settingsUsable && session_.state().settingsExist &&
            !session_.state().unlockRunning && startupInspection_.error.empty() &&
            !startupInspection_.matches;
        EnableWindow(controls_.repairStartup, canRepair);
        EnableWindow(controls_.reloadSettings, !session_.state().unlockRunning);
        EnableWindow(controls_.openFolder, TRUE);
        ShowWindow(controls_.resetSettings,
                   !session_.state().settingsUsable &&
                           session_.presentation().destination ==
                               opa::management::ManagementDestination::Diagnostics
                       ? SW_SHOW
                       : SW_HIDE);
        UpdateDraftFeedback();
    }

    void MarkEdited()
    {
        if (loadingControls_)
        {
            return;
        }
        AppSettings draft;
        std::wstring ignored;
        if (ReadControls(draft, ignored))
        {
            session_.updateDraft(std::move(draft));
        }
        else
        {
            session_.markDraftInvalid();
        }
        bannerOverride_.clear();
        UpdateControlState();
        UpdatePagePresentation();
    }

    void MaskPassword()
    {
        if (controls_.showPassword == nullptr)
        {
            return;
        }
        SetChecked(controls_.showPassword, false);
        SendMessageW(controls_.password, EM_SETPASSWORDCHAR, 0x25CF, 0);
        SendMessageW(controls_.passwordConfirm, EM_SETPASSWORDCHAR, 0x25CF, 0);
        InvalidateRect(controls_.password, nullptr, TRUE);
        InvalidateRect(controls_.passwordConfirm, nullptr, TRUE);
    }

    void TogglePasswordVisibility()
    {
        const bool show = IsChecked(controls_.showPassword);
        const WPARAM character = show ? 0 : 0x25CF;
        SendMessageW(controls_.password, EM_SETPASSWORDCHAR, character, 0);
        SendMessageW(controls_.passwordConfirm, EM_SETPASSWORDCHAR, character, 0);
        InvalidateRect(controls_.password, nullptr, TRUE);
        InvalidateRect(controls_.passwordConfirm, nullptr, TRUE);
    }

    void ClearPassword()
    {
        TASKDIALOG_BUTTON button{100, L"清除密码"};
        TASKDIALOGCONFIG config{};
        config.cbSize = sizeof(config);
        config.hwndParent = window_;
        config.hInstance = instance_;
        config.dwFlags =
            TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
        config.dwCommonButtons = TDCBF_CANCEL_BUTTON;
        config.pszWindowTitle = kWindowTitle;
        config.pszMainInstruction = L"从 Draft 中清除密码？";
        config.pszContent =
            L"这会同时关闭 Login Unlock。只有在你选择“保存并应用”后，修改才会写入 "
            L"Settings File。";
        config.cButtons = 1;
        config.pButtons = &button;
        config.nDefaultButton = IDCANCEL;
        int selected = IDCANCEL;
        if (FAILED(TaskDialogIndirect(&config, &selected, nullptr, nullptr)) ||
            selected != 100)
        {
            return;
        }
        SetWindowTextW(controls_.password, L"");
        SetWindowTextW(controls_.passwordConfirm, L"");
        SetChecked(controls_.loginUnlock, false);
        MaskPassword();
        MarkEdited();
    }

    void CaptureWindowPlacement(opa::domain::WindowPlacement& savedWindow) const
    {
        WINDOWPLACEMENT placement{};
        placement.length = sizeof(placement);
        if (!GetWindowPlacement(window_, &placement))
        {
            return;
        }
        const RECT rectangle = placement.rcNormalPosition;
        const int width = rectangle.right - rectangle.left;
        const int height = rectangle.bottom - rectangle.top;
        if (width <= 0 || height <= 0)
        {
            return;
        }
        savedWindow.valid = true;
        savedWindow.x = rectangle.left;
        savedWindow.y = rectangle.top;
        savedWindow.width = width;
        savedWindow.height = height;
    }

    void CaptureWindowPlacement(AppSettings& settings) const
    {
        CaptureWindowPlacement(settings.window);
    }

    [[nodiscard]] int LogicalClientWidth() const noexcept
    {
        RECT client{};
        GetClientRect(window_, &client);
        return (std::max)(640, MulDiv(client.right - client.left, 96,
                                      static_cast<int>(dpi_)));
    }

    bool SaveSidebarPresentation(
        const opa::domain::SidebarPresentationPreference preference)
    {
        opa::domain::WindowPlacement window = session_.state().currentWindowPlacement;
        CaptureWindowPlacement(window);
        auto saved = session_.savePresentationSettings(window, preference);
        if (!saved)
        {
            bannerOverride_ =
                L"无法保存窗口呈现偏好：" +
                ToWideDiagnostic(saved.error(), L"Settings File 写入失败");
            UpdatePagePresentation();
            return false;
        }
        loadResult_.status = SettingsLoadStatus::Loaded;
        loadResult_.settings = session_.state().savedSettings;
        loadResult_.error.clear();
        if (bannerOverride_.starts_with(L"无法保存窗口呈现偏好："))
        {
            bannerOverride_.clear();
        }
        UpdatePagePresentation();
        return true;
    }

    void ToggleSidebarPresentation()
    {
        opa::domain::SidebarPresentationPreference preference =
            session_.state().currentSidebarPresentation;
        preference.form = preference.form == opa::domain::SidebarForm::Expanded
                              ? opa::domain::SidebarForm::Compact
                              : opa::domain::SidebarForm::Expanded;
        const int targetWidth = opa::domain::ResolveSidebarPresentation(
                                    preference, LogicalClientWidth())
                                    .effectiveWidth;
        StartSidebarAnimation(targetWidth);
        static_cast<void>(SaveSidebarPresentation(std::move(preference)));
    }

    [[nodiscard]] bool SidebarAnimationsEnabled() const noexcept
    {
        BOOL enabled = TRUE;
        return !highContrast_ && !energySaverActive_ &&
               SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0) &&
               enabled != FALSE;
    }

    void UpdateEnergySaverState() noexcept
    {
        SYSTEM_POWER_STATUS status{};
        energySaverActive_ =
            GetSystemPowerStatus(&status) && status.SystemStatusFlag == 1;
    }

    LRESULT HandlePowerBroadcast(const WPARAM event)
    {
        if (event == PBT_APMSUSPEND)
        {
            MaskPassword();
        }
        if (event == PBT_APMPOWERSTATUSCHANGE ||
            event == PBT_APMRESUMEAUTOMATIC || event == PBT_APMRESUMESUSPEND)
        {
            UpdateEnergySaverState();
            if (sidebarAnimationActive_ && !SidebarAnimationsEnabled())
            {
                sidebarAnimationActive_ = false;
                animatedSidebarWidth_ =
                    static_cast<double>(sidebarAnimationTargetWidth_);
                KillTimer(window_, kTimerSidebarAnimation);
                Layout();
            }
        }
        return TRUE;
    }

    void StartSidebarAnimation(const int targetWidth)
    {
        const int clampedTarget = std::clamp(
            targetWidth, opa::domain::kSidebarCompactWidth,
            opa::domain::kSidebarMaximumExpandedWidth);
        if (!SidebarAnimationsEnabled() || navigationWidth_ == clampedTarget)
        {
            sidebarAnimationActive_ = false;
            sidebarAnimationTargetWidth_ = clampedTarget;
            animatedSidebarWidth_ = static_cast<double>(clampedTarget);
            KillTimer(window_, kTimerSidebarAnimation);
            return;
        }
        sidebarAnimationActive_ = true;
        sidebarAnimationStartWidth_ = static_cast<double>(navigationWidth_);
        animatedSidebarWidth_ = sidebarAnimationStartWidth_;
        sidebarAnimationTargetWidth_ = clampedTarget;
        sidebarAnimationStarted_ = std::chrono::steady_clock::now();
        SetTimer(window_, kTimerSidebarAnimation, 16, nullptr);
    }

    void UpdateSidebarAnimation()
    {
        if (!sidebarAnimationActive_)
        {
            KillTimer(window_, kTimerSidebarAnimation);
            return;
        }
        constexpr auto duration = std::chrono::milliseconds(300);
        const auto elapsed =
            std::chrono::steady_clock::now() - sidebarAnimationStarted_;
        const double progress = std::clamp(
            std::chrono::duration<double>(elapsed).count() /
                std::chrono::duration<double>(duration).count(),
            0.0, 1.0);
        const double remaining = 1.0 - progress;
        const double eased = 1.0 - remaining * remaining * remaining;
        animatedSidebarWidth_ =
            sidebarAnimationStartWidth_ +
            (static_cast<double>(sidebarAnimationTargetWidth_) -
             sidebarAnimationStartWidth_) *
                eased;
        if (progress >= 1.0)
        {
            sidebarAnimationActive_ = false;
            animatedSidebarWidth_ =
                static_cast<double>(sidebarAnimationTargetWidth_);
            KillTimer(window_, kTimerSidebarAnimation);
        }
        Layout();
    }

    bool BeginSidebarDrag()
    {
        const opa::domain::SidebarPresentationState sidebar =
            session_.presentation(LogicalClientWidth()).sidebar;
        if (sidebar.forcedCompact ||
            sidebar.effectiveForm != opa::domain::SidebarForm::Expanded)
        {
            return false;
        }
        POINT cursor{};
        if (!GetCursorPos(&cursor))
        {
            return false;
        }
        sidebarAnimationActive_ = false;
        KillTimer(window_, kTimerSidebarAnimation);
        dividerDragging_ = true;
        sidebarDragStartCursorX_ = cursor.x;
        sidebarDragStartWidth_ = sidebar.effectiveExpandedWidth;
        sidebarDragStartPreference_ =
            session_.state().currentSidebarPresentation;
        InvalidateRect(controls_.sidebarDivider, nullptr, TRUE);
        return true;
    }

    void UpdateSidebarDrag()
    {
        if (!dividerDragging_)
        {
            return;
        }
        POINT cursor{};
        if (!GetCursorPos(&cursor))
        {
            return;
        }
        const int delta = MulDiv(cursor.x - sidebarDragStartCursorX_, 96,
                                 static_cast<int>(dpi_));
        const int width = std::clamp(
            sidebarDragStartWidth_ + delta,
            opa::domain::kSidebarMinimumExpandedWidth,
            opa::domain::kSidebarMaximumExpandedWidth);
        opa::domain::SidebarPresentationPreference preference =
            sidebarDragStartPreference_;
        preference.form = opa::domain::SidebarForm::Expanded;
        preference.expandedWidth = width;
        session_.updatePresentationSettings(
            session_.state().currentWindowPlacement, preference);
        Layout();
        InvalidateRect(controls_.sidebarDivider, nullptr, TRUE);
    }

    void CommitSidebarDrag()
    {
        if (!dividerDragging_)
        {
            return;
        }
        const opa::domain::SidebarPresentationPreference preference =
            session_.state().currentSidebarPresentation;
        dividerDragging_ = false;
        if (GetCapture() == controls_.sidebarDivider)
        {
            ReleaseCapture();
        }
        InvalidateRect(controls_.sidebarDivider, nullptr, TRUE);
        static_cast<void>(SaveSidebarPresentation(preference));
    }

    void CancelSidebarDrag()
    {
        if (!dividerDragging_)
        {
            return;
        }
        dividerDragging_ = false;
        if (GetCapture() == controls_.sidebarDivider)
        {
            ReleaseCapture();
        }
        session_.updatePresentationSettings(
            session_.state().currentWindowPlacement,
            sidebarDragStartPreference_);
        Layout();
        InvalidateRect(controls_.sidebarDivider, nullptr, TRUE);
    }

    void AdjustSidebarWidth(const UINT key)
    {
        const opa::domain::SidebarPresentationState sidebar =
            session_.presentation(LogicalClientWidth()).sidebar;
        if (sidebar.forcedCompact ||
            sidebar.effectiveForm != opa::domain::SidebarForm::Expanded)
        {
            return;
        }
        int width = sidebar.effectiveExpandedWidth;
        if (key == VK_HOME)
        {
            width = opa::domain::kSidebarMinimumExpandedWidth;
        }
        else if (key == VK_END)
        {
            width = opa::domain::kSidebarMaximumExpandedWidth;
        }
        else
        {
            width += key == VK_LEFT ? -8 : 8;
            width = std::clamp(width, opa::domain::kSidebarMinimumExpandedWidth,
                               opa::domain::kSidebarMaximumExpandedWidth);
        }
        opa::domain::SidebarPresentationPreference preference =
            session_.state().currentSidebarPresentation;
        preference.form = opa::domain::SidebarForm::Expanded;
        preference.expandedWidth = width;
        static_cast<void>(SaveSidebarPresentation(std::move(preference)));
    }

    void HandleSidebarDividerScroll(const WPARAM scroll)
    {
        const opa::domain::SidebarPresentationState sidebar =
            session_.presentation(LogicalClientWidth()).sidebar;
        if (sidebar.forcedCompact ||
            sidebar.effectiveForm != opa::domain::SidebarForm::Expanded)
        {
            SendMessageW(controls_.sidebarDivider, TBM_SETPOS, TRUE,
                         sidebar.effectiveExpandedWidth);
            dividerNativeAdjustmentActive_ = false;
            dividerNativeAdjustmentDirty_ = false;
            return;
        }

        const UINT notification = LOWORD(scroll);
        const int width = std::clamp(
            static_cast<int>(SendMessageW(controls_.sidebarDivider, TBM_GETPOS, 0,
                                          0)),
            opa::domain::kSidebarMinimumExpandedWidth,
            opa::domain::kSidebarMaximumExpandedWidth);
        opa::domain::SidebarPresentationPreference preference =
            session_.state().currentSidebarPresentation;
        preference.form = opa::domain::SidebarForm::Expanded;
        preference.expandedWidth = width;
        const bool changed =
            preference != session_.state().currentSidebarPresentation;

        if (notification == TB_THUMBTRACK)
        {
            dividerNativeAdjustmentActive_ = true;
            dividerNativeAdjustmentDirty_ =
                dividerNativeAdjustmentDirty_ || changed;
            if (changed)
            {
                session_.updatePresentationSettings(
                    session_.state().currentWindowPlacement, preference);
                Layout();
            }
            return;
        }

        if (notification == TB_ENDTRACK)
        {
            if (!dividerNativeAdjustmentActive_)
            {
                return;
            }
            const bool shouldSave = dividerNativeAdjustmentDirty_ || changed;
            dividerNativeAdjustmentActive_ = false;
            dividerNativeAdjustmentDirty_ = false;
            if (changed)
            {
                session_.updatePresentationSettings(
                    session_.state().currentWindowPlacement, preference);
                Layout();
            }
            if (shouldSave)
            {
                static_cast<void>(SaveSidebarPresentation(preference));
            }
            return;
        }

        dividerNativeAdjustmentActive_ = false;
        dividerNativeAdjustmentDirty_ = false;
        if (changed)
        {
            static_cast<void>(SaveSidebarPresentation(preference));
        }
    }

    bool SaveFromControls(const bool showSuccess)
    {
        AppSettings next;
        std::wstring error;
        if (!ReadControls(next, error))
        {
            session_.markDraftInvalid();
            SetWindowTextW(controls_.passwordValidation, error.c_str());
            UpdateControlState();
            return false;
        }
        CaptureWindowPlacement(next);
        UpdateControlState();
        auto saved = session_.saveAndApply(next);
        if (!saved)
        {
            RefreshLastResult();
            error = ToWideDiagnostic(saved.error(), L"无法保存 settings.ini");
            bannerOverride_ = L"保存失败：" + error;
            UpdatePagePresentation();
            return false;
        }

        startupInspection_ = ToWindowsStartupState(saved->startup);
        loadResult_.status = SettingsLoadStatus::Loaded;
        bannerOverride_.clear();

        if (saved->startupError)
        {
            const std::wstring startupError =
                ToWideDiagnostic(*saved->startupError, L"无法应用 Windows 启动项");
            bannerOverride_ = L"设置已保存，但启动项应用失败：" + startupError;
        }
        else if (showSuccess)
        {
            bannerOverride_ = L"设置已保存并应用。";
            SetTimer(window_, kTimerSavedFeedback, 3200, nullptr);
        }
        UpdateTechnicalDetails();
        UpdateControlState();
        UpdatePagePresentation();
        RefreshLastResult();
        return true;
    }

    void SavePlacementOnly()
    {
        opa::domain::WindowPlacement window = session_.state().currentWindowPlacement;
        CaptureWindowPlacement(window);
        const auto saved = session_.savePresentationSettings(
            window, session_.state().currentSidebarPresentation);
        if (!saved)
        {
            bannerOverride_ =
                L"无法保存窗口呈现偏好：" +
                ToWideDiagnostic(saved.error(), L"Settings File 写入失败");
        }
    }

    bool ConfirmUnsavedChanges()
    {
        if (!IsDirty())
        {
            return true;
        }
        TASKDIALOG_BUTTON buttons[] = {
            {100, L"保存并应用"},
            {101, L"放弃修改"},
        };
        TASKDIALOGCONFIG config{};
        config.cbSize = sizeof(config);
        config.hwndParent = window_;
        config.hInstance = instance_;
        config.dwFlags =
            TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
        config.dwCommonButtons = TDCBF_CANCEL_BUTTON;
        config.pszWindowTitle = kWindowTitle;
        config.pszMainInstruction = L"保存未完成的修改？";
        config.pszContent =
            L"保存并应用会同步 Windows 登录项；放弃修改会恢复已保存的设置。";
        config.cButtons = static_cast<UINT>(std::size(buttons));
        config.pButtons = buttons;
        config.nDefaultButton = 100;
        int choice = IDCANCEL;
        if (FAILED(TaskDialogIndirect(&config, &choice, nullptr, nullptr)))
        {
            return false;
        }
        if (choice == IDCANCEL || choice == 0)
        {
            return false;
        }
        if (choice == 100)
        {
            return SaveFromControls(false);
        }
        FillControls(session_.state().savedSettings);
        session_.discardDraft();
        UpdateControlState();
        return true;
    }

    bool ConfirmReloadDiscard() const
    {
        if (!IsDirty())
        {
            return true;
        }
        TASKDIALOG_BUTTON button{100, L"放弃修改并重新加载"};
        TASKDIALOGCONFIG config{};
        config.cbSize = sizeof(config);
        config.hwndParent = window_;
        config.hInstance = instance_;
        config.dwFlags =
            TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
        config.dwCommonButtons = TDCBF_CANCEL_BUTTON;
        config.pszWindowTitle = kWindowTitle;
        config.pszMainInstruction = L"放弃未保存修改？";
        config.pszContent = L"重新加载会从 Settings File 恢复已保存的值。";
        config.cButtons = 1;
        config.pButtons = &button;
        config.nDefaultButton = IDCANCEL;
        int selected = IDCANCEL;
        return SUCCEEDED(TaskDialogIndirect(&config, &selected, nullptr, nullptr)) &&
               selected == 100;
    }

    static HRESULT CALLBACK CloseChoiceDialogCallback(
        const HWND dialog,
        const UINT notification,
        const WPARAM wParam,
        const LPARAM lParam,
        const LONG_PTR referenceData)
    {
        static_cast<void>(wParam);
        static_cast<void>(lParam);
        auto* state =
            reinterpret_cast<WindowState*>(referenceData);
        if (state == nullptr)
        {
            return S_OK;
        }
        if (notification == TDN_CREATED)
        {
            state->closeChoiceDialog_ = dialog;
        }
        else if (notification == TDN_DESTROYED &&
                 state->closeChoiceDialog_ == dialog)
        {
            state->closeChoiceDialog_ = nullptr;
        }
        return S_OK;
    }

    ClosePreference AskCloseChoice(bool* rememberSelection)
    {
        TASKDIALOG_BUTTON buttons[] = {
            {100, L"退出程序"},
            {101, L"驻留托盘"},
        };
        TASKDIALOGCONFIG config{};
        config.cbSize = sizeof(config);
        config.hwndParent = window_;
        config.hInstance = instance_;
        config.dwFlags =
            TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
        config.pszWindowTitle = kWindowTitle;
        config.pszMainInstruction = L"关闭管理窗口后要执行什么操作？";
        config.pszContent = L"驻留托盘后仍可从通知区域重新打开窗口。";
        config.cButtons = static_cast<UINT>(std::size(buttons));
        config.pButtons = buttons;
        config.nDefaultButton = 101;
        config.pfCallback = CloseChoiceDialogCallback;
        config.lpCallbackData =
            reinterpret_cast<LONG_PTR>(this);
        if (session_.state().settingsUsable)
        {
            config.pszVerificationText = L"记住我的选择";
        }

        int selected = 0;
        BOOL remember = FALSE;
        if (FAILED(TaskDialogIndirect(&config, &selected, nullptr, &remember)))
        {
            const int fallback =
                MessageBoxW(window_, L"选择“是”驻留托盘，选择“否”退出程序。",
                            kWindowTitle, MB_ICONQUESTION | MB_YESNOCANCEL);
            if (fallback == IDCANCEL)
            {
                return ClosePreference::Ask;
            }
            selected = fallback == IDYES ? 101 : 100;
        }
        if (selected != 100 && selected != 101)
        {
            return ClosePreference::Ask;
        }

        const ClosePreference choice =
            selected == 101 ? ClosePreference::Resident : ClosePreference::Exit;
        if (rememberSelection != nullptr)
        {
            *rememberSelection = remember != FALSE;
        }
        return choice;
    }

    void StartShutdownDeadline()
    {
        shutdownDeadlineCancelled_ =
            std::make_shared<std::atomic_bool>(false);
        const std::shared_ptr<std::atomic_bool> cancelled =
            shutdownDeadlineCancelled_;
        const auto deadline =
            std::chrono::steady_clock::now() + kShutdownDeadline;
        const auto statusAttemptDeadline =
            deadline - std::chrono::milliseconds(10);
        const UINT processExitCode =
            static_cast<UINT>(exitCode_);

        // Status recording is deliberately independent from the hard
        // enforcer. A blocked or failed file write cannot delay ExitProcess.
        try
        {
            std::thread([cancelled, statusAttemptDeadline] {
                std::this_thread::sleep_until(
                    statusAttemptDeadline);
                if (cancelled->load(std::memory_order_acquire))
                {
                    return;
                }
                try
                {
                    opa::WriteStatus(L"shutdown_timeout");
                }
                catch (...)
                {
                }
            }).detach();
        }
        catch (...)
        {
        }

        try
        {
            std::thread([cancelled, deadline, processExitCode] {
                std::this_thread::sleep_until(deadline);
                if (!cancelled->exchange(
                        true,
                        std::memory_order_acq_rel))
                {
                    ExitProcess(processExitCode);
                }
            }).detach();
        }
        catch (...)
        {
            ExitProcess(processExitCode);
        }
    }

    void BeginTermination(
        const int exitCode = 0,
        const bool savePlacement = false)
    {
        if (terminating_)
        {
            return;
        }
        terminating_ = true;
        exitCode_ = exitCode;
        MaskPassword();
        KillTimer(window_, kTimerProbe);
        KillTimer(window_, kTimerStartupUnlock);
        KillTimer(window_, kTimerSavedFeedback);
        KillTimer(window_, kTimerSidebarAnimation);
        RemoveTrayIcon();
        ShowWindow(window_, SW_HIDE);

        StartShutdownDeadline();
        const HWND target = window_;
        session_.beginShutdown([target] {
            static_cast<void>(PostMessageW(
                target,
                kMessageShutdownDrained,
                0,
                0));
        });
        if (savePlacement)
        {
            SavePlacementOnly();
        }
    }

    void FinishTermination()
    {
        if (!terminating_)
        {
            return;
        }
        if (shutdownDeadlineCancelled_)
        {
            if (shutdownDeadlineCancelled_->exchange(
                    true,
                    std::memory_order_acq_rel))
            {
                return;
            }
        }
        if (IsWindow(window_))
        {
            DestroyWindow(window_);
        }
    }

    void HandleClose(const bool directQuit)
    {
        if (terminating_)
        {
            return;
        }
        if (closeFlowActive_)
        {
            directQuitRequested_ =
                directQuitRequested_ || directQuit;
            if (directQuit &&
                closeChoiceDialog_ != nullptr)
            {
                static_cast<void>(PostMessageW(
                    closeChoiceDialog_,
                    TDM_CLICK_BUTTON,
                    100,
                    0));
            }
            return;
        }

        closeFlowActive_ = true;
        directQuitRequested_ = directQuit;
        struct ResetCloseFlow final
        {
            bool& active;
            bool& direct;
            ~ResetCloseFlow()
            {
                active = false;
                direct = false;
            }
        } resetCloseFlow{closeFlowActive_, directQuitRequested_};

        if (!ConfirmUnsavedChanges())
        {
            return;
        }

        const ClosePreference savedPreference =
            session_.state().settingsUsable && session_.state().settingsExist
                ? session_.state().savedSettings.closePreference
                : ClosePreference::Ask;
        bool rememberSelection = false;
        std::optional<ClosePreference> selected;
        if (!directQuitRequested_ &&
            savedPreference == ClosePreference::Ask)
        {
            const ClosePreference choice = AskCloseChoice(&rememberSelection);
            if (!directQuitRequested_ &&
                choice == ClosePreference::Ask)
            {
                return;
            }
            if (!directQuitRequested_)
            {
                selected = choice;
            }
        }
        const management::CloseDecision decision =
            session_.decideClose(
                directQuitRequested_,
                selected,
                directQuitRequested_ ? false : rememberSelection);
        if (decision.rememberError)
        {
            bannerOverride_ =
                L"本次关闭选择会立即生效，但无法记住：" +
                ToWideDiagnostic(*decision.rememberError, L"无法保存 settings.ini");
            UpdatePagePresentation();
        }
        if (decision.disposition == management::CloseDisposition::Resident)
        {
            SavePlacementOnly();
            MaskPassword();
            AddTrayIcon();
            ShowWindow(window_, SW_HIDE);
            return;
        }
        BeginTermination(0, true);
    }

    void HandleManagementEffect(management::ManagementEffect effect)
    {
        if (terminating_)
        {
            return;
        }
        if (const auto* probe = std::get_if<management::ProbeCompletedEffect>(&effect))
        {
            HandleProbeComplete(*probe);
            return;
        }
        if (const auto* unlock =
                std::get_if<management::UnlockCompletedEffect>(&effect))
        {
            HandleUnlockComplete(*unlock);
        }
    }

    void StartProbe()
    {
        if (terminating_ ||
            session_.state().probeRunning || session_.state().unlockRunning ||
            !IsWindowVisible(window_) || IsIconic(window_))
        {
            return;
        }
        if (!session_.startProbe())
        {
            return;
        }
        UpdatePagePresentation();
    }

    void HandleProbeComplete(const management::ProbeCompletedEffect& effect)
    {
        lastProbe_ = effect.result;
        SetWindowTextW(controls_.statusSummary, ProbeSummary(lastProbe_).c_str());
        RefreshLastResult();
        UpdateTechnicalDetails();
        UpdatePagePresentation();
    }

    void StartUnlock(const bool manual, const bool fromTray)
    {
        if (terminating_ ||
            session_.state().unlockRunning || !session_.state().settingsUsable ||
            !session_.state().settingsExist)
        {
            return;
        }
        if (IsDirty())
        {
            bannerOverride_ = L"请先保存并应用当前修改，再执行 Manual Unlock Test。";
            UpdatePagePresentation();
            return;
        }
        if (session_.state().savedSettings.password.empty())
        {
            if (!manual && !fromTray &&
                options_.exitAfterStartupUnlock)
            {
                const opa::application::Error error{
                    opa::application::ErrorCode::CredentialMissing};
                static_cast<void>(session_.recordLastResult(
                    opa::cli::StatusCode(error.code)));
                RefreshLastResult();
                BeginTermination(opa::cli::ExitCode(error.code));
                return;
            }
            SelectDestination(opa::management::ManagementDestination::AutomaticUnlock, true);
            return;
        }
        management::ManagementUnlockRequest request;
        request.origin =
            fromTray ? management::ManagementUnlockOrigin::ResidentSurface
                     : (manual ? management::ManagementUnlockOrigin::ManagementWindow
                               : management::ManagementUnlockOrigin::LoginStartup);
        request.exitWhenComplete =
            !manual && !fromTray &&
            options_.exitAfterStartupUnlock;
        request.timeoutOverride =
            std::chrono::seconds(session_.state().savedSettings.unlockTimeoutSeconds);
        if (!session_.startUnlock(std::move(request)))
        {
            return;
        }
        SetWindowTextW(controls_.statusSummary, L"正在尝试解锁 1Password…");
        UpdateControlState();
        UpdatePagePresentation();
    }

    void HandleUnlockComplete(const management::UnlockCompletedEffect& effect)
    {
        const int result = effect.result ? opa::cli::ExitCode(*effect.result)
                                         : opa::cli::ExitCode(effect.result.error().code);
        const std::wstring description = ResultDescription(result);
        SetWindowTextW(controls_.statusSummary, description.c_str());
        RefreshLastResult();

        if (effect.origin == management::ManagementUnlockOrigin::ResidentSurface ||
            (effect.origin == management::ManagementUnlockOrigin::LoginStartup &&
             result != 0))
        {
            ShowTrayNotification(result == 0 ? L"解锁操作完成" : L"自动解锁失败",
                                 description.c_str());
        }
        UpdateControlState();
        UpdatePagePresentation();
        if (effect.exitWhenComplete)
        {
            BeginTermination(result);
            return;
        }
        StartProbe();
    }

    void RepairStartup()
    {
        auto repaired = session_.repairStartup();
        if (repaired)
        {
            startupInspection_ = ToWindowsStartupState(*repaired);
            bannerOverride_ = L"Windows 启动项已修复。";
        }
        else
        {
            const std::wstring error =
                ToWideDiagnostic(repaired.error(), L"无法修复 Windows 启动项");
            UpdateStartupState();
            bannerOverride_ = L"修复启动项失败：" + error;
        }
        RefreshLastResult();
        UpdateControlState();
        UpdatePagePresentation();
    }

    void ReloadSettings()
    {
        MaskPassword();
        loadResult_ = LoadSettings();
        LoadInitialSettings();
        UpdateStartupState();
        UpdateControlState();
        StartProbe();
    }

    void ResetSettings()
    {
        TASKDIALOG_BUTTON button{100, L"重置 Settings File"};
        TASKDIALOGCONFIG config{};
        config.cbSize = sizeof(config);
        config.hwndParent = window_;
        config.hInstance = instance_;
        config.dwFlags =
            TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
        config.dwCommonButtons = TDCBF_CANCEL_BUTTON;
        config.pszWindowTitle = kWindowTitle;
        config.pszMainInstruction = L"重置 Settings File？";
        config.pszContent = L"这会清除密码和全部偏好，并同步移除不再需要的 Windows "
                            L"登录项。此操作无法撤销。";
        config.cButtons = 1;
        config.pButtons = &button;
        config.nDefaultButton = IDCANCEL;
        int selected = IDCANCEL;
        if (FAILED(TaskDialogIndirect(&config, &selected, nullptr, nullptr)) ||
            selected != 100)
        {
            return;
        }
        AppSettings defaults;
        CaptureWindowPlacement(defaults);
        std::wstring error;
        auto reset = session_.saveAndApply(defaults);
        if (!reset)
        {
            error = ToWideDiagnostic(reset.error(), L"无法重置 settings.ini");
            bannerOverride_ = L"重置失败：" + error;
            UpdatePagePresentation();
            return;
        }
        const bool startupReset = !reset->startupError.has_value();
        if (reset->startupError)
        {
            error = ToWideDiagnostic(*reset->startupError, L"无法删除旧启动项");
        }
        loadResult_.status = SettingsLoadStatus::Loaded;
        loadResult_.settings = reset->settings;
        loadResult_.error.clear();
        ReloadSettings();
        bannerOverride_ = startupReset ? L"设置已重置。"
                                       : L"设置已重置，但无法删除旧启动项：" + error;
        UpdatePagePresentation();
    }

    void OpenSettingsFolder() const
    {
        const std::wstring directory = ExecutableDirectory().wstring();
        ShellExecuteW(window_, L"open", directory.c_str(), nullptr, nullptr,
                      SW_SHOWNORMAL);
    }

    void AddTrayIcon()
    {
        if (terminating_ || trayAdded_)
        {
            return;
        }
        trayData_ = {};
        trayData_.cbSize = sizeof(trayData_);
        trayData_.hWnd = window_;
        trayData_.uID = kTrayIconId;
        trayData_.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
        trayData_.uCallbackMessage = kMessageTray;
        trayData_.hIcon = LoadIconW(instance_, MAKEINTRESOURCEW(IDI_APP_ICON));
        CopyNotificationText(trayData_.szTip, std::size(trayData_.szTip), kWindowTitle);
        if (Shell_NotifyIconW(NIM_ADD, &trayData_))
        {
            trayData_.uVersion = NOTIFYICON_VERSION_4;
            Shell_NotifyIconW(NIM_SETVERSION, &trayData_);
            trayAdded_ = true;
        }
    }

    void RemoveTrayIcon()
    {
        if (!trayAdded_)
        {
            return;
        }
        Shell_NotifyIconW(NIM_DELETE, &trayData_);
        trayAdded_ = false;
    }

    void ShowTrayNotification(const wchar_t* title, const wchar_t* message)
    {
        if (terminating_)
        {
            return;
        }
        AddTrayIcon();
        if (!trayAdded_)
        {
            return;
        }
        trayData_.uFlags = NIF_INFO;
        trayData_.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND;
        CopyNotificationText(trayData_.szInfoTitle, std::size(trayData_.szInfoTitle),
                             title);
        CopyNotificationText(trayData_.szInfo, std::size(trayData_.szInfo), message);
        Shell_NotifyIconW(NIM_MODIFY, &trayData_);
    }

    HBITMAP CreateMenuGlyphBitmap(const wchar_t glyph) const
    {
        const int size = Scale(16);
        const HDC screen = GetDC(window_);
        if (screen == nullptr)
        {
            return nullptr;
        }
        const HDC memory = CreateCompatibleDC(screen);
        const HBITMAP bitmap =
            memory != nullptr ? CreateCompatibleBitmap(screen, size, size) : nullptr;
        if (memory == nullptr || bitmap == nullptr)
        {
            if (memory != nullptr)
            {
                DeleteDC(memory);
            }
            ReleaseDC(window_, screen);
            return nullptr;
        }
        const HGDIOBJ oldBitmap = SelectObject(memory, bitmap);
        RECT bounds{0, 0, size, size};
        FillRect(memory, &bounds, GetSysColorBrush(COLOR_MENU));
        SetBkMode(memory, TRANSPARENT);
        SetTextColor(memory, GetSysColor(COLOR_MENUTEXT));
        const HFONT oldFont = static_cast<HFONT>(
            SelectObject(memory, navigationFont_ != nullptr ? navigationFont_ : font_));
        DrawTextW(memory, &glyph, 1, &bounds,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(memory, oldFont);
        SelectObject(memory, oldBitmap);
        DeleteDC(memory);
        ReleaseDC(window_, screen);
        return bitmap;
    }

    void ShowTrayMenu()
    {
        if (terminating_)
        {
            return;
        }
        POINT cursor{};
        GetCursorPos(&cursor);
        HMENU menu = CreatePopupMenu();
        if (menu == nullptr)
        {
            return;
        }
        AppendMenuW(menu, MF_STRING, IdTrayOpen, L"打开管理窗口");
        AppendMenuW(menu,
                    session_.state().unlockRunning ? MF_STRING | MF_GRAYED : MF_STRING,
                    IdTrayUnlock, L"立即尝试解锁");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        const std::wstring last =
            LastResultText(session_.state());
        AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, last.c_str());
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, IdTrayExit, L"退出程序");
        const std::array<HBITMAP, 3> glyphs = {
            CreateMenuGlyphBitmap(L'\xE8A7'),
            CreateMenuGlyphBitmap(L'\xE72E'),
            CreateMenuGlyphBitmap(L'\xE8BB'),
        };
        const std::array<UINT, 3> commands = {
            IdTrayOpen,
            IdTrayUnlock,
            IdTrayExit,
        };
        for (std::size_t index = 0; index < glyphs.size(); ++index)
        {
            if (glyphs[index] == nullptr)
            {
                continue;
            }
            MENUITEMINFOW information{};
            information.cbSize = sizeof(information);
            information.fMask = MIIM_BITMAP;
            information.hbmpItem = glyphs[index];
            SetMenuItemInfoW(menu, commands[index], FALSE, &information);
        }
        SetForegroundWindow(window_);
        TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_LEFTALIGN,
                       cursor.x, cursor.y, 0, window_, nullptr);
        DestroyMenu(menu);
        for (const HBITMAP glyph : glyphs)
        {
            if (glyph != nullptr)
            {
                DeleteObject(glyph);
            }
        }
        PostMessageW(window_, WM_NULL, 0, 0);
    }

    void HandleTrayMessage(const LPARAM lParam)
    {
        if (terminating_)
        {
            return;
        }
        const UINT event = static_cast<UINT>(LOWORD(lParam));
        if (event == WM_LBUTTONDBLCLK || event == NIN_SELECT || event == NIN_KEYSELECT)
        {
            ShowManagementWindow();
        }
        else if (event == WM_RBUTTONUP || event == WM_CONTEXTMENU)
        {
            ShowTrayMenu();
        }
    }

    void ShowManagementWindow()
    {
        if (terminating_)
        {
            return;
        }
        ShowWindow(window_, SW_RESTORE);
        ShowWindow(window_, SW_SHOW);
        SetForegroundWindow(window_);
        session_.enter(opa::management::ManagementEntryIntent::ResidentReopen);
        UpdatePagePresentation();
        StartProbe();
    }

    void SelectDestination(const opa::management::ManagementDestination destination,
                           const bool focusPassword = false)
    {
        const opa::management::ManagementDestination previous =
            session_.presentation().destination;
        pageScrollPositions_[DestinationIndex(previous)] = scrollPosition_;
        session_.selectDestination(destination);
        scrollPosition_ = pageScrollPositions_[DestinationIndex(destination)];
        SetScrollPos(controls_.pageHost, SB_VERT, scrollPosition_, TRUE);
        UpdatePagePresentation();
        if (focusPassword && controls_.password != nullptr)
        {
            SetFocus(controls_.password);
        }
    }

    void ExecuteOverviewAction()
    {
        switch (currentOverviewAction_)
        {
        case opa::management::PresentationAction::InspectDamagedSettings:
        case opa::management::PresentationAction::InspectStartup:
        case opa::management::PresentationAction::InspectTarget:
            SelectDestination(opa::management::ManagementDestination::Diagnostics);
            return;
        case opa::management::PresentationAction::FocusPassword:
            SelectDestination(opa::management::ManagementDestination::AutomaticUnlock, true);
            return;
        case opa::management::PresentationAction::RepairStartup:
            RepairStartup();
            return;
        case opa::management::PresentationAction::CancelUnlock:
            session_.cancelUnlock();
            UpdatePagePresentation();
            return;
        case opa::management::PresentationAction::ManualUnlockTest:
            StartUnlock(true, false);
            return;
        case opa::management::PresentationAction::SaveAndApply:
            SaveFromControls(true);
            return;
        case opa::management::PresentationAction::RequestFirstAuthorization:
        case opa::management::PresentationAction::RecoverPermission:
        case opa::management::PresentationAction::None:
            return;
        }
    }

    void DiscardDraft()
    {
        FillControls(session_.state().savedSettings);
        session_.updateDraft(session_.state().savedSettings);
        bannerOverride_.clear();
        UpdateControlState();
        UpdatePagePresentation();
    }

    void CopyDiagnostics() const
    {
        std::wstring text = L"Vault Auto Unlock 诊断\r\n";
        text.append(GetControlText(controls_.diagnosticsPaths));
        text.append(L"\r\n");
        text.append(GetControlText(controls_.technicalDetails));
        if (!OpenClipboard(window_))
        {
            return;
        }
        EmptyClipboard();
        const SIZE_T bytes = (text.size() + 1) * sizeof(wchar_t);
        const HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (memory != nullptr)
        {
            if (void* target = GlobalLock(memory); target != nullptr)
            {
                std::copy_n(text.c_str(), text.size() + 1,
                            static_cast<wchar_t*>(target));
                GlobalUnlock(memory);
                if (SetClipboardData(CF_UNICODETEXT, memory) == nullptr)
                {
                    GlobalFree(memory);
                }
            }
            else
            {
                GlobalFree(memory);
            }
        }
        CloseClipboard();
    }

    LRESULT HandleCommand(const WPARAM wParam, const LPARAM lParam)
    {
        if (terminating_)
        {
            return 0;
        }
        const int id = LOWORD(wParam);
        const int notification = HIWORD(wParam);
        switch (id)
        {
        case IdNavigationOverview:
            SelectDestination(opa::management::ManagementDestination::Overview);
            return 0;
        case IdNavigationAutomaticUnlock:
            SelectDestination(opa::management::ManagementDestination::AutomaticUnlock);
            return 0;
        case IdNavigationResidentMode:
            SelectDestination(opa::management::ManagementDestination::ResidentMode);
            return 0;
        case IdNavigationDiagnostics:
            SelectDestination(opa::management::ManagementDestination::Diagnostics);
            return 0;
        case IdSidebarToggle:
            ToggleSidebarPresentation();
            return 0;
        case IdOverviewAction:
            ExecuteOverviewAction();
            return 0;
        case IdDiscardDraft:
            DiscardDraft();
            return 0;
        case IdCopyDiagnostics:
            CopyDiagnostics();
            return 0;
        case IdShowPassword:
            TogglePasswordVisibility();
            return 0;
        case IdClearPassword:
            ClearPassword();
            return 0;
        case IdRefresh:
            StartProbe();
            return 0;
        case IdTechnicalToggle:
            Layout();
            return 0;
        case IdUnlockNow:
            StartUnlock(true, false);
            return 0;
        case IdCancelUnlock:
            session_.cancelUnlock();
            UpdatePagePresentation();
            return 0;
        case IdSaveApply:
            SaveFromControls(true);
            return 0;
        case IdRepairStartup:
            RepairStartup();
            return 0;
        case IdReloadSettings:
            if (ConfirmReloadDiscard())
            {
                ReloadSettings();
            }
            return 0;
        case IdOpenFolder:
            OpenSettingsFolder();
            return 0;
        case IdResetSettings:
            ResetSettings();
            return 0;
        case IdTrayOpen:
            ShowManagementWindow();
            return 0;
        case IdTrayUnlock:
            StartUnlock(true, true);
            return 0;
        case IdTrayExit:
            HandleClose(true);
            return 0;
        default:
            break;
        }

        if (!loadingControls_ &&
            (notification == EN_CHANGE || notification == BN_CLICKED ||
             notification == CBN_SELCHANGE) &&
            lParam != 0)
        {
            MarkEdited();
        }
        return 0;
    }

    void HandleTimer(const WPARAM timer)
    {
        if (terminating_)
        {
            return;
        }
        if (timer == kTimerProbe)
        {
            StartProbe();
            return;
        }
        if (timer == kTimerStartupUnlock)
        {
            KillTimer(window_, kTimerStartupUnlock);
            StartUnlock(false, false);
            return;
        }
        if (timer == kTimerSavedFeedback)
        {
            KillTimer(window_, kTimerSavedFeedback);
            session_.acknowledgeSaved();
            bannerOverride_.clear();
            UpdatePagePresentation();
            return;
        }
        if (timer == kTimerSidebarAnimation)
        {
            UpdateSidebarAnimation();
        }
    }

    void HandleDpiChanged(const WPARAM wParam, const LPARAM lParam)
    {
        dpi_ = LOWORD(wParam);
        const auto* suggested = reinterpret_cast<const RECT*>(lParam);
        SetWindowPos(window_, nullptr, suggested->left, suggested->top,
                     suggested->right - suggested->left,
                     suggested->bottom - suggested->top, SWP_NOZORDER | SWP_NOACTIVATE);
        CreateUiFont();
        ApplyFont();
        Layout();
    }

    void HandleMinMaxInfo(const LPARAM lParam) const
    {
        auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
        if (info == nullptr)
        {
            return;
        }
        info->ptMinTrackSize.x = Scale(640);
        info->ptMinTrackSize.y = Scale(480);
    }

    void HandleVerticalScroll(const WPARAM wParam)
    {
        if (controls_.pageHost == nullptr)
        {
            return;
        }
        SCROLLINFO info{};
        info.cbSize = sizeof(info);
        info.fMask = SIF_ALL;
        GetScrollInfo(controls_.pageHost, SB_VERT, &info);
        int position = info.nPos;
        switch (LOWORD(wParam))
        {
        case SB_LINEUP:
            position -= 24;
            break;
        case SB_LINEDOWN:
            position += 24;
            break;
        case SB_PAGEUP:
            position -= static_cast<int>(info.nPage);
            break;
        case SB_PAGEDOWN:
            position += static_cast<int>(info.nPage);
            break;
        case SB_THUMBTRACK:
            position = info.nTrackPos;
            break;
        case SB_TOP:
            position = info.nMin;
            break;
        case SB_BOTTOM:
            position = info.nMax;
            break;
        default:
            return;
        }
        const int maximum =
            (std::max)(info.nMin, info.nMax - static_cast<int>(info.nPage) + 1);
        position = std::clamp(position, info.nMin, maximum);
        if (position == scrollPosition_)
        {
            return;
        }
        scrollPosition_ = position;
        info.fMask = SIF_POS;
        info.nPos = position;
        SetScrollInfo(controls_.pageHost, SB_VERT, &info, TRUE);
        Layout();
    }

    void HandleMouseWheel(const WPARAM wParam)
    {
        if (controls_.pageHost == nullptr)
        {
            return;
        }
        const short delta = GET_WHEEL_DELTA_WPARAM(wParam);
        const int lines = delta / WHEEL_DELTA;
        for (int index = 0; index < std::abs(lines) * 3; ++index)
        {
            SendMessageW(controls_.pageHost, WM_VSCROLL,
                         lines > 0 ? SB_LINEUP : SB_LINEDOWN, 0);
        }
    }

    HINSTANCE instance_ = nullptr;
    HWND window_ = nullptr;
    Controls controls_;
    std::vector<HWND> allControls_;
    HWND passwordLabel_ = nullptr;
    HWND confirmLabel_ = nullptr;
    HWND delayLabel_ = nullptr;
    HWND timeoutLabel_ = nullptr;
    HWND closeLabel_ = nullptr;
    HWND tooltip_ = nullptr;
    HWND closeChoiceDialog_ = nullptr;

    HFONT font_ = nullptr;
    HFONT titleFont_ = nullptr;
    HFONT navigationFont_ = nullptr;
    bool ownsFont_ = false;
    UINT dpi_ = 96;
    int navigationWidth_ = kRegularNavigationWidth;
    int contentViewportHeight_ = 0;
    int contentHeight_ = 0;
    int scrollPosition_ = 0;
    int pageContentLeft_ = 0;
    int pageContentWidth_ = 0;
    std::array<int, 4> pageScrollPositions_{};
    opa::management::PresentationAction currentOverviewAction_ = opa::management::PresentationAction::None;
    bool highContrast_ = false;
    bool solidFallback_ = false;
    bool energySaverActive_ = false;
    ManagementWindowRenderer renderer_;
    std::optional<int> renderedSidebarToggleMode_;
    bool dividerDragging_ = false;
    bool dividerNativeAdjustmentActive_ = false;
    bool dividerNativeAdjustmentDirty_ = false;
    int sidebarDragStartCursorX_ = 0;
    int sidebarDragStartWidth_ = opa::domain::kSidebarDefaultExpandedWidth;
    opa::domain::SidebarPresentationPreference sidebarDragStartPreference_;
    bool sidebarAnimationActive_ = false;
    double sidebarAnimationStartWidth_ = opa::domain::kSidebarDefaultExpandedWidth;
    double animatedSidebarWidth_ = opa::domain::kSidebarDefaultExpandedWidth;
    int sidebarAnimationTargetWidth_ = opa::domain::kSidebarDefaultExpandedWidth;
    std::chrono::steady_clock::time_point sidebarAnimationStarted_{};

    management::ManagementSession& session_;
    WindowsManagementOperationHost& operationHost_;
    SettingsLoadResult loadResult_;
    StartupInspection startupInspection_;
    std::optional<ProbeResult> lastProbe_;
    ManagementWindowOptions options_;
    std::wstring bannerOverride_;

    bool loadingControls_ = false;
    bool trayAdded_ = false;
    bool closeFlowActive_ = false;
    bool directQuitRequested_ = false;
    bool terminating_ = false;
    int exitCode_ = 0;
    std::shared_ptr<std::atomic_bool> shutdownDeadlineCancelled_;
    NOTIFYICONDATAW trayData_{};
};

LRESULT CALLBACK WindowProcedure(const HWND window, const UINT message,
                                 const WPARAM wParam, const LPARAM lParam)
{
    WindowState* state =
        reinterpret_cast<WindowState*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE)
    {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        state = static_cast<WindowState*>(create->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
        return DefWindowProcW(window, message, wParam, lParam);
    }
    if (state != nullptr)
    {
        if (message == WM_CREATE)
        {
            state->Attach(window);
            return 0;
        }
        if (!state->attached())
        {
            return DefWindowProcW(window, message, wParam, lParam);
        }
        if (message == WM_NCDESTROY)
        {
            SetWindowLongPtrW(window, GWLP_USERDATA, 0);
            return DefWindowProcW(window, message, wParam, lParam);
        }
        return state->HandleMessage(message, wParam, lParam);
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

bool RegisterManagementWindowClass(const HINSTANCE instance)
{
    WNDCLASSEXW pageHostClass{};
    pageHostClass.cbSize = sizeof(pageHostClass);
    pageHostClass.style = CS_HREDRAW | CS_VREDRAW;
    pageHostClass.lpfnWndProc = DefWindowProcW;
    pageHostClass.hInstance = instance;
    pageHostClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    pageHostClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    pageHostClass.lpszClassName = kPageHostClassName;
    if (RegisterClassExW(&pageHostClass) == 0 &&
        GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
    {
        return false;
    }

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    windowClass.lpfnWndProc = WindowProcedure;
    windowClass.hInstance = instance;
    windowClass.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP_ICON));
    windowClass.hIconSm = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP_ICON));
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    windowClass.lpszClassName = kWindowClassName;
    if (RegisterClassExW(&windowClass) != 0)
    {
        return true;
    }
    return GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

RECT InitialWindowRectangle(const SettingsLoadResult& settings)
{
    RECT rectangle{};
    if (settings.status == SettingsLoadStatus::Loaded && settings.settings.window.valid)
    {
        rectangle.left = settings.settings.window.x;
        rectangle.top = settings.settings.window.y;
        rectangle.right = rectangle.left + settings.settings.window.width;
        rectangle.bottom = rectangle.top + settings.settings.window.height;
        if (MonitorFromRect(&rectangle, MONITOR_DEFAULTTONULL) != nullptr)
        {
            return rectangle;
        }
    }

    rectangle = {
        0,
        0,
        960,
        680,
    };
    AdjustWindowRectEx(&rectangle, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, FALSE, 0);
    const int width = rectangle.right - rectangle.left;
    const int height = rectangle.bottom - rectangle.top;
    rectangle.left = (GetSystemMetrics(SM_CXSCREEN) - width) / 2;
    rectangle.top = (GetSystemMetrics(SM_CYSCREEN) - height) / 2;
    rectangle.right = rectangle.left + width;
    rectangle.bottom = rectangle.top + height;
    return rectangle;
}

bool HasVisibleSavedPlacement(const SettingsLoadResult& settings)
{
    if (settings.status != SettingsLoadStatus::Loaded ||
        !settings.settings.window.valid)
    {
        return false;
    }
    RECT rectangle{
        settings.settings.window.x,
        settings.settings.window.y,
        settings.settings.window.x + settings.settings.window.width,
        settings.settings.window.y + settings.settings.window.height,
    };
    return MonitorFromRect(&rectangle, MONITOR_DEFAULTTONULL) != nullptr;
}

void SizeNewWindowForCurrentDpi(const HWND window)
{
    const UINT dpi = GetDpiForWindow(window);
    RECT desired{
        0,
        0,
        MulDiv(960, static_cast<int>(dpi), 96),
        MulDiv(680, static_cast<int>(dpi), 96),
    };
    AdjustWindowRectExForDpi(&desired, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, FALSE, 0,
                             dpi);

    const HMONITOR monitor = MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO information{};
    information.cbSize = sizeof(information);
    if (!GetMonitorInfoW(monitor, &information))
    {
        return;
    }
    const int workWidth = information.rcWork.right - information.rcWork.left;
    const int workHeight = information.rcWork.bottom - information.rcWork.top;
    const int availableWidth = workWidth * 85 / 100;
    const int availableHeight = workHeight * 85 / 100;
    const int width =
        (std::min)(static_cast<int>(desired.right - desired.left), availableWidth);
    const int height =
        (std::min)(static_cast<int>(desired.bottom - desired.top), availableHeight);
    const int x = information.rcWork.left +
                  (information.rcWork.right - information.rcWork.left - width) / 2;
    const int y = information.rcWork.top +
                  (information.rcWork.bottom - information.rcWork.top - height) / 2;
    SetWindowPos(window, nullptr, x, y, width, height, SWP_NOACTIVATE | SWP_NOZORDER);
}

} // namespace

int RunManagementWindow(const ManagementWindowOptions& options)
{
    const HANDLE mutex = CreateMutexW(nullptr, FALSE, kUiMutexName);
    if (mutex == nullptr)
    {
        opa::WriteStatus(L"fatal_UIMutex");
        return 70;
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS)
    {
        if (!options.startHidden)
        {
            if (const HWND existing = FindWindowW(kWindowClassName, nullptr);
                existing != nullptr)
            {
                PostMessageW(existing, kMessageShowWindow, 0, 0);
            }
        }
        CloseHandle(mutex);
        return 0;
    }

    INITCOMMONCONTROLSEX commonControls{};
    commonControls.dwSize = sizeof(commonControls);
    commonControls.dwICC =
        ICC_STANDARD_CLASSES | ICC_UPDOWN_CLASS | ICC_BAR_CLASSES;
    InitCommonControlsEx(&commonControls);

    const HINSTANCE instance = GetModuleHandleW(nullptr);
    if (!RegisterManagementWindowClass(instance))
    {
        CloseHandle(mutex);
        opa::WriteStatus(L"fatal_WindowClass");
        return 70;
    }

    SettingsLoadResult settings = LoadSettings();
    const bool restoreSavedPlacement = HasVisibleSavedPlacement(settings);
    const RECT rectangle = InitialWindowRectangle(settings);
    WindowsSettingsStore settingsStore;
    WindowsStartupRegistration startupRegistration;
    WindowsLastResultStore lastResultStore;
    WindowsCurrentStateProbe currentStateProbe;
    WindowsUnlockAttemptRunner unlockAttemptRunner;
    WindowsManagementOperationHost operationHost;
    management::ManagementSession session(settingsStore, startupRegistration,
                                          currentStateProbe, unlockAttemptRunner,
                                          operationHost, &lastResultStore);
    WindowState state(instance, std::move(settings), options, session, operationHost);
    const HWND window = CreateWindowExW(
        0, kWindowClassName, kWindowTitle, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        rectangle.left, rectangle.top, rectangle.right - rectangle.left,
        rectangle.bottom - rectangle.top, nullptr, nullptr, instance, &state);
    if (window == nullptr)
    {
        CloseHandle(mutex);
        opa::WriteStatus(L"fatal_WindowCreate");
        return 70;
    }
    if (!options.startHidden)
    {
        ShowWindow(window, SW_SHOW);
        if (!restoreSavedPlacement)
        {
            SizeNewWindowForCurrentDpi(window);
        }
        UpdateWindow(window);
        if (options.focusPassword && state.passwordControl() != nullptr)
        {
            SetFocus(state.passwordControl());
        }
    }
    else if (!restoreSavedPlacement)
    {
        SizeNewWindowForCurrentDpi(window);
    }

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0)
    {
        if (!IsDialogMessageW(window, &message))
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    CloseHandle(mutex);
    return static_cast<int>(message.wParam);
}

void ShowBackgroundNotification(const wchar_t* title, const wchar_t* message)
{
    const HWND window =
        CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, nullptr,
                        nullptr, GetModuleHandleW(nullptr), nullptr);
    if (window == nullptr)
    {
        return;
    }

    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = window;
    data.uID = kTrayIconId;
    data.uFlags = NIF_ICON | NIF_TIP;
    data.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_APP_ICON));
    CopyNotificationText(data.szTip, std::size(data.szTip), kWindowTitle);
    if (Shell_NotifyIconW(NIM_ADD, &data))
    {
        data.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &data);
        data.uFlags = NIF_INFO;
        data.dwInfoFlags = NIIF_WARNING | NIIF_NOSOUND;
        CopyNotificationText(data.szInfoTitle, std::size(data.szInfoTitle), title);
        CopyNotificationText(data.szInfo, std::size(data.szInfo), message);
        Shell_NotifyIconW(NIM_MODIFY, &data);
        std::this_thread::sleep_for(std::chrono::seconds(5));
        Shell_NotifyIconW(NIM_DELETE, &data);
    }
    DestroyWindow(window);
}

int RunStartupMode()
{
    const SettingsLoadResult loaded = LoadSettings();
    if (loaded.status != SettingsLoadStatus::Loaded)
    {
        opa::WriteStatus(L"startup_settings_unavailable");
        ShowBackgroundNotification(L"自动解锁未启动",
                                   loaded.status == SettingsLoadStatus::Missing
                                       ? L"请打开管理窗口设置并保存密码。"
                                       : L"请打开管理窗口检查 Settings File。");
        return loaded.status == SettingsLoadStatus::Missing ? 4 : 64;
    }

    const AppSettings& settings = loaded.settings;
    const opa::application::StartupPlan plan = opa::application::PlanStartup(settings);
    if (!plan.automaticUnlock && !plan.residentMode)
    {
        opa::WriteStatus(L"startup_disabled");
        return 0;
    }
    if (plan.residentMode)
    {
        ManagementWindowOptions options;
        options.startHidden = true;
        options.startUnlockAfterDelay = plan.automaticUnlock;
        return RunManagementWindow(options);
    }

    ManagementWindowOptions options;
    options.startHidden = true;
    options.startUnlockAfterDelay = true;
    options.exitAfterStartupUnlock = true;
    return RunManagementWindow(options);
}

} // namespace opa::windows
