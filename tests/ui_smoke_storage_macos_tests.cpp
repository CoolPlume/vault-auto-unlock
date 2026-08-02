#include "domain/settings.h"
#include "platform/macos/last_result_store_macos.h"
#include "platform/macos/settings_macos.h"
#include "platform/macos/ui_smoke_mode_macos.h"

#include <unistd.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

namespace {

class TemporaryDirectory final {
public:
    explicit TemporaryDirectory(const std::string& prefix) {
        std::string pattern =
            (std::filesystem::temp_directory_path() /
             (prefix + "-XXXXXX"))
                .string();
        if (char* created = ::mkdtemp(pattern.data()); created != nullptr) {
            path_ = created;
        }
    }

    ~TemporaryDirectory() {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }

    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const noexcept {
        return path_;
    }

private:
    std::filesystem::path path_;
};

void WriteFile(
    const std::filesystem::path& path,
    const std::string& value) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output << value;
}

[[nodiscard]] std::string ReadFile(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::string(
        std::istreambuf_iterator<char>(input),
        std::istreambuf_iterator<char>());
}

bool Expect(const bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
    }
    return condition;
}

bool TestCachedStoresStayBoundToTheLatchedDirectory() {
    TemporaryDirectory smoke("opa-ui-smoke-storage");
    TemporaryDirectory redirected("opa-ui-smoke-redirect");
    if (smoke.path().empty() || redirected.path().empty()) {
        return Expect(false, "create private UI smoke directories");
    }

    const auto redirectedSettings = redirected.path() / "settings.ini";
    const auto redirectedStatus = redirected.path() / "last-status.txt";
    WriteFile(redirectedSettings, "redirected-settings-sentinel\n");
    WriteFile(redirectedStatus, "redirected_status\n");

    const std::string smokePath = smoke.path().string();
    if (::setenv("OPA_MACOS_UI_SMOKE_ROOT", smokePath.c_str(), 1) != 0) {
        return Expect(false, "set isolated UI smoke root");
    }

    opa::macos::MacSettingsStore settingsStore;
    opa::macos::MacLastResultStore lastResultStore;
    bool ok = Expect(
        opa::macos::IsMacUiSmokeTestMode(),
        "activate the Debug-only UI smoke process configuration");

    opa::domain::AppSettings settings;
    settings.password = "isolated-test-password";
    ok = Expect(
             settingsStore.save(settings).has_value(),
             "write settings through the latched directory descriptor") &&
        ok;
    ok = Expect(
             lastResultStore.record("settings_saved").has_value(),
             "write Last Result through the latched directory descriptor") &&
        ok;

    const std::filesystem::path moved = smoke.path().string() + ".original";
    std::error_code error;
    std::filesystem::rename(smoke.path(), moved, error);
    const bool movedRoot = !error;
    ok = Expect(movedRoot, "move the latched UI smoke root") && ok;

    bool linkedRedirect = false;
    if (movedRoot) {
        error.clear();
        std::filesystem::create_directory_symlink(
            redirected.path(), smoke.path(), error);
        linkedRedirect = !error;
        ok = Expect(
                 linkedRedirect,
                 "replace cached UI smoke path with a directory symlink") &&
            ok;
    }

    if (linkedRedirect) {
        ok = Expect(
                 !settingsStore.load().has_value(),
                 "cached Settings Store rejects a replaced root") &&
            ok;
        ok = Expect(
                 !settingsStore.save(settings).has_value(),
                 "cached Settings Store cannot write through replacement") &&
            ok;
        ok = Expect(
                 !lastResultStore.read().has_value(),
                 "cached Last Result Store rejects a replaced root") &&
            ok;
        ok = Expect(
                 !lastResultStore.record("unlock_success").has_value(),
                 "cached Last Result Store cannot write through replacement") &&
            ok;
        ok = Expect(
                 !opa::macos::EnsureApplicationSupportDirectory(),
                 "storage preparation rejects a replaced root") &&
            ok;
        ok = Expect(
                 ReadFile(redirectedSettings) ==
                     "redirected-settings-sentinel\n",
                 "replacement target settings remain untouched") &&
            ok;
        ok = Expect(
                 ReadFile(redirectedStatus) == "redirected_status\n",
                 "replacement target Last Result remains untouched") &&
            ok;
    }

    if (linkedRedirect) {
        error.clear();
        std::filesystem::remove(smoke.path(), error);
        ok = Expect(!error, "remove UI smoke replacement symlink") && ok;
    }
    if (movedRoot) {
        error.clear();
        std::filesystem::rename(moved, smoke.path(), error);
        ok = Expect(!error, "restore latched UI smoke directory") && ok;
    }
    ::unsetenv("OPA_MACOS_UI_SMOKE_ROOT");
    return ok;
}

}  // namespace

int main() {
    if (!TestCachedStoresStayBoundToTheLatchedDirectory()) {
        return 1;
    }
    std::cout << "macOS isolated UI smoke storage tests passed\n";
    return 0;
}
