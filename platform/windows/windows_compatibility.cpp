#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>

#include <cstddef>

#include "platform/windows/resources.h"
#include "platform/windows/windows_compatibility.h"

namespace opa::windows
{
namespace
{

template <std::size_t Size>
[[nodiscard]] int LoadResourceString(const UINT identifier,
                                     wchar_t (&buffer)[Size]) noexcept
{
    return LoadStringW(GetModuleHandleW(nullptr), identifier, buffer,
                       static_cast<int>(Size));
}

template <std::size_t Size>
void WriteResourceToHandle(const HANDLE handle, const UINT identifier) noexcept
{
    wchar_t wide[Size] = {};
    const int wideLength = LoadResourceString(identifier, wide);
    if (wideLength <= 0)
    {
        return;
    }
    char utf8[Size * 4] = {};
    const int utf8Length =
        WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, wideLength, utf8,
                            static_cast<int>(sizeof(utf8)), nullptr, nullptr);
    if (utf8Length <= 0)
    {
        return;
    }
    DWORD written = 0;
    static_cast<void>(
        WriteFile(handle, utf8, static_cast<DWORD>(utf8Length), &written, nullptr));
}

} // namespace

bool MeetsValidatedWindowsBaseline(const WindowsVersion& version) noexcept
{
    return version.available && (version.major > kValidatedWindowsMajorVersion ||
                                 (version.major == kValidatedWindowsMajorVersion &&
                                  version.build >= kValidatedWindowsBuild));
}

bool MeetsMinimumWindowsVersion(const WindowsVersion& version) noexcept
{
    return version.available && (version.major > kValidatedWindowsMajorVersion ||
                                 (version.major == kValidatedWindowsMajorVersion &&
                                  version.build >= kMinimumWindowsBuild));
}

WindowsSupportLevel EvaluateWindowsSupport(const WindowsVersion& version) noexcept
{
    if (!MeetsMinimumWindowsVersion(version))
    {
        return WindowsSupportLevel::Unsupported;
    }
    return MeetsValidatedWindowsBaseline(version) ? WindowsSupportLevel::Validated
                                                  : WindowsSupportLevel::Advisory;
}

WindowsVersion CurrentWindowsVersion() noexcept
{
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (ntdll == nullptr)
    {
        return {};
    }

    using RtlGetVersionFunction = LONG(WINAPI*)(OSVERSIONINFOW*);
    const auto rtlGetVersion =
        reinterpret_cast<RtlGetVersionFunction>(GetProcAddress(ntdll, "RtlGetVersion"));
    if (rtlGetVersion == nullptr)
    {
        return {};
    }

    OSVERSIONINFOW version{};
    version.dwOSVersionInfoSize = sizeof(version);
    if (rtlGetVersion(&version) != 0)
    {
        return {};
    }

    return WindowsVersion{static_cast<std::uint32_t>(version.dwMajorVersion),
                          static_cast<std::uint32_t>(version.dwBuildNumber), true};
}

bool RequiresCompatibilityAdvisory() noexcept
{
    return EvaluateWindowsSupport(CurrentWindowsVersion()) ==
           WindowsSupportLevel::Advisory;
}

CompatibilityAdvisoryTarget SelectCompatibilityAdvisoryTarget(
    const bool advisoryRequired, const application::LaunchDecision& decision) noexcept
{
    if (!advisoryRequired || decision.target == application::LaunchTarget::ResidentHost)
    {
        return CompatibilityAdvisoryTarget::Silent;
    }
    if (decision.target != application::LaunchTarget::Headless)
    {
        return CompatibilityAdvisoryTarget::ManagementWindow;
    }
    if (decision.request.implicit ||
        decision.request.command == application::LaunchCommand::Startup)
    {
        return CompatibilityAdvisoryTarget::Silent;
    }
    return CompatibilityAdvisoryTarget::StandardError;
}

void WriteCompatibilityAdvisoryToStandardError() noexcept
{
    const HANDLE errorHandle = GetStdHandle(STD_ERROR_HANDLE);
    if (errorHandle == nullptr || errorHandle == INVALID_HANDLE_VALUE)
    {
        return;
    }

    WriteResourceToHandle<512>(errorHandle, IDS_COMPATIBILITY_ADVISORY_STDERR);
}

void WriteUnsupportedWindowsToStandardError() noexcept
{
    const HANDLE errorHandle = GetStdHandle(STD_ERROR_HANDLE);
    if (errorHandle == nullptr || errorHandle == INVALID_HANDLE_VALUE)
    {
        return;
    }

    WriteResourceToHandle<256>(errorHandle, IDS_UNSUPPORTED_PLATFORM_STDERR);
}

void ShowUnsupportedWindowsDialog() noexcept
{
    wchar_t body[512] = {};
    wchar_t title[128] = {};
    if (LoadResourceString(IDS_UNSUPPORTED_PLATFORM_DIALOG_BODY, body) <= 0 ||
        LoadResourceString(IDS_UNSUPPORTED_PLATFORM_DIALOG_TITLE, title) <= 0)
    {
        return;
    }
    static_cast<void>(
        MessageBoxW(nullptr, body, title, MB_OK | MB_ICONERROR | MB_SETFOREGROUND));
}

} // namespace opa::windows
