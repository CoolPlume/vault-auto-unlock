#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

// UIAutomationClient.h requires the COM interface macros supplied by ole2.h.
// clang-format off
#include <windows.h>
#include <ole2.h>
#include <UIAutomationClient.h>
// clang-format on
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace
{

constexpr wchar_t kWindowClassName[] = L"VaultAutoUnlock.ManagementWindow.v1";

std::wstring Escape(const std::wstring_view value)
{
    constexpr wchar_t digits[] = L"0123456789ABCDEF";
    std::wstring escaped;
    escaped.reserve(value.size());
    for (const wchar_t character : value)
    {
        switch (character)
        {
        case L'\r':
            escaped.append(L"\\r");
            break;
        case L'\n':
            escaped.append(L"\\n");
            break;
        case L'\t':
            escaped.append(L"\\t");
            break;
        default:
            if (character >= 0x20 && character <= 0x7e)
            {
                escaped.push_back(character);
            }
            else
            {
                escaped.append(L"\\u");
                escaped.push_back(digits[(character >> 12) & 0x0f]);
                escaped.push_back(digits[(character >> 8) & 0x0f]);
                escaped.push_back(digits[(character >> 4) & 0x0f]);
                escaped.push_back(digits[character & 0x0f]);
            }
            break;
        }
    }
    return escaped;
}

std::wstring TakeBstr(BSTR value)
{
    if (value == nullptr)
    {
        return {};
    }
    std::wstring result(value, SysStringLen(value));
    SysFreeString(value);
    return result;
}

std::wstring ReadEnvironment(const wchar_t* name)
{
    const DWORD required = GetEnvironmentVariableW(name, nullptr, 0);
    if (required == 0 || required > 32768)
    {
        return {};
    }
    std::wstring value(required, L'\0');
    const DWORD copied = GetEnvironmentVariableW(name, value.data(), required);
    if (copied == 0 || copied >= required)
    {
        return {};
    }
    value.resize(copied);
    return value;
}

struct NavigationEvidence
{
    int controlId = 0;
    std::wstring name;
    CONTROLTYPEID controlType = 0;
    bool focusable = false;
    bool invokable = false;
    bool selectionItem = false;
    bool selected = false;
    int treeIndex = -1;
};

struct SidebarEvidence
{
    bool paneCommandFound = false;
    bool paneCommandFocusable = false;
    bool paneCommandToggle = false;
    ToggleState paneCommandState = ToggleState_Indeterminate;
    bool dividerFound = false;
    bool dividerFocusable = false;
    bool dividerRangeValue = false;
    bool dividerReadOnly = true;
    double dividerMinimum = 0.0;
    double dividerMaximum = 0.0;
    double dividerValue = 0.0;
};

struct Arguments
{
    HWND window = nullptr;
    DWORD processId = 0;
    int selectedControlId = 0;
    bool effectiveCompact = false;
    bool preferenceCompact = false;
    std::optional<double> dividerValue;
};

[[nodiscard]] std::optional<unsigned long long> ParseUnsigned(
    const std::wstring_view text)
{
    if (text.empty())
    {
        return std::nullopt;
    }
    errno = 0;
    wchar_t* end = nullptr;
    const unsigned long long value = std::wcstoull(text.data(), &end, 10);
    if (errno != 0 || end != text.data() + text.size())
    {
        return std::nullopt;
    }
    return value;
}

[[nodiscard]] std::optional<Arguments> ParseArguments(const int count,
                                                      wchar_t* values[])
{
    Arguments arguments;
    bool effectiveCompactSpecified = false;
    bool preferenceCompactSpecified = false;
    for (int index = 1; index < count; index += 2)
    {
        if (index + 1 >= count)
        {
            return std::nullopt;
        }
        const std::wstring_view name(values[index]);
        const std::wstring_view value(values[index + 1]);
        if (name == L"--hwnd")
        {
            const auto parsed = ParseUnsigned(value);
            if (!parsed)
            {
                return std::nullopt;
            }
            arguments.window = reinterpret_cast<HWND>(
                static_cast<std::uintptr_t>(*parsed));
        }
        else if (name == L"--pid")
        {
            const auto parsed = ParseUnsigned(value);
            if (!parsed || *parsed > MAXDWORD)
            {
                return std::nullopt;
            }
            arguments.processId = static_cast<DWORD>(*parsed);
        }
        else if (name == L"--selected-control-id")
        {
            const auto parsed = ParseUnsigned(value);
            if (!parsed || *parsed > static_cast<unsigned long long>(INT_MAX))
            {
                return std::nullopt;
            }
            arguments.selectedControlId = static_cast<int>(*parsed);
        }
        else if (name == L"--expect-effective-compact")
        {
            if (value != L"0" && value != L"1")
            {
                return std::nullopt;
            }
            arguments.effectiveCompact = value == L"1";
            effectiveCompactSpecified = true;
        }
        else if (name == L"--expect-preference-compact")
        {
            if (value != L"0" && value != L"1")
            {
                return std::nullopt;
            }
            arguments.preferenceCompact = value == L"1";
            preferenceCompactSpecified = true;
        }
        else if (name == L"--set-divider-value")
        {
            const auto parsed = ParseUnsigned(value);
            if (!parsed)
            {
                return std::nullopt;
            }
            arguments.dividerValue = static_cast<double>(*parsed);
        }
        else
        {
            return std::nullopt;
        }
    }
    if (arguments.window == nullptr || arguments.processId == 0 ||
        arguments.selectedControlId == 0 || !effectiveCompactSpecified ||
        !preferenceCompactSpecified)
    {
        return std::nullopt;
    }
    return arguments;
}

} // namespace

int wmain(const int argumentCount, wchar_t* argumentValues[])
{
    const auto arguments = ParseArguments(argumentCount, argumentValues);
    if (!arguments)
    {
        std::wcerr << L"Usage: probe --hwnd N --pid N --selected-control-id N "
                      L"--expect-effective-compact 0|1 "
                      L"--expect-preference-compact 0|1 "
                      L"[--set-divider-value N]\n";
        return 1;
    }
    const HWND window = arguments->window;
    DWORD actualProcessId = 0;
    GetWindowThreadProcessId(window, &actualProcessId);
    wchar_t rootClassName[128]{};
    GetClassNameW(window, rootClassName,
                  static_cast<int>(std::size(rootClassName)));
    if (!IsWindow(window) || actualProcessId != arguments->processId ||
        std::wstring_view(rootClassName) != kWindowClassName)
    {
        std::wcerr << L"The supplied HWND does not belong to the expected "
                      L"Management Window process.\n";
        return 1;
    }

    const HRESULT initializeResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(initializeResult))
    {
        std::wcerr << L"CoInitializeEx failed: 0x" << std::hex
                   << static_cast<unsigned long>(initializeResult) << L"\n";
        return 2;
    }

    Microsoft::WRL::ComPtr<IUIAutomation> automation;
    HRESULT result =
        CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER,
                         IID_PPV_ARGS(automation.ReleaseAndGetAddressOf()));
    if (FAILED(result))
    {
        result = CoCreateInstance(CLSID_CUIAutomation8, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(automation.ReleaseAndGetAddressOf()));
    }
    if (FAILED(result))
    {
        std::wcerr << L"Creating UI Automation failed: 0x" << std::hex
                   << static_cast<unsigned long>(result) << L"\n";
        CoUninitialize();
        return 2;
    }

    Microsoft::WRL::ComPtr<IUIAutomationElement> root;
    result = automation->ElementFromHandle(window, root.GetAddressOf());
    if (FAILED(result))
    {
        std::wcerr << L"ElementFromHandle failed: 0x" << std::hex
                   << static_cast<unsigned long>(result) << L"\n";
        CoUninitialize();
        return 2;
    }

    Microsoft::WRL::ComPtr<IUIAutomationCondition> condition;
    result = automation->CreateTrueCondition(condition.GetAddressOf());
    if (FAILED(result))
    {
        CoUninitialize();
        return 2;
    }

    Microsoft::WRL::ComPtr<IUIAutomationElementArray> elements;
    result =
        root->FindAll(TreeScope_Descendants, condition.Get(), elements.GetAddressOf());
    if (FAILED(result))
    {
        std::wcerr << L"FindAll failed: 0x" << std::hex
                   << static_cast<unsigned long>(result) << L"\n";
        CoUninitialize();
        return 2;
    }

    int length = 0;
    elements->get_Length(&length);
    std::wcout << L"descendant_count\t" << length << L'\n';
    const std::array<std::wstring_view, 4> navigationNames = {
        L"概览",
        L"自动解锁",
        L"驻留模式",
        L"诊断与维护",
    };
    constexpr std::array navigationIds = {122, 123, 124, 125};
    constexpr int paneCommandId = 130;
    constexpr int dividerId = 131;
    std::vector<NavigationEvidence> navigation;
    navigation.reserve(navigationNames.size());
    const std::array sensitiveValues = {
        ReadEnvironment(L"OPA_UI_TEST_PASSWORD"),
        ReadEnvironment(L"OPA_UI_TEST_CONFIRMATION"),
    };
    bool sensitiveNamesSafe = true;
    SidebarEvidence sidebar;
    Microsoft::WRL::ComPtr<IUIAutomationRangeValuePattern> dividerPattern;
    RECT windowBounds{};
    RECT clientBounds{};
    POINT clientOrigin{};
    TITLEBARINFO nativeTitleBar{};
    nativeTitleBar.cbSize = sizeof(nativeTitleBar);
    const bool nativeBoundsAvailable =
        GetWindowRect(window, &windowBounds) != FALSE &&
        GetClientRect(window, &clientBounds) != FALSE &&
        ClientToScreen(window, &clientOrigin) != FALSE &&
        GetTitleBarInfo(window, &nativeTitleBar) != FALSE;
    const LONG_PTR windowStyle = GetWindowLongPtrW(window, GWL_STYLE);
    const LONG_PTR requiredCaptionStyle =
        WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MINIMIZEBOX |
        WS_MAXIMIZEBOX;
    bool uiaTitleBarFound = false;
    RECT uiaTitleBarBounds{};
    int nativeCaptionCommandCount = 0;

    std::wcout << L"index\tcontrol_type\tname\tclass\tautomation_id\tfocusable"
                  L"\tenabled\tinvoke\ttoggle\tselection_item\tselected"
                  L"\trange_value\tleft\ttop\tright\tbottom\n";
    for (int index = 0; index < length; ++index)
    {
        Microsoft::WRL::ComPtr<IUIAutomationElement> element;
        if (FAILED(elements->GetElement(index, element.GetAddressOf())))
        {
            continue;
        }

        CONTROLTYPEID controlType = 0;
        BOOL focusable = FALSE;
        BOOL enabled = FALSE;
        RECT bounds{};
        BSTR rawName = nullptr;
        BSTR rawClass = nullptr;
        BSTR rawAutomationId = nullptr;
        element->get_CurrentControlType(&controlType);
        element->get_CurrentIsKeyboardFocusable(&focusable);
        element->get_CurrentIsEnabled(&enabled);
        element->get_CurrentBoundingRectangle(&bounds);
        element->get_CurrentName(&rawName);
        element->get_CurrentClassName(&rawClass);
        element->get_CurrentAutomationId(&rawAutomationId);

        const std::wstring className = TakeBstr(rawClass);
        std::wstring name = TakeBstr(rawName);
        const std::wstring automationId = TakeBstr(rawAutomationId);
        int controlId = 0;
        if (const auto parsedId = ParseUnsigned(automationId);
            parsedId && *parsedId <= static_cast<unsigned long long>(INT_MAX))
        {
            controlId = static_cast<int>(*parsedId);
        }
        for (const std::wstring& sensitiveValue : sensitiveValues)
        {
            if (!sensitiveValue.empty() &&
                name.find(sensitiveValue) != std::wstring::npos)
            {
                sensitiveNamesSafe = false;
            }
        }
        if (controlType == UIA_EditControlTypeId ||
            _wcsicmp(className.c_str(), L"Edit") == 0)
        {
            name = L"<redacted edit>";
        }

        Microsoft::WRL::ComPtr<IUnknown> invokePattern;
        const bool invokable =
            SUCCEEDED(element->GetCurrentPattern(UIA_InvokePatternId,
                                                 invokePattern.GetAddressOf())) &&
            invokePattern != nullptr;

        Microsoft::WRL::ComPtr<IUnknown> rawToggle;
        Microsoft::WRL::ComPtr<IUIAutomationTogglePattern> togglePattern;
        const bool toggle =
            SUCCEEDED(element->GetCurrentPattern(UIA_TogglePatternId,
                                                 rawToggle.GetAddressOf())) &&
            rawToggle != nullptr &&
            SUCCEEDED(rawToggle.As(&togglePattern));

        Microsoft::WRL::ComPtr<IUnknown> rawSelectionItem;
        Microsoft::WRL::ComPtr<IUIAutomationSelectionItemPattern>
            selectionItemPattern;
        const bool selectionItem =
            SUCCEEDED(element->GetCurrentPattern(
                UIA_SelectionItemPatternId, rawSelectionItem.GetAddressOf())) &&
            rawSelectionItem != nullptr &&
            SUCCEEDED(rawSelectionItem.As(&selectionItemPattern));
        BOOL selected = FALSE;
        if (selectionItemPattern != nullptr)
        {
            selectionItemPattern->get_CurrentIsSelected(&selected);
        }

        Microsoft::WRL::ComPtr<IUnknown> rawRange;
        Microsoft::WRL::ComPtr<IUIAutomationRangeValuePattern> rangePattern;
        const bool rangeValue =
            SUCCEEDED(element->GetCurrentPattern(UIA_RangeValuePatternId,
                                                 rawRange.GetAddressOf())) &&
            rawRange != nullptr &&
            SUCCEEDED(rawRange.As(&rangePattern));

        if (controlType == UIA_TitleBarControlTypeId)
        {
            uiaTitleBarFound = true;
            uiaTitleBarBounds = bounds;
        }
        if (nativeBoundsAvailable && controlType == UIA_ButtonControlTypeId &&
            invokable && bounds.top >= windowBounds.top - 2 &&
            bounds.bottom <= clientOrigin.y + 2)
        {
            ++nativeCaptionCommandCount;
        }

        std::wcout << index << L'\t' << controlType << L'\t' << Escape(name) << L'\t'
                   << Escape(className) << L'\t' << Escape(automationId) << L'\t'
                   << (focusable ? L"true" : L"false") << L'\t'
                   << (enabled ? L"true" : L"false") << L'\t'
                   << (invokable ? L"true" : L"false") << L'\t'
                   << (toggle ? L"true" : L"false") << L'\t'
                   << (selectionItem ? L"true" : L"false") << L'\t'
                   << (selected ? L"true" : L"false") << L'\t'
                   << (rangeValue ? L"true" : L"false") << L'\t' << bounds.left << L'\t'
                   << bounds.top << L'\t' << bounds.right << L'\t' << bounds.bottom
                   << L'\n';

        if (controlId == paneCommandId)
        {
            sidebar.paneCommandFound = true;
            sidebar.paneCommandFocusable = focusable != FALSE;
            sidebar.paneCommandToggle = toggle;
            if (togglePattern != nullptr)
            {
                togglePattern->get_CurrentToggleState(
                    &sidebar.paneCommandState);
            }
        }

        if (name == L"展开侧边栏" || name == L"收起侧边栏")
        {
            sidebar.paneCommandFound = true;
            sidebar.paneCommandFocusable = focusable != FALSE;
            sidebar.paneCommandToggle = toggle;
        }
        if (controlId == dividerId &&
            controlType == UIA_SliderControlTypeId && rangePattern != nullptr)
        {
            sidebar.dividerFound = true;
            sidebar.dividerFocusable = focusable != FALSE;
            sidebar.dividerRangeValue = true;
            rangePattern->get_CurrentMinimum(&sidebar.dividerMinimum);
            rangePattern->get_CurrentMaximum(&sidebar.dividerMaximum);
            rangePattern->get_CurrentValue(&sidebar.dividerValue);
            BOOL readOnly = TRUE;
            rangePattern->get_CurrentIsReadOnly(&readOnly);
            sidebar.dividerReadOnly = readOnly != FALSE;
            dividerPattern = rangePattern;
        }

        const bool isNavigation = std::ranges::any_of(
            navigationIds, [controlId](const int expected) {
                return expected == controlId;
            });
        if (isNavigation && controlType == UIA_ButtonControlTypeId)
        {
            navigation.push_back(NavigationEvidence{
                controlId,
                name,
                controlType,
                focusable != FALSE,
                invokable,
                selectionItem,
                selected != FALSE,
                index,
            });
        }
    }

    const ToggleState expectedToggleState =
        arguments->preferenceCompact ? ToggleState_On : ToggleState_Off;
    const bool dividerValid =
        arguments->effectiveCompact
            ? !sidebar.dividerFound
            : sidebar.dividerFound && sidebar.dividerFocusable &&
                  sidebar.dividerRangeValue && !sidebar.dividerReadOnly &&
                  sidebar.dividerMinimum == 200.0 &&
                  sidebar.dividerMaximum == 300.0 &&
                  sidebar.dividerValue >= sidebar.dividerMinimum &&
                  sidebar.dividerValue <= sidebar.dividerMaximum;
    const bool sidebarValid =
        sidebar.paneCommandFound && sidebar.paneCommandFocusable &&
        sidebar.paneCommandToggle &&
        sidebar.paneCommandState == expectedToggleState && dividerValid;

    const bool nativeCaptionStyleValid =
        (windowStyle & requiredCaptionStyle) == requiredCaptionStyle;
    const bool nativeCaptionBoundsValid =
        nativeBoundsAvailable && clientOrigin.y > windowBounds.top &&
        nativeTitleBar.rcTitleBar.right > nativeTitleBar.rcTitleBar.left &&
        nativeTitleBar.rcTitleBar.bottom > nativeTitleBar.rcTitleBar.top &&
        nativeTitleBar.rcTitleBar.left >= windowBounds.left - 2 &&
        nativeTitleBar.rcTitleBar.right <= windowBounds.right + 2 &&
        nativeTitleBar.rcTitleBar.top >= windowBounds.top - 2 &&
        nativeTitleBar.rcTitleBar.bottom <= clientOrigin.y + 2;
    const bool uiaTitleBarBoundsValid =
        uiaTitleBarFound &&
        uiaTitleBarBounds.right > uiaTitleBarBounds.left &&
        uiaTitleBarBounds.bottom > uiaTitleBarBounds.top &&
        uiaTitleBarBounds.left >= windowBounds.left - 2 &&
        uiaTitleBarBounds.right <= windowBounds.right + 2 &&
        uiaTitleBarBounds.top >= windowBounds.top - 2 &&
        uiaTitleBarBounds.bottom <= clientOrigin.y + 2;
    const bool captionValid =
        nativeCaptionStyleValid && nativeCaptionBoundsValid &&
        uiaTitleBarBoundsValid && nativeCaptionCommandCount >= 3;

    bool navigationValid = navigation.size() == navigationIds.size();
    int selectedCount = 0;
    int previousIndex = -1;
    for (std::size_t expectedIndex = 0;
         expectedIndex < navigationIds.size(); ++expectedIndex)
    {
        const int expectedId = navigationIds[expectedIndex];
        const std::wstring_view expectedName = navigationNames[expectedIndex];
        const auto match = std::ranges::find_if(
            navigation, [expectedId](const NavigationEvidence& item) {
                return expectedId == item.controlId;
            });
        std::wcout << L"navigation_check\t" << Escape(expectedName) << L'\t';
        if (match == navigation.end() ||
            match->controlType != UIA_ButtonControlTypeId || !match->focusable ||
            !match->invokable || !match->selectionItem ||
            match->selected !=
                (expectedId == arguments->selectedControlId) ||
            match->name != expectedName || match->treeIndex <= previousIndex)
        {
            std::wcout << L"FAIL\n";
            navigationValid = false;
            continue;
        }
        std::wcout << L"PASS\n";
        if (match->selected)
        {
            ++selectedCount;
        }
        previousIndex = match->treeIndex;
    }
    navigationValid = navigationValid && selectedCount == 1;

    bool dividerSetValid = !arguments->dividerValue.has_value();
    if (arguments->dividerValue)
    {
        const double requested = *arguments->dividerValue;
        if (!arguments->effectiveCompact && dividerPattern != nullptr &&
            requested >= sidebar.dividerMinimum &&
            requested <= sidebar.dividerMaximum &&
            SUCCEEDED(dividerPattern->SetValue(requested)))
        {
            Sleep(200);
            double observed = 0.0;
            if (SUCCEEDED(dividerPattern->get_CurrentValue(&observed)))
            {
                dividerSetValid = std::abs(observed - requested) < 0.01;
                sidebar.dividerValue = observed;
            }
        }
        std::wcout << L"divider_set\t" << requested << L'\t'
                   << sidebar.dividerValue << L'\t'
                   << (dividerSetValid ? L"PASS" : L"FAIL") << L'\n';
    }

    const bool valid = navigationValid && sensitiveNamesSafe && sidebarValid &&
                       captionValid && dividerSetValid;

    std::wcout << L"navigation_semantics\t"
               << (navigationValid ? L"PASS" : L"FAIL") << L'\n';
    std::wcout << L"navigation_selected\t" << selectedCount << L'\t'
               << arguments->selectedControlId << L'\n';
    std::wcout << L"sidebar_semantics\t"
               << (sidebarValid ? L"PASS" : L"FAIL") << L'\n';
    std::wcout << L"pane_toggle_state\t" << sidebar.paneCommandState << L'\n';
    std::wcout << L"sidebar_forms\t"
               << (arguments->preferenceCompact ? L"compact" : L"expanded")
               << L'\t'
               << (arguments->effectiveCompact ? L"compact" : L"expanded")
               << L'\n';
    std::wcout << L"sidebar_range\t" << sidebar.dividerMinimum << L'\t'
               << sidebar.dividerValue << L'\t' << sidebar.dividerMaximum << L'\n';
    std::wcout << L"native_caption\t"
               << (captionValid ? L"PASS" : L"FAIL") << L'\t'
               << (clientOrigin.y - windowBounds.top) << L'\t'
               << nativeCaptionCommandCount << L'\n';
    std::wcout << L"sensitive_names\t" << (sensitiveNamesSafe ? L"PASS" : L"FAIL")
               << L'\n';
    elements.Reset();
    condition.Reset();
    root.Reset();
    automation.Reset();
    CoUninitialize();
    return valid ? 0 : 3;
}
