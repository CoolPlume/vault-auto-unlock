#include "secure_storage.h"

#include "platform/windows/application_services_windows.h"
#include "platform/windows/settings_windows.h"

#include <algorithm>
#include <string>
#include <system_error>

namespace opa {
namespace {

constexpr std::size_t kMaxStatusCharacters = 256;

void WipeString(std::string& value) noexcept {
    volatile char* data = value.empty() ? nullptr : value.data();
    for (std::size_t index = 0; index < value.size(); ++index) {
        data[index] = '\0';
    }
    value.clear();
}

}  // namespace

std::filesystem::path StorageDirectory() {
    return windows::ExecutableDirectory();
}

std::filesystem::path CredentialPath() {
    return windows::SettingsPath();
}

std::filesystem::path StatusPath() {
    return windows::StatusPath();
}

bool EnsureStorageDirectory() {
    std::error_code error;
    const auto directory = StorageDirectory();
    return !directory.empty() &&
           std::filesystem::is_directory(directory, error) &&
           !error;
}

bool CredentialExists() {
    if (!windows::IsPlaintextRiskAcknowledged()) {
        return false;
    }
    auto loaded = windows::LoadSettings();
    const bool exists =
        loaded.status == windows::SettingsLoadStatus::Loaded &&
        !loaded.settings.password.empty();
    WipeString(loaded.settings.password);
    return exists;
}

void WriteStatus(const std::string_view status) {
    windows::WindowsLastResultStore store;
    static_cast<void>(store.record(status));
}

void WriteStatus(const std::wstring_view status) {
    std::string ascii;
    ascii.reserve((std::min)(status.size(), kMaxStatusCharacters));
    for (const wchar_t character : status) {
        if (ascii.size() >= kMaxStatusCharacters) {
            break;
        }
        ascii.push_back(
            character >= 0 && character <= 0x7f
                ? static_cast<char>(character)
                : '?');
    }
    WriteStatus(ascii);
}

bool LoadCredential(SecureBuffer<char>& out) {
    out.reset();
    if (!windows::IsPlaintextRiskAcknowledged()) {
        return false;
    }
    auto loaded = windows::LoadSettings();
    if (loaded.status != windows::SettingsLoadStatus::Loaded ||
        loaded.settings.password.empty()) {
        WipeString(loaded.settings.password);
        return false;
    }

    const std::size_t size = loaded.settings.password.size();
    if (!out.allocate(size, 1)) {
        WipeString(loaded.settings.password);
        return false;
    }
    std::copy_n(
        loaded.settings.password.data(),
        size,
        out.data());
    WipeString(loaded.settings.password);
    return true;
}

bool SaveCredential(
    const char* password,
    const std::size_t length) {
    if (password == nullptr || length == 0) {
        return false;
    }

    auto loaded = windows::LoadSettings();
    if (loaded.status == windows::SettingsLoadStatus::Invalid ||
        loaded.status == windows::SettingsLoadStatus::IoError) {
        WipeString(loaded.settings.password);
        return false;
    }

    loaded.settings.password.assign(password, length);
    std::wstring error;
    const bool saved =
        windows::SaveSettings(loaded.settings, error);
    WipeString(loaded.settings.password);
    return saved;
}

int RunSetupDialog() {
    WriteStatus("setup_requires_gui");
    return 64;
}

}  // namespace opa
