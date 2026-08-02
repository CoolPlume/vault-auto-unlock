#include "pch.h"

#include <string_view>

int __stdcall wXamlGeneratedMain(HINSTANCE, HINSTANCE, PWSTR, int);

namespace
{

[[nodiscard]] bool IsHeadlessSmokeCommand() noexcept
{
    int argumentCount = 0;
    wchar_t** arguments = CommandLineToArgvW(GetCommandLineW(), &argumentCount);
    if (arguments == nullptr)
    {
        return false;
    }

    const bool isHeadless = argumentCount == 2 &&
        std::wstring_view(arguments[1]) == L"headless-smoke";
    LocalFree(arguments);
    return isHeadless;
}

void WriteHeadlessSmokeResult() noexcept
{
    constexpr char message[] = "headless-smoke:ok\r\n";
    const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (output == nullptr || output == INVALID_HANDLE_VALUE)
    {
        return;
    }

    DWORD written = 0;
    static_cast<void>(WriteFile(
        output,
        message,
        static_cast<DWORD>(sizeof(message) - 1),
        &written,
        nullptr));
}

} // namespace

int WINAPI wWinMain(
    HINSTANCE instance,
    HINSTANCE previousInstance,
    PWSTR commandLine,
    int showCommand)
{
    if (IsHeadlessSmokeCommand())
    {
        WriteHeadlessSmokeResult();
        return 0;
    }

    return wXamlGeneratedMain(
        instance,
        previousInstance,
        commandLine,
        showCommand);
}
