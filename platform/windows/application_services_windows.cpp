#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <shellapi.h>

#include "platform/windows/application_services_windows.h"

#include "platform/windows/settings_windows.h"
#include "platform/windows/startup_windows.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <system_error>
#include <utility>

namespace opa::windows {
namespace {

constexpr wchar_t kAutomaticUnlockMutexName[] =
    L"Local\\VaultAutoUnlock-v1";

[[nodiscard]] opa::application::Error LastResultError(
    std::string diagnostic,
    const int nativeCode = 0) {
    return opa::application::Error{
        opa::application::ErrorCode::StorageUnavailable,
        std::move(diagnostic),
        nativeCode};
}

[[nodiscard]] std::expected<std::string, opa::application::Error>
ReadLastResultFile(const std::filesystem::path& path) {
    if (path.empty() || path.parent_path().empty()) {
        return std::unexpected(LastResultError(
            "last_result_directory"));
    }
    std::error_code error;
    const auto status = std::filesystem::symlink_status(path, error);
    if (error == std::errc::no_such_file_or_directory ||
        (!error &&
         status.type() == std::filesystem::file_type::not_found)) {
        return std::string{};
    }
    if (error) {
        return std::unexpected(LastResultError(
            "last_result_status", error.value()));
    }
    if (!std::filesystem::is_regular_file(status) ||
        std::filesystem::is_symlink(status)) {
        return std::unexpected(LastResultError(
            "last_result_not_regular"));
    }

    const std::uintmax_t size =
        std::filesystem::file_size(path, error);
    if (error ||
        size > opa::application::kMaximumLastResultBytes + 2) {
        return std::unexpected(LastResultError(
            "last_result_size", error.value()));
    }

    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return std::unexpected(LastResultError(
            "open_last_result"));
    }
    std::string value(
        (std::istreambuf_iterator<char>(input)),
        std::istreambuf_iterator<char>());
    if (!input.good() && !input.eof()) {
        return std::unexpected(LastResultError(
            "read_last_result"));
    }
    if (!value.empty() && value.back() == '\n') {
        value.pop_back();
        if (!value.empty() && value.back() == '\r') {
            value.pop_back();
        }
    } else if (!value.empty() && value.back() == '\r') {
        value.pop_back();
    }
    if (!value.empty() &&
        !opa::application::IsValidLastResult(value)) {
        return std::unexpected(LastResultError(
            "invalid_last_result"));
    }
    return value;
}

[[nodiscard]] std::expected<void, opa::application::Error>
WriteLastResultFile(
    const std::filesystem::path& path,
    const std::string_view value) {
    if (!opa::application::IsValidLastResult(value)) {
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::Internal,
            "invalid_last_result"});
    }

    std::error_code error;
    if (path.empty() || path.parent_path().empty() ||
        !std::filesystem::is_directory(path.parent_path(), error) ||
        error) {
        return std::unexpected(LastResultError(
            "last_result_directory", error.value()));
    }

    const auto destinationStatus =
        std::filesystem::symlink_status(path, error);
    if (error != std::errc::no_such_file_or_directory && error) {
        return std::unexpected(LastResultError(
            "last_result_status", error.value()));
    }
    if (!error &&
        destinationStatus.type() != std::filesystem::file_type::not_found &&
        (!std::filesystem::is_regular_file(destinationStatus) ||
         std::filesystem::is_symlink(destinationStatus))) {
        return std::unexpected(LastResultError(
            "last_result_not_regular"));
    }

    const std::filesystem::path temporary =
        path.parent_path() /
        (L".opa-last-result-" +
         std::to_wstring(GetCurrentProcessId()) + L"-" +
         std::to_wstring(GetCurrentThreadId()) + L".tmp");
    const HANDLE file = CreateFileW(
        temporary.c_str(),
        GENERIC_WRITE,
        0,
        nullptr,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return std::unexpected(LastResultError(
            "create_last_result", static_cast<int>(GetLastError())));
    }

    const DWORD expectedBytes = static_cast<DWORD>(value.size());
    DWORD written = 0;
    const bool contentWritten =
        WriteFile(
            file,
            value.data(),
            expectedBytes,
            &written,
            nullptr) != FALSE &&
        written == expectedBytes;
    constexpr char newline = '\n';
    const bool newlineWritten =
        contentWritten &&
        WriteFile(file, &newline, 1, &written, nullptr) != FALSE &&
        written == 1;
    const DWORD writeError =
        newlineWritten ? ERROR_SUCCESS : GetLastError();
    const bool closed = CloseHandle(file) != FALSE;
    const DWORD closeError = closed ? ERROR_SUCCESS : GetLastError();

    if (!newlineWritten || !closed) {
        std::filesystem::remove(temporary, error);
        return std::unexpected(LastResultError(
            newlineWritten ? "close_last_result" : "write_last_result",
            static_cast<int>(newlineWritten ? closeError : writeError)));
    }
    if (MoveFileExW(
            temporary.c_str(),
            path.c_str(),
            MOVEFILE_REPLACE_EXISTING) == FALSE) {
        const DWORD moveError = GetLastError();
        std::filesystem::remove(temporary, error);
        return std::unexpected(LastResultError(
            "replace_last_result", static_cast<int>(moveError)));
    }
    return {};
}

[[nodiscard]] std::string ToUtf8Lossy(
    const std::wstring_view value) {
    std::string converted;
    if (WideToUtf8(value, converted)) {
        return converted;
    }
    converted.reserve(value.size());
    for (const wchar_t character : value) {
        converted.push_back(
            character >= 0 && character <= 0x7f
                ? static_cast<char>(character)
                : '?');
    }
    return converted;
}

class WindowsOperationLease final : public opa::application::OperationLease {
public:
    explicit WindowsOperationLease(const HANDLE mutex) noexcept
        : mutex_(mutex) {}

    ~WindowsOperationLease() override {
        if (mutex_ != nullptr) {
            ReleaseMutex(mutex_);
            CloseHandle(mutex_);
        }
    }

    WindowsOperationLease(const WindowsOperationLease&) = delete;
    WindowsOperationLease& operator=(const WindowsOperationLease&) = delete;

private:
    HANDLE mutex_ = nullptr;
};

[[nodiscard]] opa::application::StartupState ToCoreStartupState(
    const StartupInspection& inspection) {
    return opa::application::StartupState{
        inspection.desired,
        inspection.present,
        inspection.matches,
        ToUtf8Lossy(
            !inspection.error.empty()
                ? std::wstring_view(inspection.error)
                : std::wstring_view(inspection.actualCommand))};
}

[[nodiscard]] AppSettings SettingsForStartup(
    const bool desired) {
    AppSettings settings;
    settings.residentStartup = desired;
    return settings;
}

}  // namespace

WindowsLastResultStore::WindowsLastResultStore()
    : WindowsLastResultStore(StatusPath()) {}

WindowsLastResultStore::WindowsLastResultStore(
    std::filesystem::path path)
    : path_(std::move(path)) {}

std::expected<std::string, opa::application::Error>
WindowsLastResultStore::read() {
    return ReadLastResultFile(path_);
}

std::expected<void, opa::application::Error>
WindowsLastResultStore::record(
    const std::string_view value) {
    return WriteLastResultFile(path_, value);
}

std::expected<opa::application::StoredSettings, opa::application::Error>
WindowsSettingsStore::load() {
    auto loaded = LoadSettings();
    switch (loaded.status) {
        case SettingsLoadStatus::Loaded:
            return opa::application::StoredSettings{
                std::move(loaded.settings), true};
        case SettingsLoadStatus::Missing:
            return opa::application::StoredSettings{AppSettings{}, false};
        case SettingsLoadStatus::Invalid:
            return std::unexpected(opa::application::Error{
                opa::application::ErrorCode::InvalidSettings,
                ToUtf8Lossy(loaded.error)});
        case SettingsLoadStatus::IoError:
            return std::unexpected(opa::application::Error{
                opa::application::ErrorCode::SettingsIo,
                ToUtf8Lossy(loaded.error)});
    }
    return std::unexpected(
        opa::application::Error{opa::application::ErrorCode::Internal});
}

std::expected<void, opa::application::Error> WindowsSettingsStore::save(
    const opa::domain::AppSettings& settings) {
    std::wstring error;
    if (SaveSettings(settings, error)) {
        return {};
    }
    return std::unexpected(opa::application::Error{
        opa::application::ErrorCode::SettingsIo,
        ToUtf8Lossy(error)});
}

std::expected<opa::application::StartupState, opa::application::Error>
WindowsStartupRegistration::inspect(const bool desired) {
    const StartupInspection inspection =
        InspectStartupRegistration(SettingsForStartup(desired));
    if (!inspection.error.empty()) {
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::StartupRegistration,
            ToUtf8Lossy(inspection.error)});
    }
    return ToCoreStartupState(inspection);
}

std::expected<opa::application::StartupState, opa::application::Error>
WindowsStartupRegistration::apply(const bool desired) {
    const AppSettings settings = SettingsForStartup(desired);
    std::wstring error;
    if (!ApplyStartupRegistration(settings, error)) {
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::StartupRegistration,
            ToUtf8Lossy(error)});
    }
    return inspect(desired);
}

void WindowsStartupRegistration::openSystemSettings() {
    static_cast<void>(ShellExecuteW(
        nullptr, L"open", L"ms-settings:startupapps", nullptr, nullptr,
        SW_SHOWNORMAL));
}

std::expected<opa::application::LeaseAttempt, opa::application::Error>
WindowsOperationGate::tryAcquire() {
    if (!IsPlaintextRiskAcknowledged()) {
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::CredentialRiskAcknowledgementRequired,
            "plaintext_risk_acknowledgement_required"});
    }
    const HANDLE mutex = CreateMutexW(
        nullptr, FALSE, kAutomaticUnlockMutexName);
    if (mutex == nullptr) {
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::PlatformInitialization,
            "CreateMutexW",
            static_cast<int>(GetLastError())});
    }

    const DWORD waitResult = WaitForSingleObject(mutex, 0);
    const bool ownsMutex =
        waitResult == WAIT_OBJECT_0 || waitResult == WAIT_ABANDONED;
    if (!ownsMutex) {
        CloseHandle(mutex);
        if (waitResult == WAIT_TIMEOUT) {
            return opa::application::LeaseAttempt{};
        }
        return std::unexpected(opa::application::Error{
            opa::application::ErrorCode::PlatformInitialization,
            "WaitForSingleObject",
            static_cast<int>(GetLastError())});
    }

    opa::application::LeaseAttempt attempt;
    attempt.lease = std::make_unique<WindowsOperationLease>(mutex);
    return attempt;
}

}  // namespace opa::windows
