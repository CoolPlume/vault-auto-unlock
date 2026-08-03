#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>

#include "domain/settings.h"
#include "platform/windows/application_services_windows.h"
#include "platform/windows/settings_windows.h"
#include "platform/windows/startup_windows.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <system_error>

namespace
{

int failures = 0;

void Check(const bool condition, const char* expression, const int line)
{
    if (condition)
    {
        return;
    }
    std::cerr << "FAILED line " << line << ": " << expression << '\n';
    ++failures;
}

#define CHECK(expression) Check((expression), #expression, __LINE__)

void TestDefaults()
{
    opa::windows::AppSettings settings;
    std::wstring error;
    CHECK(opa::windows::ParseSettingsText("", settings, error));
    CHECK(settings.password.empty());
    CHECK(!settings.loginUnlock);
    CHECK(!settings.residentStartup);
    CHECK(settings.loginDelaySeconds == 20);
    CHECK(settings.unlockTimeoutSeconds == 90);
    CHECK(settings.closePreference == opa::windows::ClosePreference::Ask);
    CHECK(!settings.window.valid);
    CHECK(settings.sidebarPresentation.form == opa::domain::SidebarForm::Expanded);
    CHECK(!settings.sidebarPresentation.expandedWidth.has_value());
}

void TestRoundTrip()
{
    opa::windows::AppSettings original;
    original.password = "  p=密码;#\\tab\t  ";
    original.loginUnlock = true;
    original.residentStartup = true;
    original.loginDelaySeconds = 41;
    original.unlockTimeoutSeconds = 120;
    original.closePreference = opa::windows::ClosePreference::Resident;
    original.window = {true, -120, 80, 1024, 768, 144};
    original.sidebarPresentation = {opa::domain::SidebarForm::Compact, 275};

    std::string text;
    std::wstring error;
    CHECK(opa::windows::SerializeSettings(original, text, error));

    opa::windows::AppSettings parsed;
    CHECK(opa::windows::ParseSettingsText(text, parsed, error));
    CHECK(parsed.password == original.password);
    CHECK(parsed.loginUnlock == original.loginUnlock);
    CHECK(parsed.residentStartup == original.residentStartup);
    CHECK(parsed.loginDelaySeconds == original.loginDelaySeconds);
    CHECK(parsed.unlockTimeoutSeconds == original.unlockTimeoutSeconds);
    CHECK(parsed.closePreference == original.closePreference);
    CHECK(parsed.window.valid);
    CHECK(parsed.window.x == original.window.x);
    CHECK(parsed.window.y == original.window.y);
    CHECK(parsed.window.width == original.window.width);
    CHECK(parsed.window.height == original.window.height);
    CHECK(parsed.window.dpi == original.window.dpi);
    CHECK(parsed.sidebarPresentation == original.sidebarPresentation);
}

void TestInvalidInput()
{
    opa::windows::AppSettings settings;
    std::wstring error;
    CHECK(!opa::windows::ParseSettingsText("[Startup]\nLoginUnlock=maybe\n", settings,
                                           error));
    CHECK(!error.empty());

    CHECK(!opa::windows::ParseSettingsText(
        "[Startup]\nDelaySeconds=20\nDelaySeconds=21\n", settings, error));
    CHECK(!opa::windows::ParseSettingsText("[Window]\nX=1\nY=2\nWidth=800\n", settings,
                                           error));
    CHECK(!opa::windows::ParseSettingsText("[Window]\nDpi=144\n", settings, error));
    CHECK(!opa::windows::ParseSettingsText("[Credential]\nPassword=\n"
                                           "[Startup]\nLoginUnlock=true\n",
                                           settings, error));
    CHECK(!opa::windows::ParseSettingsText("[Startup]\nTimeoutSeconds=9\n", settings,
                                           error));
}

void TestFileRoundTrip()
{
    wchar_t temporaryRoot[MAX_PATH] = {};
    const DWORD length =
        GetTempPathW(static_cast<DWORD>(std::size(temporaryRoot)), temporaryRoot);
    CHECK(length > 0 && length < std::size(temporaryRoot));
    if (length == 0 || length >= std::size(temporaryRoot))
    {
        return;
    }

    const std::filesystem::path directory =
        std::filesystem::path(temporaryRoot) /
        (L"opa-settings-test-" + std::to_wstring(GetCurrentProcessId()));
    std::error_code cleanupError;
    std::filesystem::remove_all(directory, cleanupError);
    CHECK(std::filesystem::create_directories(directory));

    opa::windows::AppSettings settings;
    settings.password = "local-test-password";
    settings.loginUnlock = true;
    const auto path = directory / L"settings.ini";
    std::wstring error;
    CHECK(opa::windows::SaveSettingsToPath(path, settings, error));

    const auto loaded = opa::windows::LoadSettingsFromPath(path);
    CHECK(loaded.status == opa::windows::SettingsLoadStatus::Loaded);
    CHECK(loaded.settings.password == settings.password);
    CHECK(loaded.settings.loginUnlock);

    std::filesystem::remove_all(directory, cleanupError);
    CHECK(!cleanupError);
}

void TestStartupCommand()
{
    const std::filesystem::path path =
        LR"(C:\Program Files\VaultAutoUnlock\VaultAutoUnlock.exe)";
    CHECK(opa::windows::StartupCommandForExecutable(path) ==
          LR"("C:\Program Files\VaultAutoUnlock\VaultAutoUnlock.exe" startup)");
}

void TestExplicitLegacyImport()
{
    wchar_t temporaryRoot[MAX_PATH] = {};
    const DWORD length =
        GetTempPathW(static_cast<DWORD>(std::size(temporaryRoot)), temporaryRoot);
    CHECK(length > 0 && length < std::size(temporaryRoot));
    if (length == 0 || length >= std::size(temporaryRoot))
    {
        return;
    }

    const std::filesystem::path directory =
        std::filesystem::path(temporaryRoot) /
        (L"vau-legacy-import-test-" + std::to_wstring(GetCurrentProcessId()));
    const auto sourceDirectory = directory / L"portable";
    const auto destinationDirectory = directory / L"installed";
    std::error_code cleanupError;
    std::filesystem::remove_all(directory, cleanupError);
    CHECK(std::filesystem::create_directories(sourceDirectory));
    CHECK(std::filesystem::create_directories(destinationDirectory));

    opa::windows::AppSettings legacy;
    legacy.password = "legacy-test-password";
    legacy.loginUnlock = true;
    legacy.residentStartup = true;
    legacy.window = {true, 40, 50, 900, 700, 120};
    const auto source = sourceDirectory / L"settings.ini";
    const auto destination = destinationDirectory / L"settings.ini";
    std::wstring error;
    CHECK(opa::windows::SaveSettingsToPath(source, legacy, error));
    CHECK(opa::windows::ImportLegacySettingsToPath(source, destination, error));
    CHECK(std::filesystem::is_regular_file(source));
    CHECK(!std::filesystem::exists(destinationDirectory / L"last-status.txt"));

    const auto imported = opa::windows::LoadSettingsFromPath(destination);
    CHECK(imported.status == opa::windows::SettingsLoadStatus::Loaded);
    CHECK(imported.settings.password == legacy.password);
    CHECK(!imported.settings.loginUnlock);
    CHECK(!imported.settings.residentStartup);
    CHECK(imported.settings.window == legacy.window);
    CHECK(!opa::windows::ImportLegacySettingsToPath(source, destination, error));

    std::filesystem::remove_all(directory, cleanupError);
    CHECK(!cleanupError);
}

void TestPlaintextRiskAcknowledgement()
{
    wchar_t temporaryRoot[MAX_PATH] = {};
    const DWORD length =
        GetTempPathW(static_cast<DWORD>(std::size(temporaryRoot)), temporaryRoot);
    CHECK(length > 0 && length < std::size(temporaryRoot));
    if (length == 0 || length >= std::size(temporaryRoot))
    {
        return;
    }

    const std::filesystem::path directory =
        std::filesystem::path(temporaryRoot) /
        (L"vau-risk-ack-test-" + std::to_wstring(GetCurrentProcessId()));
    std::error_code cleanupError;
    std::filesystem::remove_all(directory, cleanupError);
    CHECK(std::filesystem::create_directories(directory));
    const auto marker = directory / L"plaintext-risk-acknowledged";
    CHECK(!opa::windows::IsPlaintextRiskAcknowledgedAtPath(marker));
    std::wstring error;
    CHECK(opa::windows::RecordPlaintextRiskAcknowledgementAtPath(marker, error));
    CHECK(opa::windows::IsPlaintextRiskAcknowledgedAtPath(marker));
    {
        std::ifstream input(marker, std::ios::binary);
        const std::string contents{std::istreambuf_iterator<char>(input),
                                   std::istreambuf_iterator<char>()};
        CHECK(contents == "acknowledged-v1\r\n");
        CHECK(contents.find("password") == std::string::npos);
    }

    std::filesystem::remove(marker, cleanupError);
    CHECK(!cleanupError);
    CHECK(std::filesystem::create_directory(marker));
    CHECK(!opa::windows::RecordPlaintextRiskAcknowledgementAtPath(marker, error));
    CHECK(!opa::windows::IsPlaintextRiskAcknowledgedAtPath(marker));

    std::filesystem::remove_all(directory, cleanupError);
    CHECK(!cleanupError);
}

void TestFutureSettingsRemainByteExact()
{
    wchar_t temporaryRoot[MAX_PATH] = {};
    const DWORD length =
        GetTempPathW(static_cast<DWORD>(std::size(temporaryRoot)), temporaryRoot);
    CHECK(length > 0 && length < std::size(temporaryRoot));
    if (length == 0 || length >= std::size(temporaryRoot))
    {
        return;
    }

    const std::filesystem::path directory =
        std::filesystem::path(temporaryRoot) /
        (L"vau-future-settings-test-" + std::to_wstring(GetCurrentProcessId()));
    std::error_code cleanupError;
    std::filesystem::remove_all(directory, cleanupError);
    CHECK(std::filesystem::create_directories(directory));
    const auto path = directory / L"settings.ini";
    const std::string futureBytes =
        "[Metadata]\r\nFormatVersion=2\r\n"
        "FutureOpaqueField=keep-byte-exact\r\n\r\n"
        "[Credential]\r\nPassword=do-not-overwrite\r\n";
    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output.write(futureBytes.data(),
                     static_cast<std::streamsize>(futureBytes.size()));
    }

    opa::windows::AppSettings replacement;
    std::wstring error;
    CHECK(!opa::windows::SaveSettingsToPath(path, replacement, error));
    CHECK(!error.empty());
    {
        std::ifstream input(path, std::ios::binary);
        const std::string after{std::istreambuf_iterator<char>(input),
                                std::istreambuf_iterator<char>()};
        CHECK(after == futureBytes);
    }

    std::filesystem::remove_all(directory, cleanupError);
    CHECK(!cleanupError);
}

void TestLastResultStore()
{
    wchar_t temporaryRoot[MAX_PATH] = {};
    const DWORD length =
        GetTempPathW(static_cast<DWORD>(std::size(temporaryRoot)), temporaryRoot);
    CHECK(length > 0 && length < std::size(temporaryRoot));
    if (length == 0 || length >= std::size(temporaryRoot))
    {
        return;
    }

    const std::filesystem::path directory =
        std::filesystem::path(temporaryRoot) /
        (L"opa-last-result-test-" + std::to_wstring(GetCurrentProcessId()));
    std::error_code cleanupError;
    std::filesystem::remove_all(directory, cleanupError);
    CHECK(std::filesystem::create_directories(directory));

    const auto path = directory / L"last-status.txt";
    opa::windows::WindowsLastResultStore store(path);
    const auto missing = store.read();
    CHECK(missing.has_value());
    CHECK(missing->empty());

    CHECK(store.record("settings_saved").has_value());
    CHECK(store.read() == "settings_saved");
    {
        std::ifstream input(path, std::ios::binary);
        const std::string bytes{std::istreambuf_iterator<char>(input),
                                std::istreambuf_iterator<char>()};
        CHECK(bytes == "settings_saved\n");
    }

    CHECK(store.record("startup_repaired").has_value());
    CHECK(store.read() == "startup_repaired");
    CHECK(!store.record("invalid result").has_value());
    CHECK(store.read() == "startup_repaired");

    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output << "invalid result\n";
    }
    CHECK(!store.read().has_value());

    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output << "settings_saved\n\n";
    }
    CHECK(!store.read().has_value());

    std::filesystem::remove(path, cleanupError);
    CHECK(!cleanupError);
    CHECK(std::filesystem::create_directory(path));
    CHECK(!store.read().has_value());
    CHECK(!store.record("settings_saved").has_value());

    std::filesystem::remove_all(directory, cleanupError);
    CHECK(!cleanupError);
}

} // namespace

int main()
{
    TestDefaults();
    TestRoundTrip();
    TestInvalidInput();
    TestFileRoundTrip();
    TestStartupCommand();
    TestExplicitLegacyImport();
    TestPlaintextRiskAcknowledgement();
    TestFutureSettingsRemainByteExact();
    TestLastResultStore();

    if (failures != 0)
    {
        std::cerr << failures << " test(s) failed\n";
        return 1;
    }
    std::cout << "All settings tests passed\n";
    return 0;
}
