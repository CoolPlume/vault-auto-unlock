#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <commctrl.h>
#include <conio.h>
#include <dwmapi.h>
#include <objbase.h>
#include <oleauto.h>
#include <shellapi.h>
#include <uiautomation.h>
#include <wrl/client.h>

#include <algorithm>
#include <climits>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <cwctype>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#include "application/application_core.h"
#include "application/launch/launch_plan.h"
#include "application/unlock_service.h"
#include "entrypoints/cli/cli_contract.h"
#include "platform/windows/application_windows.h"
#include "platform/windows/application_services_windows.h"
#if !defined(OPA_WINUI_HOST)
#include "platform/windows/management_window_windows.h"
#endif
#include "platform/windows/process_verify.h"
#include "platform/windows/resources.h"
#include "platform/windows/settings_windows.h"
#include "platform/windows/unlock_platform_windows.h"
#include "secure_storage.h"

#if !defined(_MSVC_LANG) || _MSVC_LANG < 202400L
#error VaultAutoUnlock requires MSVC C++ latest mode (C++26 draft).
#endif

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "uuid.lib")

using Microsoft::WRL::ComPtr;

namespace {

constexpr wchar_t kMainWindowClass[] = L"Chrome_WidgetWin_1";
constexpr wchar_t kRendererWindowClass[] = L"Chrome_RenderWidgetHostHWND";
constexpr wchar_t kRendererRootWindowClass[] = L"Chrome_WidgetWin_0";
constexpr wchar_t kRootWebAreaAutomationId[] = L"RootWebArea";
constexpr wchar_t kLockFormAutomationId[] = L"root";
constexpr wchar_t kChineseLockTitle[] = L"锁定屏幕 — 1Password";
constexpr wchar_t kEnglishLockTitle[] = L"Lock Screen — 1Password";
constexpr wchar_t kChinesePasswordName[] = L"输入你的密码";
constexpr wchar_t kEnglishPasswordName[] = L"Enter your password";
constexpr wchar_t kChineseUnlockedSuffix[] = L"所有项目 — 1Password";
constexpr wchar_t kEnglishUnlockedSuffix[] = L"All Items — 1Password";
constexpr wchar_t kAppUserModelId[] =
    L"Agilebits.1Password_amwd9z03whsfe!Agilebits.OnePassword";

constexpr DWORD kDisallowedGuiThreadFlags = 0x001E;
constexpr UINT kMessageTimeoutMilliseconds = 1000;
constexpr DWORD kAutomationProviderTimeoutMilliseconds = 1000;
class ComApartment final {
public:
    explicit ComApartment(const DWORD model) noexcept
        : result_(CoInitializeEx(nullptr, model)),
          initialized_(SUCCEEDED(result_)) {}

    ~ComApartment() {
        if (initialized_) {
            CoUninitialize();
        }
    }

    ComApartment(const ComApartment&) = delete;
    ComApartment& operator=(const ComApartment&) = delete;

    [[nodiscard]] HRESULT result() const noexcept { return result_; }
    bool ok() const noexcept { return initialized_; }

private:
    HRESULT result_;
    bool initialized_;
};

class UniqueHandle final {
public:
    UniqueHandle() noexcept = default;
    explicit UniqueHandle(const HANDLE handle) noexcept : handle_(handle) {}
    ~UniqueHandle() {
        if (handle_ && handle_ != INVALID_HANDLE_VALUE) {
            CloseHandle(handle_);
        }
    }
    UniqueHandle(const UniqueHandle&) = delete;
    UniqueHandle& operator=(const UniqueHandle&) = delete;
    UniqueHandle(UniqueHandle&& other) noexcept
        : handle_(std::exchange(other.handle_, nullptr)) {}
    UniqueHandle& operator=(UniqueHandle&& other) noexcept {
        if (this != &other) {
            if (handle_ && handle_ != INVALID_HANDLE_VALUE) {
                CloseHandle(handle_);
            }
            handle_ = std::exchange(other.handle_, nullptr);
        }
        return *this;
    }
    HANDLE get() const noexcept { return handle_; }
    explicit operator bool() const noexcept {
        return handle_ && handle_ != INVALID_HANDLE_VALUE;
    }

private:
    HANDLE handle_ = nullptr;
};

class SecureBstr final {
public:
    SecureBstr(const wchar_t* value, const UINT length) noexcept
        : value_(SysAllocStringLen(value, length)) {}
    ~SecureBstr() {
        reset();
    }
    SecureBstr(const SecureBstr&) = delete;
    SecureBstr& operator=(const SecureBstr&) = delete;
    BSTR get() const noexcept { return value_; }
    explicit operator bool() const noexcept { return value_ != nullptr; }

private:
    void reset() noexcept {
        if (value_) {
            const UINT bytes = SysStringByteLen(value_);
            SecureZeroMemory(value_, static_cast<SIZE_T>(bytes) + sizeof(wchar_t));
            SysFreeString(value_);
            value_ = nullptr;
        }
    }
    BSTR value_ = nullptr;
};

struct UnlockTarget {
    HWND window = nullptr;
    DWORD topLevelProcessId = 0;
    DWORD elementProcessId = 0;
    std::wstring windowTitle;
    std::vector<int> documentRuntimeId;
    std::vector<int> passwordRuntimeId;
    std::vector<int> formRuntimeId;
};

struct Inspection {
    int rawPasswordElementCount = 0;
    int officialDocumentWindowCount = 0;
    int supportedLockWindowCount = 0;
    int knownUnlockedWindowCount = 0;
    bool hasSupportedLockWindow = false;
    bool hasClearlyUnlockedWindow = false;
    bool hasAmbiguousOfficialWindows = false;
    std::vector<UnlockTarget> compatibleTargets;
};

struct RefreshedTarget {
    ComPtr<IUIAutomationElement> passwordElement;
    ComPtr<IUIAutomationValuePattern> valuePattern;
};

void ConfigureAutomationTimeouts(
    IUIAutomation* automation) noexcept {
    if (automation == nullptr) {
        return;
    }
    ComPtr<IUIAutomation2> boundedAutomation;
    if (SUCCEEDED(automation->QueryInterface(
            IID_PPV_ARGS(&boundedAutomation))) &&
        boundedAutomation) {
        static_cast<void>(
            boundedAutomation->put_ConnectionTimeout(
                kAutomationProviderTimeoutMilliseconds));
        static_cast<void>(
            boundedAutomation->put_TransactionTimeout(
                kAutomationProviderTimeoutMilliseconds));
    }
}

std::wstring Trim(std::wstring value) {
    auto isSpace = [](const wchar_t character) {
        return std::iswspace(static_cast<wint_t>(character)) != 0;
    };
    value.erase(value.begin(),
                std::find_if_not(value.begin(), value.end(), isSpace));
    value.erase(std::find_if_not(value.rbegin(), value.rend(), isSpace).base(),
                value.end());
    return value;
}

bool EndsWith(const std::wstring_view value, const std::wstring_view suffix) noexcept {
    return value.size() >= suffix.size() &&
           value.substr(value.size() - suffix.size()) == suffix;
}

bool IsSupportedLockTitle(const std::wstring_view title) noexcept {
    return title == kChineseLockTitle || title == kEnglishLockTitle;
}

bool IsKnownUnlockedTitle(const std::wstring_view title) noexcept {
    return !title.empty() && !IsSupportedLockTitle(title) &&
           (EndsWith(title, kChineseUnlockedSuffix) ||
            EndsWith(title, kEnglishUnlockedSuffix));
}

std::wstring GetWindowClassName(const HWND window) {
    wchar_t buffer[256] = {};
    const int length =
        GetClassNameW(window, buffer, static_cast<int>(std::size(buffer)));
    return length > 0 ? std::wstring(buffer, static_cast<size_t>(length))
                      : std::wstring();
}

std::wstring GetTopWindowTitle(const HWND window) {
    const int length = GetWindowTextLengthW(window);
    if (length <= 0) {
        return {};
    }
    std::vector<wchar_t> buffer(static_cast<size_t>(length) + 1, L'\0');
    const int copied =
        GetWindowTextW(window, buffer.data(), static_cast<int>(buffer.size()));
    return copied > 0
               ? std::wstring(buffer.data(), static_cast<size_t>(copied))
               : std::wstring();
}

bool IsWindowCloaked(const HWND window) noexcept {
    DWORD cloaked = 0;
    const HRESULT result = DwmGetWindowAttribute(
        window, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
    return SUCCEEDED(result) && cloaked != 0;
}

BOOL CALLBACK CollectTopLevelWindow(const HWND window, const LPARAM parameter) {
    auto* windows =
        reinterpret_cast<std::vector<HWND>*>(static_cast<LONG_PTR>(parameter));
    if (windows) {
        windows->push_back(window);
    }
    return TRUE;
}

std::vector<HWND> EnumerateTopLevelWindows() {
    std::vector<HWND> windows;
    EnumWindows(CollectTopLevelWindow,
                static_cast<LPARAM>(reinterpret_cast<LONG_PTR>(&windows)));
    return windows;
}

bool GetElementString(IUIAutomationElement* element,
                      HRESULT (STDMETHODCALLTYPE IUIAutomationElement::*getter)(
                          BSTR*),
                      std::wstring& output) {
    output.clear();
    if (!element) {
        return false;
    }
    BSTR value = nullptr;
    if (const auto result = (element->*getter)(&value); FAILED(result)) {
        if (value) {
            SysFreeString(value);
        }
        return false;
    }
    if (value) {
        output.assign(value, SysStringLen(value));
        SysFreeString(value);
    }
    return true;
}

bool GetElementName(IUIAutomationElement* element, std::wstring& output) {
    return GetElementString(
        element, &IUIAutomationElement::get_CurrentName, output);
}

bool GetElementAutomationId(IUIAutomationElement* element,
                            std::wstring& output) {
    return GetElementString(
        element, &IUIAutomationElement::get_CurrentAutomationId, output);
}

bool GetRuntimeId(IUIAutomationElement* element, std::vector<int>& output) {
    output.clear();
    if (!element) {
        return false;
    }

    SAFEARRAY* array = nullptr;
    if (FAILED(element->GetRuntimeId(&array)) || !array) {
        if (array) {
            SafeArrayDestroy(array);
        }
        return false;
    }

    bool success = false;
    if (SafeArrayGetDim(array) == 1) {
        LONG lower = 0;
        LONG upper = -1;
        VARTYPE type = VT_EMPTY;
        if (SUCCEEDED(SafeArrayGetLBound(array, 1, &lower)) &&
            SUCCEEDED(SafeArrayGetUBound(array, 1, &upper)) &&
            SUCCEEDED(SafeArrayGetVartype(array, &type)) && type == VT_I4 &&
            upper >= lower && upper - lower + 1 <= 128) {
            void* raw = nullptr;
            if (SUCCEEDED(SafeArrayAccessData(array, &raw)) && raw) {
                const auto count =
                    static_cast<size_t>(upper - lower + static_cast<LONG>(1));
                const auto* values = static_cast<const int*>(raw);
                output.assign(values, values + count);
                SafeArrayUnaccessData(array);
                success = !output.empty();
            }
        }
    }

    SafeArrayDestroy(array);
    if (!success) {
        output.clear();
    }
    return success;
}

bool RuntimeIdsEqual(const std::vector<int>& left,
                     const std::vector<int>& right) noexcept {
    return !left.empty() && left == right;
}

bool CreateStringPropertyCondition(IUIAutomation* automation,
                                   PROPERTYID property,
                                   const wchar_t* value,
                                   ComPtr<IUIAutomationCondition>& condition) {
    condition.Reset();
    if (!automation || !value) {
        return false;
    }
    VARIANT propertyValue;
    VariantInit(&propertyValue);
    propertyValue.vt = VT_BSTR;
    propertyValue.bstrVal = SysAllocString(value);
    if (!propertyValue.bstrVal) {
        return false;
    }
    const HRESULT result = automation->CreatePropertyCondition(
        property, propertyValue, &condition);
    VariantClear(&propertyValue);
    return SUCCEEDED(result) && condition;
}

bool CreateBooleanPropertyCondition(IUIAutomation* automation,
                                    PROPERTYID property,
                                    bool value,
                                    ComPtr<IUIAutomationCondition>& condition) {
    condition.Reset();
    if (!automation) {
        return false;
    }
    VARIANT propertyValue;
    VariantInit(&propertyValue);
    propertyValue.vt = VT_BOOL;
    propertyValue.boolVal = value ? VARIANT_TRUE : VARIANT_FALSE;
    return SUCCEEDED(automation->CreatePropertyCondition(
               property, propertyValue, &condition)) &&
           condition;
}

ComPtr<IUIAutomationElement> FindRootDocument(IUIAutomation* automation,
                                              IUIAutomationElement* root,
                                              const DWORD expectedProcessId,
                                              const std::wstring_view expectedTitle,
                                              const std::stop_token stopToken) {
    ComPtr<IUIAutomationElement> result;
    if (!automation || !root || expectedTitle.empty() ||
        stopToken.stop_requested()) {
        return result;
    }

    ComPtr<IUIAutomationCondition> condition;
    if (!CreateStringPropertyCondition(automation,
                                       UIA_AutomationIdPropertyId,
                                       kRootWebAreaAutomationId,
                                       condition)) {
        return result;
    }

    ComPtr<IUIAutomationElementArray> elements;
    if (FAILED(root->FindAll(TreeScope_Descendants, condition.Get(), &elements)) ||
        !elements) {
        return result;
    }

    int length = 0;
    if (FAILED(elements->get_Length(&length)) || length <= 0 || length > 64) {
        return result;
    }

    int matching = 0;
    for (int index = 0; index < length; ++index) {
        if (stopToken.stop_requested()) {
            return {};
        }
        ComPtr<IUIAutomationElement> candidate;
        if (FAILED(elements->GetElement(index, &candidate)) || !candidate) {
            return {};
        }

        CONTROLTYPEID controlType = 0;
        int processId = 0;
        std::wstring name;
        std::wstring automationId;
        if (FAILED(candidate->get_CurrentControlType(&controlType)) ||
            FAILED(candidate->get_CurrentProcessId(&processId)) ||
            !GetElementName(candidate.Get(), name) ||
            !GetElementAutomationId(candidate.Get(), automationId)) {
            return {};
        }

        if (controlType == UIA_DocumentControlTypeId &&
            processId == static_cast<int>(expectedProcessId) &&
            automationId == kRootWebAreaAutomationId &&
            name == expectedTitle) {
            ++matching;
            result = candidate;
        }
    }

    if (matching != 1) {
        result.Reset();
    }
    return result;
}

bool GetWritableValuePattern(
    IUIAutomationElement* element,
    ComPtr<IUIAutomationValuePattern>& valuePattern) {
    valuePattern.Reset();
    if (!element) {
        return false;
    }

    ComPtr<IUnknown> unknown;
    if (FAILED(element->GetCurrentPattern(UIA_ValuePatternId, &unknown)) ||
        !unknown ||
        FAILED(unknown.As(&valuePattern)) || !valuePattern) {
        return false;
    }

    BOOL readOnly = TRUE;
    return SUCCEEDED(valuePattern->get_CurrentIsReadOnly(&readOnly)) &&
           readOnly == FALSE;
}

bool IsCompatibleLockPasswordElement(
    IUIAutomation* automation,
    IUIAutomationElement* element,
    IUIAutomationElement* expectedDocument,
    const DWORD expectedProcessId,
    ComPtr<IUIAutomationValuePattern>& valuePattern,
    ComPtr<IUIAutomationElement>& formElement,
    const std::stop_token stopToken) {
    valuePattern.Reset();
    formElement.Reset();
    if (!automation || !element || !expectedDocument ||
        stopToken.stop_requested()) {
        return false;
    }

    BOOL isPassword = FALSE;
    BOOL isEnabled = FALSE;
    BOOL isOffscreen = TRUE;
    BOOL isFocusable = FALSE;
    CONTROLTYPEID controlType = 0;
    int processId = 0;
    std::wstring name;
    if (std::wstring automationId;
        FAILED(element->get_CurrentIsPassword(&isPassword)) ||
        FAILED(element->get_CurrentIsEnabled(&isEnabled)) ||
        FAILED(element->get_CurrentIsOffscreen(&isOffscreen)) ||
        FAILED(element->get_CurrentIsKeyboardFocusable(&isFocusable)) ||
        FAILED(element->get_CurrentControlType(&controlType)) ||
        FAILED(element->get_CurrentProcessId(&processId)) ||
        !GetElementAutomationId(element, automationId) ||
        !GetElementName(element, name) || isPassword == FALSE ||
        isEnabled == FALSE || isOffscreen != FALSE || isFocusable == FALSE ||
        controlType != UIA_EditControlTypeId ||
        processId != static_cast<int>(expectedProcessId) ||
        !automationId.empty() ||
        (name != kChinesePasswordName && name != kEnglishPasswordName) ||
        !GetWritableValuePattern(element, valuePattern)) {
        valuePattern.Reset();
        return false;
    }

    if (stopToken.stop_requested()) {
        valuePattern.Reset();
        return false;
    }
    ComPtr<IUIAutomationTreeWalker> walker;
    if (FAILED(automation->get_ControlViewWalker(&walker)) || !walker) {
        valuePattern.Reset();
        return false;
    }

    ComPtr<IUIAutomationElement> parent;
    if (FAILED(walker->GetParentElement(element, &parent)) || !parent) {
        valuePattern.Reset();
        return false;
    }

    CONTROLTYPEID parentType = 0;
    int parentProcessId = 0;
    if (std::wstring parentAutomationId;
        FAILED(parent->get_CurrentControlType(&parentType)) ||
        FAILED(parent->get_CurrentProcessId(&parentProcessId)) ||
        !GetElementAutomationId(parent.Get(), parentAutomationId) ||
        parentType != UIA_GroupControlTypeId ||
        parentProcessId != static_cast<int>(expectedProcessId) ||
        parentAutomationId != kLockFormAutomationId) {
        valuePattern.Reset();
        return false;
    }

    ComPtr<IUIAutomationElement> document;
    if (stopToken.stop_requested()) {
        valuePattern.Reset();
        return false;
    }
    if (FAILED(walker->GetParentElement(parent.Get(), &document)) || !document) {
        valuePattern.Reset();
        return false;
    }

    BOOL sameDocument = FALSE;
    if (FAILED(automation->CompareElements(
            document.Get(), expectedDocument, &sameDocument)) ||
        sameDocument == FALSE) {
        valuePattern.Reset();
        return false;
    }

    formElement = parent;
    return true;
}

ComPtr<IUIAutomationElement> FindPasswordElementByRuntimeId(
    IUIAutomation* automation,
    IUIAutomationElement* document,
    const std::vector<int>& expectedRuntimeId,
    const std::stop_token stopToken) {
    ComPtr<IUIAutomationElement> result;
    if (!automation || !document || expectedRuntimeId.empty() ||
        stopToken.stop_requested()) {
        return result;
    }

    ComPtr<IUIAutomationCondition> condition;
    if (!CreateBooleanPropertyCondition(
            automation, UIA_IsPasswordPropertyId, true, condition)) {
        return result;
    }

    ComPtr<IUIAutomationElementArray> elements;
    if (FAILED(document->FindAll(
            TreeScope_Descendants, condition.Get(), &elements)) ||
        !elements) {
        return result;
    }

    int length = 0;
    if (FAILED(elements->get_Length(&length)) || length < 0 || length > 128) {
        return result;
    }

    int matching = 0;
    for (int index = 0; index < length; ++index) {
        if (stopToken.stop_requested()) {
            return {};
        }
        ComPtr<IUIAutomationElement> candidate;
        if (FAILED(elements->GetElement(index, &candidate)) || !candidate) {
            return {};
        }
        if (std::vector<int> runtimeId; GetRuntimeId(candidate.Get(), runtimeId) &&
            RuntimeIdsEqual(runtimeId, expectedRuntimeId)) {
            ++matching;
            result = candidate;
        }
    }

    if (matching != 1) {
        result.Reset();
    }
    return result;
}

bool RevalidateLockTarget(IUIAutomation* automation,
                          const UnlockTarget& target,
                          RefreshedTarget& refreshed,
                          const std::stop_token stopToken) {
    refreshed.passwordElement.Reset();
    refreshed.valuePattern.Reset();
    if (!automation || !target.window || target.topLevelProcessId == 0 ||
        target.elementProcessId != target.topLevelProcessId ||
        stopToken.stop_requested()) {
        return false;
    }

    DWORD currentProcessId = 0;
    if (GetWindowThreadProcessId(target.window, &currentProcessId) == 0 ||
        currentProcessId != target.topLevelProcessId ||
        !opa::VerifyProcess(target.topLevelProcessId).has_value() ||
        !IsWindow(target.window) || !IsWindowVisible(target.window) ||
        IsWindowCloaked(target.window) ||
        GetWindowClassName(target.window) != kMainWindowClass) {
        return false;
    }

    const std::wstring currentTitle = Trim(GetTopWindowTitle(target.window));
    if (currentTitle != target.windowTitle ||
        !IsSupportedLockTitle(currentTitle)) {
        return false;
    }

    ComPtr<IUIAutomationElement> root;
    if (FAILED(automation->ElementFromHandle(target.window, &root)) || !root) {
        return false;
    }

    const ComPtr<IUIAutomationElement> document = FindRootDocument(
        automation,
        root.Get(),
        target.topLevelProcessId,
        currentTitle,
        stopToken);
    if (std::vector<int> documentRuntimeId;
        !document || !GetRuntimeId(document.Get(), documentRuntimeId) ||
        !RuntimeIdsEqual(documentRuntimeId, target.documentRuntimeId)) {
        return false;
    }

    const ComPtr<IUIAutomationElement> passwordElement =
        FindPasswordElementByRuntimeId(automation,
                                       document.Get(),
                                       target.passwordRuntimeId,
                                       stopToken);
    ComPtr<IUIAutomationValuePattern> valuePattern;
    ComPtr<IUIAutomationElement> formElement;
    if (!passwordElement ||
        !IsCompatibleLockPasswordElement(automation,
                                         passwordElement.Get(),
                                         document.Get(),
                                         target.elementProcessId,
                                         valuePattern,
                                         formElement,
                                         stopToken)) {
        return false;
    }

    if (std::vector<int> formRuntimeId;
        !GetRuntimeId(formElement.Get(), formRuntimeId) ||
        !RuntimeIdsEqual(formRuntimeId, target.formRuntimeId)) {
        return false;
    }

    DWORD finalProcessId = 0;
    if (GetWindowThreadProcessId(target.window, &finalProcessId) == 0 ||
        finalProcessId != target.topLevelProcessId) {
        return false;
    }

    refreshed.passwordElement = passwordElement;
    refreshed.valuePattern = valuePattern;
    return true;
}

Inspection InspectOnePassword(
    IUIAutomation* automation,
    const std::stop_token stopToken) {
    Inspection result;
    if (!automation || stopToken.stop_requested()) {
        return result;
    }

    const auto verifiedProcesses = opa::GetVerifiedProcesses();
    if (verifiedProcesses.empty()) {
        return result;
    }

    for (const HWND window : EnumerateTopLevelWindows()) {
        if (stopToken.stop_requested()) {
            return result;
        }
        DWORD processId = 0;
        if (GetWindowThreadProcessId(window, &processId) == 0 ||
            verifiedProcesses.find(processId) == verifiedProcesses.end() ||
            !IsWindow(window) ||
            !IsWindowVisible(window) || IsWindowCloaked(window) ||
            GetWindowClassName(window) != kMainWindowClass) {
            continue;
        }

        const std::wstring title = Trim(GetTopWindowTitle(window));
        if (title.empty()) {
            continue;
        }

        ComPtr<IUIAutomationElement> root;
        if (FAILED(automation->ElementFromHandle(window, &root)) || !root) {
            continue;
        }

        ComPtr<IUIAutomationElement> document =
            FindRootDocument(
                automation,
                root.Get(),
                processId,
                title,
                stopToken);
        if (!document) {
            continue;
        }

        ++result.officialDocumentWindowCount;
        if (IsKnownUnlockedTitle(title)) {
            ++result.knownUnlockedWindowCount;
            continue;
        }

        if (!IsSupportedLockTitle(title)) {
            continue;
        }

        ++result.supportedLockWindowCount;
        result.hasSupportedLockWindow = true;

        ComPtr<IUIAutomationCondition> passwordCondition;
        if (!CreateBooleanPropertyCondition(
                automation,
                UIA_IsPasswordPropertyId,
                true,
                passwordCondition)) {
            continue;
        }

        ComPtr<IUIAutomationElementArray> passwordElements;
        if (FAILED(document->FindAll(TreeScope_Descendants,
                                     passwordCondition.Get(),
                                     &passwordElements)) ||
            !passwordElements) {
            continue;
        }

        int count = 0;
        if (FAILED(passwordElements->get_Length(&count)) || count < 0 ||
            count > 128) {
            continue;
        }

        for (int index = 0; index < count; ++index) {
            if (stopToken.stop_requested()) {
                return result;
            }
            ComPtr<IUIAutomationElement> element;
            if (FAILED(passwordElements->GetElement(index, &element)) ||
                !element) {
                continue;
            }

            BOOL enabled = FALSE;
            BOOL offscreen = TRUE;
            BOOL focusable = FALSE;
            BOOL isPassword = FALSE;
            CONTROLTYPEID controlType = 0;
            int elementProcessId = 0;
            if (FAILED(element->get_CurrentIsEnabled(&enabled)) ||
                FAILED(element->get_CurrentIsOffscreen(&offscreen)) ||
                FAILED(element->get_CurrentIsKeyboardFocusable(&focusable)) ||
                FAILED(element->get_CurrentIsPassword(&isPassword)) ||
                FAILED(element->get_CurrentControlType(&controlType)) ||
                FAILED(element->get_CurrentProcessId(&elementProcessId)) ||
                enabled == FALSE || offscreen != FALSE ||
                focusable == FALSE || isPassword == FALSE ||
                controlType != UIA_EditControlTypeId ||
                verifiedProcesses.find(static_cast<DWORD>(elementProcessId)) ==
                    verifiedProcesses.end()) {
                continue;
            }

            ++result.rawPasswordElementCount;
            ComPtr<IUIAutomationElement> formElement;
            if (ComPtr<IUIAutomationValuePattern> valuePattern;
                !IsCompatibleLockPasswordElement(automation,
                                                 element.Get(),
                                                 document.Get(),
                                                 processId,
                                                 valuePattern,
                                                 formElement,
                                                 stopToken)) {
                continue;
            }

            UnlockTarget target;
            target.window = window;
            target.topLevelProcessId = processId;
            target.elementProcessId = static_cast<DWORD>(elementProcessId);
            target.windowTitle = title;
            if (!GetRuntimeId(document.Get(), target.documentRuntimeId) ||
                !GetRuntimeId(element.Get(), target.passwordRuntimeId) ||
                !GetRuntimeId(formElement.Get(), target.formRuntimeId)) {
                continue;
            }
            result.compatibleTargets.push_back(std::move(target));
        }
    }

    result.hasAmbiguousOfficialWindows =
        result.officialDocumentWindowCount > 1 ||
        result.supportedLockWindowCount > 1 ||
        result.knownUnlockedWindowCount > 1;
    result.hasClearlyUnlockedWindow =
        result.officialDocumentWindowCount == 1 &&
        result.knownUnlockedWindowCount == 1 &&
        result.supportedLockWindowCount == 0;

    if (result.hasAmbiguousOfficialWindows) {
        result.compatibleTargets.clear();
    }
    return result;
}

bool HasVerifiedKeyboardFocus(IUIAutomationElement* element,
                              const DWORD expectedProcessId) {
    if (!element) {
        return false;
    }
    BOOL hasFocus = FALSE;
    BOOL isPassword = FALSE;
    int processId = 0;
    return SUCCEEDED(element->get_CurrentHasKeyboardFocus(&hasFocus)) &&
           SUCCEEDED(element->get_CurrentIsPassword(&isPassword)) &&
           SUCCEEDED(element->get_CurrentProcessId(&processId)) &&
           hasFocus != FALSE && isPassword != FALSE &&
           processId == static_cast<int>(expectedProcessId);
}

bool IsRendererWindowNativeStable(const HWND rendererWindow,
                                  const HWND expectedTopWindow,
                                  const DWORD expectedThreadId,
                                  const DWORD expectedProcessId) {
    if (!rendererWindow || !expectedTopWindow ||
        !IsWindow(rendererWindow) || !IsWindow(expectedTopWindow) ||
        !IsWindowVisible(rendererWindow)) {
        return false;
    }

    DWORD currentProcessId = 0;
    DWORD currentTopProcessId = 0;
    if (GetWindowThreadProcessId(rendererWindow, &currentProcessId) !=
            expectedThreadId ||
        currentProcessId != expectedProcessId ||
        GetWindowClassName(rendererWindow) != kRendererWindowClass ||
        GetWindowThreadProcessId(expectedTopWindow, &currentTopProcessId) !=
            expectedThreadId ||
        currentTopProcessId != expectedProcessId ||
        !IsWindowVisible(expectedTopWindow) ||
        IsWindowCloaked(expectedTopWindow) ||
        GetWindowClassName(expectedTopWindow) != kMainWindowClass) {
        return false;
    }

    const HWND rendererRoot = GetAncestor(rendererWindow, GA_ROOT);
    DWORD rendererRootProcessId = 0;
    const DWORD rendererRootThreadId =
        rendererRoot
            ? GetWindowThreadProcessId(
                  rendererRoot, &rendererRootProcessId)
            : 0;
    const std::wstring rendererRootClass =
        rendererRoot ? GetWindowClassName(rendererRoot) : std::wstring();
    if (!rendererRoot || rendererRootThreadId != expectedThreadId ||
        rendererRootProcessId != expectedProcessId ||
        (rendererRootClass != kRendererRootWindowClass &&
         !(rendererRootClass == kMainWindowClass &&
           rendererRoot == expectedTopWindow))) {
        return false;
    }

    GUITHREADINFO guiInfo = {};
    guiInfo.cbSize = sizeof(guiInfo);
    return GetGUIThreadInfo(expectedThreadId, &guiInfo) &&
           (guiInfo.flags & kDisallowedGuiThreadFlags) == 0 &&
           guiInfo.hwndFocus == rendererWindow &&
           (guiInfo.hwndActive == rendererWindow ||
            guiInfo.hwndActive == expectedTopWindow) &&
           guiInfo.hwndCapture == nullptr &&
           guiInfo.hwndMenuOwner == nullptr &&
           guiInfo.hwndMoveSize == nullptr;
}

bool IsRendererFocusStable(const HWND rendererWindow, const HWND expectedTopWindow,
                           const DWORD expectedThreadId, const DWORD expectedProcessId,
                           IUIAutomationElement* expectedPasswordElement) {
    return IsRendererWindowNativeStable(
               rendererWindow,
               expectedTopWindow,
               expectedThreadId,
               expectedProcessId) &&
           HasVerifiedKeyboardFocus(expectedPasswordElement,
                                    expectedProcessId);
}

bool SendTargetedKeyboardMessage(const HWND rendererWindow,
                                 const HWND expectedTopWindow,
                                 const DWORD expectedThreadId,
                                 const DWORD expectedProcessId, const UINT message,
                                 const WPARAM wParam, const LPARAM lParam) {
    if (!IsRendererWindowNativeStable(
            rendererWindow,
            expectedTopWindow,
            expectedThreadId,
            expectedProcessId)) {
        return false;
    }
    DWORD_PTR messageResult = 0;
    SetLastError(ERROR_SUCCESS);
    return SendMessageTimeoutW(rendererWindow,
                               message,
                               wParam,
                               lParam,
                               SMTO_BLOCK | SMTO_ABORTIFHUNG |
                                   SMTO_ERRORONEXIT,
                               kMessageTimeoutMilliseconds,
                               &messageResult) != 0;
}

bool RevalidateForKeyMessage(IUIAutomation* automation,
                             const UnlockTarget& target,
                             const HWND rendererWindow, const DWORD expectedThreadId,
                             const DWORD expectedProcessId,
                             RefreshedTarget& refreshed,
                             const std::stop_token stopToken) {
    return !stopToken.stop_requested() &&
           RevalidateLockTarget(
               automation, target, refreshed, stopToken) &&
           IsRendererFocusStable(rendererWindow,
                                 target.window,
                                 expectedThreadId,
                                 expectedProcessId,
                                 refreshed.passwordElement.Get());
}

bool SubmitEnterToVerifiedPasswordField(IUIAutomation* automation,
                                        const UnlockTarget& target,
                                        std::wstring& failureStage,
                                        const std::stop_token stopToken) {
    failureStage = L"unknown";
    const auto fail = [&failureStage](const wchar_t* stage) {
        failureStage = stage;
        return false;
    };

    RefreshedTarget refreshed;
    if (stopToken.stop_requested()) {
        return fail(L"cancelled");
    }
    if (!RevalidateLockTarget(
            automation, target, refreshed, stopToken) ||
        FAILED(refreshed.passwordElement->SetFocus())) {
        return fail(L"initial_focus");
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(120));
    if (stopToken.stop_requested()) {
        return fail(L"cancelled");
    }
    if (!RevalidateLockTarget(
            automation, target, refreshed, stopToken) ||
        !HasVerifiedKeyboardFocus(refreshed.passwordElement.Get(),
                                  target.elementProcessId)) {
        return fail(L"focus_revalidation");
    }

    DWORD topProcessId = 0;
    const DWORD topThreadId =
        GetWindowThreadProcessId(target.window, &topProcessId);
    if (topThreadId == 0 || topProcessId != target.topLevelProcessId) {
        return fail(L"top_thread");
    }

    GUITHREADINFO guiInfo = {};
    guiInfo.cbSize = sizeof(guiInfo);
    if (!GetGUIThreadInfo(topThreadId, &guiInfo)) {
        return fail(L"gui_thread_info");
    }
    if ((guiInfo.flags & kDisallowedGuiThreadFlags) != 0) {
        return fail(L"gui_thread_flags");
    }
    if (!guiInfo.hwndFocus) {
        return fail(L"gui_thread_no_focus");
    }
    if (guiInfo.hwndActive != guiInfo.hwndFocus &&
        guiInfo.hwndActive != target.window) {
        return fail(L"gui_thread_active_differs");
    }
    if (guiInfo.hwndCapture || guiInfo.hwndMenuOwner ||
        guiInfo.hwndMoveSize) {
        return fail(L"gui_thread_transient");
    }

    DWORD focusProcessId = 0;
    const DWORD focusThreadId =
        GetWindowThreadProcessId(guiInfo.hwndFocus, &focusProcessId);
    if (focusThreadId != topThreadId || focusProcessId != topProcessId ||
        !IsWindow(guiInfo.hwndFocus) ||
        GetWindowClassName(guiInfo.hwndFocus) != kRendererWindowClass) {
        return fail(L"renderer_identity");
    }

    const HWND rendererRoot = GetAncestor(guiInfo.hwndFocus, GA_ROOT);
    if (!rendererRoot) {
        return fail(L"renderer_root_missing");
    }
    DWORD rendererRootProcessId = 0;
    const DWORD rendererRootThreadId =
        GetWindowThreadProcessId(rendererRoot, &rendererRootProcessId);
    const std::wstring rendererRootClass =
        GetWindowClassName(rendererRoot);
    if (rendererRootThreadId != topThreadId ||
        rendererRootProcessId != topProcessId ||
        (rendererRootClass != kRendererRootWindowClass &&
         !(rendererRootClass == kMainWindowClass &&
           rendererRoot == target.window))) {
        return fail(L"renderer_root_identity");
    }

    if (!RevalidateForKeyMessage(automation,
                                 target,
                                 guiInfo.hwndFocus,
                                 topThreadId,
                                 topProcessId,
                                 refreshed,
                                 stopToken)) {
        return fail(L"pre_key_revalidation");
    }

    const UINT scanCode = MapVirtualKeyW(VK_RETURN, MAPVK_VK_TO_VSC);
    const LPARAM keyDownParameters =
        static_cast<LPARAM>(1u | (scanCode << 16));
    const LPARAM keyUpParameters = static_cast<LPARAM>(
        static_cast<std::uint32_t>(keyDownParameters) | 0xC0000000u);

    if (!SendTargetedKeyboardMessage(guiInfo.hwndFocus,
                                     target.window,
                                     topThreadId,
                                     topProcessId,
                                     WM_KEYDOWN,
                                     VK_RETURN,
                                     keyDownParameters)) {
        return fail(L"key_down");
    }

    if (stopToken.stop_requested()) {
        SendTargetedKeyboardMessage(guiInfo.hwndFocus,
                                    target.window,
                                    topThreadId,
                                    topProcessId,
                                    WM_KEYUP,
                                    VK_RETURN,
                                    keyUpParameters);
        return fail(L"cancelled");
    }
    if (!IsRendererFocusStable(guiInfo.hwndFocus,
                               target.window,
                               topThreadId,
                               topProcessId,
                               refreshed.passwordElement.Get())) {
        SendTargetedKeyboardMessage(guiInfo.hwndFocus,
                                    target.window,
                                    topThreadId,
                                    topProcessId,
                                    WM_KEYUP,
                                    VK_RETURN,
                                    keyUpParameters);
        return fail(L"after_key_down");
    }

    if (!SendTargetedKeyboardMessage(guiInfo.hwndFocus,
                                     target.window,
                                     topThreadId,
                                     topProcessId,
                                     WM_CHAR,
                                     L'\r',
                                     keyDownParameters)) {
        SendTargetedKeyboardMessage(guiInfo.hwndFocus,
                                    target.window,
                                    topThreadId,
                                    topProcessId,
                                    WM_KEYUP,
                                    VK_RETURN,
                                    keyUpParameters);
        return fail(L"key_char");
    }

    if (!SendTargetedKeyboardMessage(guiInfo.hwndFocus,
                                     target.window,
                                     topThreadId,
                                     topProcessId,
                                     WM_KEYUP,
                                     VK_RETURN,
                                     keyUpParameters)) {
        return fail(L"key_up");
    }
    return true;
}

void RequestOnePasswordWindow() noexcept {
    wchar_t windowsDirectory[MAX_PATH] = {};
    const UINT length =
        GetWindowsDirectoryW(windowsDirectory, static_cast<UINT>(std::size(
                                                   windowsDirectory)));
    if (length == 0 || length >= std::size(windowsDirectory)) {
        return;
    }

    std::wstring explorerPath(windowsDirectory, length);
    if (!explorerPath.empty() && explorerPath.back() != L'\\') {
        explorerPath.push_back(L'\\');
    }
    explorerPath += L"explorer.exe";

    if (const DWORD attributes = GetFileAttributesW(explorerPath.c_str());
        attributes == INVALID_FILE_ATTRIBUTES ||
        (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        return;
    }

    std::wstring commandLine =
        L"\"" + explorerPath + L"\" \"shell:AppsFolder\\" +
        std::wstring(kAppUserModelId) + L"\"";
    std::vector<wchar_t> mutableCommand(commandLine.begin(),
                                        commandLine.end());
    mutableCommand.push_back(L'\0');

    STARTUPINFOW startupInfo = {};
    startupInfo.cb = sizeof(startupInfo);
    PROCESS_INFORMATION processInformation = {};
    if (CreateProcessW(explorerPath.c_str(),
                       mutableCommand.data(),
                       nullptr,
                       nullptr,
                       FALSE,
                       CREATE_NO_WINDOW,
                       nullptr,
                       nullptr,
                       &startupInfo,
                       &processInformation)) {
        CloseHandle(processInformation.hThread);
        CloseHandle(processInformation.hProcess);
    }
}

[[nodiscard]] std::wstring WideStatusCode(
    const opa::application::ErrorCode code) {
    const std::string_view status = opa::cli::StatusCode(code);
    return std::wstring(status.begin(), status.end());
}

std::expected<opa::domain::UnlockObservation, opa::application::Error>
ObserveCurrentState(
    IUIAutomation* automation,
    const std::stop_token stopToken) {
    opa::windows::WindowsUnlockPlatform platform(automation);
    return platform.observe(stopToken);
}

std::wstring ProbeStatus(
    const opa::domain::UnlockObservation& observation) {
    const opa::domain::UnlockDiagnostics& diagnostics =
        observation.diagnostics;
    return
        L"probe_verified_" +
        std::to_wstring(diagnostics.verifiedProcessCount) +
        L"_raw_" +
        std::to_wstring(diagnostics.rawPasswordElementCount) +
        L"_compatible_" +
        std::to_wstring(diagnostics.compatibleTargetCount) +
        L"_lock_" +
        (observation.state == opa::domain::CurrentState::Locked
             ? L"1"
             : L"0") +
        L"_unlocked_" +
        (observation.state == opa::domain::CurrentState::Unlocked
             ? L"1"
             : L"0");
}

int RunProbe(IUIAutomation* automation) {
    auto observed = ObserveCurrentState(automation, {});
    if (!observed) {
        opa::WriteStatus(WideStatusCode(observed.error().code));
        return opa::cli::ExitCode(observed.error().code);
    }
    opa::WriteStatus(ProbeStatus(*observed));
    return observed->diagnostics.verifiedProcessCount == 0 ? 17 : 0;
}

std::expected<opa::domain::UnlockOutcome, opa::application::Error>
ExecuteAutoUnlock(
    IUIAutomation* automation,
    const int timeoutSeconds,
    const std::stop_token stopToken) {
    opa::windows::WindowsSettingsStore settingsStore;
    opa::windows::WindowsStartupRegistration startupRegistration;
    opa::windows::WindowsUnlockPlatform unlockPlatform(automation);
    opa::windows::WindowsOperationGate operationGate;
    opa::application::SystemMonotonicClock clock;
    opa::application::ApplicationCore application(
        settingsStore,
        startupRegistration,
        unlockPlatform,
        operationGate,
        clock);

    return application.unlock(
        std::chrono::seconds(
            std::clamp(timeoutSeconds, 10, 180)),
        stopToken);
}

std::expected<opa::domain::UnlockOutcome, opa::application::Error>
ExecuteUnlockAttempt(
    IUIAutomation* automation,
    const std::string_view password,
    const int timeoutSeconds,
    const std::stop_token stopToken) {
    opa::windows::WindowsUnlockPlatform unlockPlatform(automation);
    opa::windows::WindowsOperationGate operationGate;
    opa::application::SystemMonotonicClock clock;
    opa::application::UnlockService service(
        unlockPlatform,
        operationGate,
        clock);
    opa::application::UnlockPolicy policy;
    policy.timeout = std::chrono::seconds(
        std::clamp(timeoutSeconds, 10, 180));
    return service.unlock(password, policy, stopToken);
}

int RunAutoUnlock(
    IUIAutomation* automation,
    const int timeoutSeconds,
    const std::stop_token stopToken) {
    auto result = ExecuteAutoUnlock(
        automation, timeoutSeconds, stopToken);
    if (!result) {
        opa::WriteStatus(opa::cli::StatusCode(result.error().code));
        return opa::cli::ExitCode(result.error().code);
    }
    opa::WriteStatus(opa::cli::StatusCode(*result));
    return opa::cli::ExitCode(*result);
}

int ParseTimeout(const int argumentCount,
                 wchar_t** arguments,
                 const int defaultValue) noexcept {
    for (int index = 1; index + 1 < argumentCount; ++index) {
        if (_wcsicmp(arguments[index], L"--timeout") != 0) {
            continue;
        }
        wchar_t* end = nullptr;
        if (const long parsed = wcstol(arguments[index + 1], &end, 10);
            end && *end == L'\0' && parsed > 0) {
            return static_cast<int>(std::clamp<long>(parsed, 10, 180));
        }
    }
    return defaultValue;
}

int RunAutomationCommand(
    const opa::application::LaunchCommand command,
    const int timeout,
    const std::stop_token stopToken = {}) {
    const ComApartment apartment(COINIT_MULTITHREADED);
    if (!apartment.ok()) {
        opa::WriteStatus(L"fatal_COM");
        return 70;
    }

    ComPtr<IUIAutomation> automation;
    if (FAILED(CoCreateInstance(CLSID_CUIAutomation,
                                nullptr,
                                CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&automation))) ||
        !automation) {
        opa::WriteStatus(L"fatal_UIAutomation");
        return 70;
    }

    if (command == opa::application::LaunchCommand::Probe) {
        return RunProbe(automation.Get());
    }
    return RunAutoUnlock(automation.Get(), timeout, stopToken);
}

int RunLoginUnlockCommand(const std::stop_token stopToken) {
    auto loaded = opa::windows::LoadSettings();
    if (loaded.status != opa::windows::SettingsLoadStatus::Loaded) {
        opa::WriteStatus(L"startup_settings_unavailable");
        return loaded.status == opa::windows::SettingsLoadStatus::Missing
                   ? 4
                   : 64;
    }

    const auto plan = opa::application::PlanStartup(loaded.settings);
    const int delaySeconds = loaded.settings.loginDelaySeconds;
    const int timeoutSeconds = loaded.settings.unlockTimeoutSeconds;
    std::fill(
        loaded.settings.password.begin(),
        loaded.settings.password.end(),
        '\0');
    loaded.settings.password.clear();

    if (!plan.automaticUnlock) {
        opa::WriteStatus(L"startup_disabled");
        return 0;
    }

    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(delaySeconds);
    while (std::chrono::steady_clock::now() < deadline) {
        if (stopToken.stop_requested()) {
            opa::WriteStatus(opa::cli::StatusCode(
                opa::application::ErrorCode::Cancelled));
            return opa::cli::ExitCode(
                opa::application::ErrorCode::Cancelled);
        }
        const auto remaining = deadline - std::chrono::steady_clock::now();
        std::this_thread::sleep_for((std::min)(
            std::chrono::duration_cast<std::chrono::milliseconds>(remaining),
            std::chrono::milliseconds(100)));
    }
    return RunAutomationCommand(
        opa::application::LaunchCommand::AutoUnlock,
        timeoutSeconds,
        stopToken);
}

int RunHeadlessCommand(
    const int argumentCount,
    wchar_t** arguments,
    const opa::application::LaunchCommand command) {
    if (!opa::EnsureStorageDirectory()) {
        return 70;
    }
    if (command == opa::application::LaunchCommand::Startup) {
        return RunLoginUnlockCommand({});
    }
    if (command != opa::application::LaunchCommand::AutoUnlock &&
        command != opa::application::LaunchCommand::Test &&
        command != opa::application::LaunchCommand::Probe) {
        opa::WriteStatus(L"invalid_command");
        return 64;
    }

    const bool isTest = command == opa::application::LaunchCommand::Test;
    const int timeout = ParseTimeout(
        argumentCount,
        arguments,
        isTest ? 30 : 90);
    return RunAutomationCommand(command, timeout);
}

int RunCommand(const int argumentCount, wchar_t** arguments) {
    const std::wstring commandText =
        argumentCount <= 1 ? L"gui" : arguments[1];
    std::string commandUtf8;
    if (!opa::windows::WideToUtf8(commandText, commandUtf8)) {
        opa::WriteStatus(L"invalid_command");
        return 64;
    }
    std::transform(
        commandUtf8.begin(),
        commandUtf8.end(),
        commandUtf8.begin(),
        [](const unsigned char character) {
            return static_cast<char>(std::tolower(character));
        });
    const auto command =
        opa::application::ParseLaunchCommand(commandUtf8);

#if !defined(OPA_WINUI_HOST)
    if (command == opa::application::LaunchCommand::Gui) {
        return opa::windows::RunManagementWindow({});
    }
    if (command == opa::application::LaunchCommand::Setup) {
        opa::windows::ManagementWindowOptions options;
        options.focusPassword = true;
        return opa::windows::RunManagementWindow(options);
    }
    if (command == opa::application::LaunchCommand::Startup) {
        return opa::windows::RunStartupMode();
    }
    if (command == opa::application::LaunchCommand::Tray) {
        opa::windows::ManagementWindowOptions options;
        options.startHidden = true;
        return opa::windows::RunManagementWindow(options);
    }
#endif

    return RunHeadlessCommand(argumentCount, arguments, command);
}

}  // namespace

namespace opa::windows {

std::expected<opa::domain::UnlockObservation, opa::application::Error>
WindowsCurrentStateProbe::observe(
    const std::stop_token stopToken) {
    return opa::platform::ProbeCurrentState(stopToken);
}

std::expected<opa::domain::UnlockOutcome, opa::application::Error>
WindowsUnlockAttemptRunner::runUnlockAttempt(
    const std::string_view password,
    const std::chrono::seconds timeout,
    const std::stop_token stopToken) {
    const ComApartment apartment(COINIT_MULTITHREADED);
    if (!apartment.ok()) {
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::PlatformInitialization,
            "COM",
            static_cast<int>(apartment.result())});
    }

    ComPtr<IUIAutomation> automation;
    if (FAILED(CoCreateInstance(
            CLSID_CUIAutomation,
            nullptr,
            CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(&automation))) ||
        !automation) {
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::PlatformInitialization,
            "UIAutomation"});
    }
    return ExecuteUnlockAttempt(
        automation.Get(),
        password,
        static_cast<int>(timeout.count()),
        stopToken);
}

struct WindowsUnlockPlatform::Impl {
    explicit Impl(IUIAutomation* automationValue) noexcept
        : automation(automationValue) {}

    IUIAutomation* automation = nullptr;
    std::optional<::UnlockTarget> target;
};

WindowsUnlockPlatform::WindowsUnlockPlatform(IUIAutomation* automation)
    : impl_(std::make_unique<Impl>(automation)) {
    ConfigureAutomationTimeouts(automation);
}

WindowsUnlockPlatform::~WindowsUnlockPlatform() = default;

WindowsUnlockPlatform::WindowsUnlockPlatform(
    WindowsUnlockPlatform&&) noexcept = default;

WindowsUnlockPlatform& WindowsUnlockPlatform::operator=(
    WindowsUnlockPlatform&&) noexcept = default;

std::expected<opa::domain::UnlockObservation, opa::application::Error>
WindowsUnlockPlatform::observe(
    const std::stop_token stopToken) {
    if (stopToken.stop_requested()) {
        return std::unexpected(
            opa::application::Error{opa::application::ErrorCode::Cancelled});
    }
    if (!impl_ || impl_->automation == nullptr) {
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::PlatformInitialization,
            "IUIAutomation"});
    }

    const auto verified = opa::GetVerifiedProcesses();
    const ::Inspection inspection =
        InspectOnePassword(impl_->automation, stopToken);
    if (stopToken.stop_requested()) {
        impl_->target.reset();
        return std::unexpected(
            opa::application::Error{opa::application::ErrorCode::Cancelled});
    }
    if (inspection.compatibleTargets.size() == 1) {
        impl_->target = inspection.compatibleTargets.front();
    } else {
        impl_->target.reset();
    }

    opa::domain::UnlockObservation observation;
    opa::domain::UnlockDiagnostics& diagnostics = observation.diagnostics;
    diagnostics.verifiedProcessCount =
        static_cast<int>(verified.size());
    diagnostics.visibleWindowCount =
        inspection.officialDocumentWindowCount;
    diagnostics.rawPasswordElementCount =
        inspection.rawPasswordElementCount;
    diagnostics.compatibleTargetCount =
        static_cast<int>(inspection.compatibleTargets.size());
    diagnostics.supportedLockWindowCount =
        inspection.supportedLockWindowCount;
    diagnostics.knownUnlockedWindowCount =
        inspection.knownUnlockedWindowCount;
    const bool ambiguous =
        inspection.hasAmbiguousOfficialWindows ||
        diagnostics.rawPasswordElementCount > 1 ||
        diagnostics.compatibleTargetCount > 1;
    if (ambiguous) {
        observation.state = opa::domain::CurrentState::Indeterminate;
        observation.indeterminateReason =
            opa::domain::IndeterminateReason::Ambiguous;
    } else if (inspection.hasSupportedLockWindow &&
               diagnostics.compatibleTargetCount == 1) {
        observation.state = opa::domain::CurrentState::Locked;
        observation.readiness = opa::domain::LockTargetReadiness::Ready;
    } else if (inspection.hasClearlyUnlockedWindow) {
        observation.state = opa::domain::CurrentState::Unlocked;
    } else if (diagnostics.rawPasswordElementCount > 0) {
        observation.state = opa::domain::CurrentState::Unsupported;
    } else if (diagnostics.verifiedProcessCount == 0) {
        observation.state = opa::domain::CurrentState::NotRunning;
    } else {
        observation.state = opa::domain::CurrentState::Indeterminate;
        observation.indeterminateReason =
            opa::domain::IndeterminateReason::Unclassified;
    }
    return observation;
}

void WindowsUnlockPlatform::requestOnePasswordWindow() {
    RequestOnePasswordWindow();
}

std::expected<void, opa::application::Error>
WindowsUnlockPlatform::submitCredential(
    const std::string_view passwordUtf8,
    const std::stop_token stopToken) {
    if (stopToken.stop_requested()) {
        return std::unexpected(
            opa::application::Error{opa::application::ErrorCode::Cancelled});
    }
    if (!impl_ || impl_->automation == nullptr || !impl_->target) {
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::TargetRevalidationFailed});
    }

    const ::UnlockTarget target = *impl_->target;
    ::RefreshedTarget refreshed;
    if (!RevalidateLockTarget(
            impl_->automation, target, refreshed, stopToken)) {
        if (stopToken.stop_requested()) {
            return std::unexpected(
                opa::application::Error{opa::application::ErrorCode::Cancelled});
        }
        impl_->target.reset();
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::TargetRevalidationFailed});
    }
    if (passwordUtf8.empty() ||
        passwordUtf8.size() > static_cast<std::size_t>(INT_MAX)) {
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::CredentialEncoding});
    }

    const int wideLength = MultiByteToWideChar(
        CP_UTF8,
        MB_ERR_INVALID_CHARS,
        passwordUtf8.data(),
        static_cast<int>(passwordUtf8.size()),
        nullptr,
        0);
    if (wideLength <= 0) {
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::CredentialEncoding,
            "MultiByteToWideChar"});
    }

    opa::SecureBuffer<wchar_t> password;
    if (!password.allocate(static_cast<std::size_t>(wideLength), 1) ||
        MultiByteToWideChar(
            CP_UTF8,
            MB_ERR_INVALID_CHARS,
            passwordUtf8.data(),
            static_cast<int>(passwordUtf8.size()),
            password.data(),
            wideLength) != wideLength ||
        password.size() > static_cast<std::size_t>(UINT_MAX)) {
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::CredentialEncoding});
    }

    if (!RevalidateLockTarget(
            impl_->automation, target, refreshed, stopToken)) {
        password.reset();
        if (stopToken.stop_requested()) {
            return std::unexpected(
                opa::application::Error{opa::application::ErrorCode::Cancelled});
        }
        impl_->target.reset();
        return std::unexpected(
            opa::application::Error{opa::application::ErrorCode::TargetChanged});
    }
    if (stopToken.stop_requested()) {
        password.reset();
        return std::unexpected(
            opa::application::Error{opa::application::ErrorCode::Cancelled});
    }

    HRESULT setResult = E_FAIL;
    {
        const ::SecureBstr passwordBstr(
            password.data(),
            static_cast<UINT>(password.size()));
        if (!passwordBstr) {
            password.reset();
            return std::unexpected(opa::application::Error{
                opa::application::ErrorCode::CredentialWrite,
                "SysAllocStringLen"});
        }
        setResult = refreshed.valuePattern->SetValue(
            passwordBstr.get());
    }
    password.reset();
    if (FAILED(setResult)) {
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::CredentialWrite,
            "IUIAutomationValuePattern::SetValue",
            static_cast<int>(setResult)});
    }

    std::wstring submitFailureStage;
    if (!SubmitEnterToVerifiedPasswordField(
            impl_->automation,
            target,
            submitFailureStage,
            stopToken)) {
        if (stopToken.stop_requested()) {
            return std::unexpected(
                opa::application::Error{opa::application::ErrorCode::Cancelled});
        }
        std::string diagnostic;
        static_cast<void>(
            WideToUtf8(submitFailureStage, diagnostic));
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::SubmitFailed,
            std::move(diagnostic)});
    }
    impl_->target.reset();
    return {};
}

}  // namespace opa::windows

namespace opa::platform {

std::expected<opa::domain::UnlockObservation, opa::application::Error>
ProbeCurrentState(
    const std::stop_token stopToken) {
    if (stopToken.stop_requested()) {
        return std::unexpected(
            opa::application::Error{opa::application::ErrorCode::Cancelled});
    }
    const ComApartment apartment(COINIT_MULTITHREADED);
    if (!apartment.ok()) {
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::PlatformInitialization,
            "COM",
            static_cast<int>(apartment.result())});
    }

    ComPtr<IUIAutomation> automation;
    if (FAILED(CoCreateInstance(
            CLSID_CUIAutomation,
            nullptr,
            CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(&automation))) ||
        !automation) {
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::PlatformInitialization,
            "UIAutomation"});
    }
    return ObserveCurrentState(automation.Get(), stopToken);
}

int RunAutomaticUnlock(
    const int timeoutSeconds,
    const std::stop_token stopToken) {
    auto result = RunAutomaticUnlockTyped(
        timeoutSeconds, stopToken);
    if (!result) {
        return opa::cli::ExitCode(result.error().code);
    }
    return opa::cli::ExitCode(*result);
}

std::expected<opa::domain::UnlockOutcome, opa::application::Error>
RunAutomaticUnlockTyped(
    const int timeoutSeconds,
    const std::stop_token stopToken) {
    const ComApartment apartment(COINIT_MULTITHREADED);
    if (!apartment.ok()) {
        opa::application::Error error{
            opa::application::ErrorCode::PlatformInitialization,
            "COM",
            static_cast<int>(apartment.result())};
        opa::WriteStatus(opa::cli::StatusCode(error.code));
        return std::unexpected(std::move(error));
    }

    ComPtr<IUIAutomation> automation;
    if (FAILED(CoCreateInstance(
            CLSID_CUIAutomation,
            nullptr,
            CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(&automation))) ||
        !automation) {
        opa::application::Error error{
            opa::application::ErrorCode::PlatformInitialization,
            "UIAutomation"};
        opa::WriteStatus(opa::cli::StatusCode(error.code));
        return std::unexpected(std::move(error));
    }
    auto result = ExecuteAutoUnlock(
        automation.Get(),
        std::clamp(timeoutSeconds, 10, 180),
        stopToken);
    if (result) {
        opa::WriteStatus(opa::cli::StatusCode(*result));
    } else {
        opa::WriteStatus(opa::cli::StatusCode(result.error().code));
    }
    return result;
}

bool ReadPasswordLine(std::string& output) {
    output.clear();
    std::wstring wide;

    for (;;) {
        const wchar_t character = static_cast<wchar_t>(_getwch());
        if (character == L'\r' || character == L'\n') {
            _putwch(L'\n');
            break;
        }
        if (character == 3 || character == 26) {
            output.clear();
            return false;
        }
        if (character == L'\b') {
            if (!wide.empty()) {
                wide.pop_back();
            }
            continue;
        }
        if (character == 0 || character == 0xE0) {
            static_cast<void>(_getwch());
            continue;
        }
        wide.push_back(character);
    }

    if (wide.empty()) {
        return true;
    }

    const int required = WideCharToMultiByte(
        CP_UTF8, WC_ERR_INVALID_CHARS, wide.data(),
        static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (required <= 0) {
        SecureZeroMemory(wide.data(), wide.size() * sizeof(wchar_t));
        return false;
    }

    output.resize(static_cast<std::size_t>(required));
    const int written = WideCharToMultiByte(
        CP_UTF8, WC_ERR_INVALID_CHARS, wide.data(),
        static_cast<int>(wide.size()), output.data(), required,
        nullptr, nullptr);
    SecureZeroMemory(wide.data(), wide.size() * sizeof(wchar_t));
    if (written != required) {
        std::fill(output.begin(), output.end(), '\0');
        output.clear();
        return false;
    }
    return true;
}

int RunHeadless(
    const int argumentCount,
    wchar_t** arguments,
    const opa::application::LaunchCommand command) {
    if (arguments == nullptr || argumentCount <= 0) {
        opa::WriteStatus(L"fatal_Arguments");
        return 70;
    }
    try {
        return RunHeadlessCommand(argumentCount, arguments, command);
    } catch (...) {
        opa::WriteStatus(L"fatal_Exception");
        return 70;
    }
}

int RunLoginUnlock(const std::stop_token stopToken) {
    try {
        return RunLoginUnlockCommand(stopToken);
    } catch (...) {
        opa::WriteStatus(L"fatal_Exception");
        return 70;
    }
}

int Run(int, char**) {
    int argumentCount = 0;
    wchar_t** arguments =
        CommandLineToArgvW(GetCommandLineW(), &argumentCount);
    if (!arguments || argumentCount <= 0) {
        if (arguments) {
            LocalFree(arguments);
        }
        opa::WriteStatus(L"fatal_Arguments");
        return 70;
    }

    int result = 70;
    try {
        result = RunCommand(argumentCount, arguments);
    } catch (...) {
        opa::WriteStatus(L"fatal_Exception");
        result = 70;
    }
    LocalFree(arguments);
    return result;
}

}  // namespace opa::platform
