#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include "application/settings/settings_codec.h"
#include "platform/windows/settings_windows.h"

#include <algorithm>
#include <cstdint>
#include <cwchar>
#include <fstream>
#include <limits>
#include <optional>
#include <system_error>
#include <utility>
#include <vector>

namespace opa::windows {
namespace {

constexpr char kSettingsFileName[] = "settings.ini";
constexpr char kStatusFileName[] = "last-status.txt";
constexpr char kPlaintextRiskAcknowledgementFileName[] =
    "plaintext-risk-acknowledged";
constexpr char kPlaintextRiskAcknowledgementContents[] = "acknowledged-v1\r\n";

[[nodiscard]] std::wstring Win32ErrorMessage(
    const wchar_t* operation,
    const DWORD code) {
    wchar_t* systemMessage = nullptr;
    const DWORD length = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER |
            FORMAT_MESSAGE_FROM_SYSTEM |
            FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr,
        code,
        0,
        reinterpret_cast<wchar_t*>(&systemMessage),
        0,
        nullptr);

    std::wstring message(operation);
    message.append(L"失败");
    if (length != 0 && systemMessage != nullptr) {
        std::size_t messageLength = std::wcslen(systemMessage);
        while (messageLength > 0 &&
               (systemMessage[messageLength - 1] == L'\r' ||
                systemMessage[messageLength - 1] == L'\n')) {
            systemMessage[--messageLength] = L'\0';
        }
        message.append(L"：");
        message.append(systemMessage);
    } else {
        message.append(L"，错误代码 ");
        message.append(std::to_wstring(code));
    }
    if (systemMessage != nullptr) {
        LocalFree(systemMessage);
    }
    return message;
}

[[nodiscard]] bool IsRegularFileOrMissing(
    const std::filesystem::path& path,
    std::wstring& error) {
    std::error_code statusError;
    const auto status =
        std::filesystem::symlink_status(path, statusError);
    if (statusError == std::errc::no_such_file_or_directory) {
        return true;
    }
    if (statusError) {
        error = L"无法检查 settings.ini 文件类型";
        return false;
    }
    if (!std::filesystem::is_regular_file(status) ||
        std::filesystem::is_symlink(status)) {
        error = L"settings.ini 必须是普通文件，不能是目录或符号链接";
        return false;
    }
    return true;
}

[[nodiscard]] std::wstring DescribeSettingsError(
    const opa::domain::SettingsError& error) {
    const auto withLine = [&](const std::wstring_view description) {
        if (error.line == 0) {
            return std::wstring(description);
        }
        return L"settings.ini 第 " + std::to_wstring(error.line) +
            L" 行" + std::wstring(description);
    };

    switch (error.code) {
        case opa::domain::SettingsErrorCode::DocumentTooLarge:
            return L"settings.ini 超过允许大小";
        case opa::domain::SettingsErrorCode::InvalidSection:
            return withLine(L"的分区格式无效");
        case opa::domain::SettingsErrorCode::MissingEquals:
            return withLine(L"缺少等号");
        case opa::domain::SettingsErrorCode::MissingSectionOrKey:
            return withLine(L"缺少分区或键名");
        case opa::domain::SettingsErrorCode::DuplicateKey:
            return withLine(L"重复定义了同一设置");
        case opa::domain::SettingsErrorCode::InvalidValue:
            return withLine(L"的值无效");
        case opa::domain::SettingsErrorCode::IncompleteWindowPlacement:
            return L"settings.ini 的窗口位置设置不完整";
        case opa::domain::SettingsErrorCode::InvalidPassword:
            return L"密码必须是有效的单行 UTF-8 文本，且不超过 16 KiB";
        case opa::domain::SettingsErrorCode::PasswordRequiredForLoginUnlock:
            return L"启用“登录后自动解锁”前必须先保存密码";
        case opa::domain::SettingsErrorCode::InvalidLoginDelay:
            return L"登录后等待时间必须在 0–600 秒之间";
        case opa::domain::SettingsErrorCode::InvalidUnlockTimeout:
            return L"解锁最长等待时间必须在 10–180 秒之间";
        case opa::domain::SettingsErrorCode::InvalidWindowPlacement:
            return L"窗口位置或尺寸超出允许范围";
        case opa::domain::SettingsErrorCode::UnsupportedFormatVersion:
            return L"settings.ini 来自更新版本；当前版本只读保留，不会覆盖";
    }
    return L"settings.ini 内容无效";
}

[[nodiscard]] bool ReadExistingSettingsForSafeWrite(
    const std::filesystem::path& path,
    std::optional<std::string>& contents,
    std::wstring& error) {
    contents.reset();
    std::error_code fileError;
    const auto status = std::filesystem::symlink_status(path, fileError);
    if (fileError == std::errc::no_such_file_or_directory ||
        (!fileError && status.type() == std::filesystem::file_type::not_found)) {
        return true;
    }
    if (fileError || !std::filesystem::is_regular_file(status) ||
        std::filesystem::is_symlink(status)) {
        error = L"无法安全检查现有 settings.ini";
        return false;
    }
    const std::uintmax_t size = std::filesystem::file_size(path, fileError);
    if (fileError || size > opa::application::kMaximumSettingsBytes) {
        error = L"现有 settings.ini 过大或无法读取；不会覆盖";
        return false;
    }

    std::ifstream input(path, std::ios::binary);
    std::string bytes((std::istreambuf_iterator<char>(input)),
                      std::istreambuf_iterator<char>());
    if (!input.good() && !input.eof()) {
        error = L"无法读取现有 settings.ini；不会覆盖";
        return false;
    }
    const auto formatVersion = opa::application::SettingsFormatVersion(bytes);
    if (!formatVersion) {
        error = DescribeSettingsError(formatVersion.error());
        return false;
    }
    if (*formatVersion > opa::application::kCurrentSettingsFormatVersion) {
        error = L"settings.ini 来自更新版本；当前版本只读保留，不会覆盖";
        return false;
    }
    contents = std::move(bytes);
    return true;
}

}  // namespace

std::filesystem::path ExecutablePath() {
    std::vector<wchar_t> buffer(512, L'\0');
    for (;;) {
        const DWORD copied = GetModuleFileNameW(
            nullptr,
            buffer.data(),
            static_cast<DWORD>(buffer.size()));
        if (copied == 0) {
            return {};
        }
        if (copied < buffer.size() - 1) {
            return std::filesystem::path(
                std::wstring(buffer.data(), copied));
        }
        if (buffer.size() >= 32768) {
            return {};
        }
        buffer.resize(buffer.size() * 2, L'\0');
    }
}

std::filesystem::path ExecutableDirectory() {
    const auto executable = ExecutablePath();
    if (!executable.empty()) {
        return executable.parent_path();
    }
    std::error_code ignored;
    return std::filesystem::current_path(ignored);
}

std::filesystem::path SettingsPath() {
    return ExecutableDirectory() / kSettingsFileName;
}

std::filesystem::path StatusPath() {
    return ExecutableDirectory() / kStatusFileName;
}

std::filesystem::path PlaintextRiskAcknowledgementPath() {
    return ExecutableDirectory() / kPlaintextRiskAcknowledgementFileName;
}

SettingsLoadResult LoadSettings() {
    SettingsLoadResult result = LoadSettingsFromPath(SettingsPath());
    if (result.status == SettingsLoadStatus::Loaded) {
        result.settings.plaintextRiskAcknowledged =
            IsPlaintextRiskAcknowledged();
    }
    return result;
}

SettingsLoadResult LoadSettingsFromPath(
    const std::filesystem::path& path) {
    SettingsLoadResult result;

    std::error_code fileError;
    const auto status = std::filesystem::symlink_status(path, fileError);
    if (fileError == std::errc::no_such_file_or_directory) {
        result.status = SettingsLoadStatus::Missing;
        return result;
    }
    if (fileError) {
        result.status = SettingsLoadStatus::IoError;
        result.error = L"无法检查 settings.ini";
        return result;
    }
    if (!std::filesystem::is_regular_file(status) ||
        std::filesystem::is_symlink(status)) {
        result.status = SettingsLoadStatus::Invalid;
        result.error =
            L"settings.ini 必须是普通文件，不能是目录或符号链接";
        return result;
    }

    const std::uintmax_t size =
        std::filesystem::file_size(path, fileError);
    if (fileError || size > opa::application::kMaximumSettingsBytes) {
        result.status = SettingsLoadStatus::Invalid;
        result.error = L"settings.ini 过大或无法读取";
        return result;
    }

    std::ifstream input(path, std::ios::binary);
    if (!input) {
        result.status = SettingsLoadStatus::IoError;
        result.error = L"无法打开 settings.ini";
        return result;
    }

    const std::string text(
        (std::istreambuf_iterator<char>(input)),
        std::istreambuf_iterator<char>());
    if (!input.good() && !input.eof()) {
        result.status = SettingsLoadStatus::IoError;
        result.error = L"读取 settings.ini 时发生错误";
        return result;
    }

    auto parsed = opa::application::ParseSettings(text);
    if (!parsed) {
        result.status = SettingsLoadStatus::Invalid;
        result.error = DescribeSettingsError(parsed.error());
        return result;
    }
    result.status = SettingsLoadStatus::Loaded;
    result.settings = std::move(*parsed);
    return result;
}

bool SaveSettings(
    const AppSettings& settings,
    std::wstring& error) {
    if (!settings.password.empty() && !IsPlaintextRiskAcknowledged()) {
        error = L"保存密码前必须先确认明文存储风险";
        return false;
    }
    return SaveSettingsToPath(SettingsPath(), settings, error);
}

bool SaveSettingsToPath(
    const std::filesystem::path& path,
    const AppSettings& settings,
    std::wstring& error) {
    error.clear();
    auto serialized = opa::application::SerializeSettings(settings);
    if (!serialized) {
        error = DescribeSettingsError(serialized.error());
        return false;
    }
    if (!IsRegularFileOrMissing(path, error)) {
        return false;
    }
    std::optional<std::string> originalContents;
    if (!ReadExistingSettingsForSafeWrite(path, originalContents, error)) {
        return false;
    }

    std::error_code directoryError;
    if (!std::filesystem::is_directory(
            path.parent_path(), directoryError) ||
        directoryError) {
        error = L"程序所在目录不可用";
        return false;
    }

    const std::filesystem::path temporary =
        path.parent_path() /
        (L".opa-settings-" +
         std::to_wstring(GetCurrentProcessId()) + L".tmp");
    {
        std::ofstream output(
            temporary,
            std::ios::binary | std::ios::trunc);
        if (!output) {
            error = L"无法创建 settings.ini 临时文件";
            return false;
        }
        output.write(
            serialized->data(),
            static_cast<std::streamsize>(serialized->size()));
        output.flush();
        if (!output) {
            error = L"写入 settings.ini 临时文件失败";
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            return false;
        }
    }

    const HANDLE temporaryHandle = CreateFileW(
        temporary.c_str(),
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (temporaryHandle != INVALID_HANDLE_VALUE) {
        FlushFileBuffers(temporaryHandle);
        CloseHandle(temporaryHandle);
    }

    std::optional<std::string> currentContents;
    if (!ReadExistingSettingsForSafeWrite(path, currentContents, error) ||
        currentContents != originalContents) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        if (error.empty()) {
            error = L"settings.ini 在保存期间发生变化；为避免覆盖，保存已停止";
        }
        return false;
    }
    const bool destinationExists = currentContents.has_value();
    BOOL replaced = FALSE;
    if (destinationExists) {
        replaced = ReplaceFileW(
            path.c_str(),
            temporary.c_str(),
            nullptr,
            REPLACEFILE_WRITE_THROUGH,
            nullptr,
            nullptr);
    } else {
        replaced = MoveFileExW(
            temporary.c_str(),
            path.c_str(),
            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    }
    if (!replaced) {
        const DWORD code = GetLastError();
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        error = Win32ErrorMessage(L"保存 settings.ini", code);
        return false;
    }
    return true;
}

bool ImportLegacySettingsFromPath(
    const std::filesystem::path& source,
    std::wstring& error) {
    return ImportLegacySettingsToPath(source, SettingsPath(), error);
}

bool ImportLegacySettingsToPath(
    const std::filesystem::path& source,
    const std::filesystem::path& destination,
    std::wstring& error) {
    error.clear();
    if (source.empty() || destination.empty()) {
        error = L"请选择旧版 settings.ini";
        return false;
    }

    std::error_code pathError;
    if (std::filesystem::exists(destination, pathError) || pathError) {
        error = pathError ? L"无法检查当前设置文件"
                          : L"当前设置文件已存在；为避免覆盖，不能导入";
        return false;
    }

    auto loaded = LoadSettingsFromPath(source);
    if (loaded.status != SettingsLoadStatus::Loaded) {
        error = loaded.error.empty() ? L"所选旧版设置文件无效" : loaded.error;
        return false;
    }

    AppSettings imported = std::move(loaded.settings);
    imported.loginUnlock = false;
    imported.residentStartup = false;
    const bool saved = SaveSettingsToPath(destination, imported, error);
    std::fill(imported.password.begin(), imported.password.end(), '\0');
    imported.password.clear();
    return saved;
}

bool IsPlaintextRiskAcknowledged() noexcept {
    return IsPlaintextRiskAcknowledgedAtPath(PlaintextRiskAcknowledgementPath());
}

bool IsPlaintextRiskAcknowledgedAtPath(
    const std::filesystem::path& path) noexcept {
    try {
        std::error_code error;
        const auto status = std::filesystem::symlink_status(path, error);
        if (error || !std::filesystem::is_regular_file(status) ||
            std::filesystem::is_symlink(status) ||
            std::filesystem::file_size(path, error) !=
                sizeof(kPlaintextRiskAcknowledgementContents) - 1 ||
            error) {
            return false;
        }
        std::ifstream input(path, std::ios::binary);
        if (!input.is_open()) {
            return false;
        }
        const std::string value((std::istreambuf_iterator<char>(input)),
                                std::istreambuf_iterator<char>());
        return !input.bad() && value == kPlaintextRiskAcknowledgementContents;
    } catch (...) {
        return false;
    }
}

bool RecordPlaintextRiskAcknowledgement(std::wstring& error) noexcept {
    return RecordPlaintextRiskAcknowledgementAtPath(
        PlaintextRiskAcknowledgementPath(), error);
}

bool RecordPlaintextRiskAcknowledgementAtPath(
    const std::filesystem::path& path,
    std::wstring& error) noexcept {
    try {
        error.clear();
        if (path.empty() || path.parent_path().empty()) {
            error = L"无法确定风险确认文件路径";
            return false;
        }
        std::error_code statusError;
        const auto existing = std::filesystem::symlink_status(path, statusError);
        if (statusError != std::errc::no_such_file_or_directory && statusError) {
            error = L"无法检查风险确认文件";
            return false;
        }
        if (!statusError && existing.type() != std::filesystem::file_type::not_found &&
            (!std::filesystem::is_regular_file(existing) ||
             std::filesystem::is_symlink(existing))) {
            error = L"风险确认文件必须是普通文件";
            return false;
        }

        const std::filesystem::path temporary =
            path.parent_path() /
            (L".vau-plaintext-risk-" + std::to_wstring(GetCurrentProcessId()) +
             L".tmp");
        {
            std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
            output.write(kPlaintextRiskAcknowledgementContents,
                         sizeof(kPlaintextRiskAcknowledgementContents) - 1);
            output.flush();
            if (!output) {
                std::error_code ignored;
                std::filesystem::remove(temporary, ignored);
                error = L"无法保存风险确认";
                return false;
            }
        }
        if (!MoveFileExW(temporary.c_str(), path.c_str(),
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            const DWORD code = GetLastError();
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            error = Win32ErrorMessage(L"保存风险确认", code);
            return false;
        }
        return true;
    } catch (...) {
        error = L"无法保存风险确认";
        return false;
    }
}

bool ParseSettingsText(
    const std::string_view text,
    AppSettings& settings,
    std::wstring& error) {
    auto parsed = opa::application::ParseSettings(text);
    if (!parsed) {
        settings = AppSettings{};
        error = DescribeSettingsError(parsed.error());
        return false;
    }
    settings = std::move(*parsed);
    error.clear();
    return true;
}

bool SerializeSettings(
    const AppSettings& settings,
    std::string& text,
    std::wstring& error) {
    auto serialized = opa::application::SerializeSettings(settings);
    if (!serialized) {
        text.clear();
        error = DescribeSettingsError(serialized.error());
        return false;
    }
    text = std::move(*serialized);
    error.clear();
    return true;
}

bool ValidateSettings(
    const AppSettings& settings,
    std::wstring& error) {
    auto validation = opa::domain::ValidateSettings(settings);
    if (!validation) {
        error = DescribeSettingsError(validation.error());
        return false;
    }
    error.clear();
    return true;
}

bool Utf8ToWide(
    const std::string_view input,
    std::wstring& output) {
    output.clear();
    if (input.empty()) {
        return true;
    }
    if (input.size() >
        static_cast<std::size_t>((std::numeric_limits<int>::max)())) {
        return false;
    }
    const int required = MultiByteToWideChar(
        CP_UTF8,
        MB_ERR_INVALID_CHARS,
        input.data(),
        static_cast<int>(input.size()),
        nullptr,
        0);
    if (required <= 0) {
        return false;
    }
    output.resize(static_cast<std::size_t>(required));
    return MultiByteToWideChar(
               CP_UTF8,
               MB_ERR_INVALID_CHARS,
               input.data(),
               static_cast<int>(input.size()),
               output.data(),
               required) == required;
}

bool WideToUtf8(
    const std::wstring_view input,
    std::string& output) {
    output.clear();
    if (input.empty()) {
        return true;
    }
    if (input.size() >
        static_cast<std::size_t>((std::numeric_limits<int>::max)())) {
        return false;
    }
    const int required = WideCharToMultiByte(
        CP_UTF8,
        WC_ERR_INVALID_CHARS,
        input.data(),
        static_cast<int>(input.size()),
        nullptr,
        0,
        nullptr,
        nullptr);
    if (required <= 0) {
        return false;
    }
    output.resize(static_cast<std::size_t>(required));
    return WideCharToMultiByte(
               CP_UTF8,
               WC_ERR_INVALID_CHARS,
               input.data(),
               static_cast<int>(input.size()),
               output.data(),
               required,
               nullptr,
               nullptr) == required;
}

const wchar_t* ClosePreferenceLabel(
    const ClosePreference preference) noexcept {
    switch (preference) {
        case ClosePreference::Ask:
            return L"每次询问";
        case ClosePreference::Exit:
            return L"退出程序";
        case ClosePreference::Resident:
            return L"驻留托盘";
    }
    return L"每次询问";
}

}  // namespace opa::windows
