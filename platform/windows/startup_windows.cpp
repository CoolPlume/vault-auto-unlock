#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include "platform/windows/startup_windows.h"

#include <limits>
#include <vector>

namespace opa::windows {
namespace {

constexpr wchar_t kRunSubkey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kRunValueName[] = L"VaultAutoUnlock";

bool EqualOrdinalNoCase(
    const std::wstring_view left,
    const std::wstring_view right) noexcept {
    if (left.size() >
            static_cast<std::size_t>((std::numeric_limits<int>::max)()) ||
        right.size() >
            static_cast<std::size_t>((std::numeric_limits<int>::max)())) {
        return false;
    }
    return CompareStringOrdinal(
               left.data(),
               static_cast<int>(left.size()),
               right.data(),
               static_cast<int>(right.size()),
               TRUE) == CSTR_EQUAL;
}

bool ReadStartupValue(
    bool& present,
    std::wstring& value,
    std::wstring& error) {
    present = false;
    value.clear();
    error.clear();

    DWORD type = 0;
    DWORD bytes = 0;
    LONG result = RegGetValueW(
        HKEY_CURRENT_USER,
        kRunSubkey,
        kRunValueName,
        RRF_RT_REG_SZ,
        &type,
        nullptr,
        &bytes);
    if (result == ERROR_FILE_NOT_FOUND) {
        return true;
    }
    if (result != ERROR_SUCCESS) {
        error =
            L"读取当前用户启动项失败，错误代码 " +
            std::to_wstring(result);
        return false;
    }
    if (bytes < sizeof(wchar_t) || bytes > 64 * 1024) {
        error = L"当前用户启动项的内容无效";
        return false;
    }

    std::vector<wchar_t> buffer(
        bytes / sizeof(wchar_t) + 1, L'\0');
    result = RegGetValueW(
        HKEY_CURRENT_USER,
        kRunSubkey,
        kRunValueName,
        RRF_RT_REG_SZ,
        &type,
        buffer.data(),
        &bytes);
    if (result != ERROR_SUCCESS) {
        error =
            L"读取当前用户启动项失败，错误代码 " +
            std::to_wstring(result);
        return false;
    }
    present = true;
    value.assign(buffer.data());
    return true;
}

}  // namespace

std::wstring StartupCommandForExecutable(
    const std::filesystem::path& executable) {
    if (executable.empty()) {
        return {};
    }
    std::wstring command = L"\"";
    command.append(executable.wstring());
    command.append(L"\" startup");
    return command;
}

std::wstring ExpectedStartupCommand() {
    return StartupCommandForExecutable(ExecutablePath());
}

StartupInspection InspectStartupRegistration(
    const AppSettings& settings) {
    StartupInspection inspection;
    inspection.desired =
        settings.loginUnlock || settings.residentStartup;
    if (!ReadStartupValue(
            inspection.present,
            inspection.actualCommand,
            inspection.error)) {
        return inspection;
    }

    if (!inspection.desired) {
        inspection.matches = !inspection.present;
        return inspection;
    }

    const std::wstring expected = ExpectedStartupCommand();
    inspection.matches =
        inspection.present && !expected.empty() &&
        EqualOrdinalNoCase(inspection.actualCommand, expected);
    return inspection;
}

bool ApplyStartupRegistration(
    const AppSettings& settings,
    std::wstring& error) {
    error.clear();
    const bool desired =
        settings.loginUnlock || settings.residentStartup;

    HKEY key = nullptr;
    const REGSAM access =
        desired ? KEY_SET_VALUE : (KEY_SET_VALUE | KEY_QUERY_VALUE);
    LONG result = RegOpenKeyExW(
        HKEY_CURRENT_USER,
        kRunSubkey,
        0,
        access,
        &key);
    if (result == ERROR_FILE_NOT_FOUND && desired) {
        result = RegCreateKeyExW(
            HKEY_CURRENT_USER,
            kRunSubkey,
            0,
            nullptr,
            REG_OPTION_NON_VOLATILE,
            KEY_SET_VALUE,
            nullptr,
            &key,
            nullptr);
    }
    if (result == ERROR_FILE_NOT_FOUND && !desired) {
        return true;
    }
    if (result != ERROR_SUCCESS || key == nullptr) {
        error =
            L"打开当前用户启动项失败，错误代码 " +
            std::to_wstring(result);
        return false;
    }

    if (desired) {
        const std::wstring command = ExpectedStartupCommand();
        if (command.empty()) {
            RegCloseKey(key);
            error = L"无法确定当前程序路径";
            return false;
        }
        result = RegSetValueExW(
            key,
            kRunValueName,
            0,
            REG_SZ,
            reinterpret_cast<const BYTE*>(command.c_str()),
            static_cast<DWORD>(
                (command.size() + 1) * sizeof(wchar_t)));
    } else {
        result = RegDeleteValueW(key, kRunValueName);
        if (result == ERROR_FILE_NOT_FOUND) {
            result = ERROR_SUCCESS;
        }
    }
    RegCloseKey(key);

    if (result != ERROR_SUCCESS) {
        error =
            L"更新当前用户启动项失败，错误代码 " +
            std::to_wstring(result);
        return false;
    }
    return true;
}

}  // namespace opa::windows
