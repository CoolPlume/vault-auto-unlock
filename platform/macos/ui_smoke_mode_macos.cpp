#include "platform/macos/ui_smoke_mode_macos.h"

#include <cstdlib>
#include <fcntl.h>
#include <pwd.h>
#include <string>
#include <system_error>

#include <sys/stat.h>
#include <unistd.h>

namespace opa::macos {
namespace {

[[nodiscard]] std::optional<std::filesystem::path>
DarwinUserTemporaryDirectory() noexcept {
    try {
        const std::size_t length = ::confstr(
            _CS_DARWIN_USER_TEMP_DIR, nullptr, 0);
        if (length <= 1) {
            return std::nullopt;
        }
        std::string value(length, '\0');
        if (::confstr(
                _CS_DARWIN_USER_TEMP_DIR, value.data(), value.size()) == 0) {
            return std::nullopt;
        }
        std::error_code error;
        auto directory = std::filesystem::weakly_canonical(
            std::filesystem::path(value.c_str()), error);
        if (error || directory.empty()) {
            return std::nullopt;
        }
        return directory;
    } catch (...) {
        return std::nullopt;
    }
}

[[nodiscard]] bool IsSameOrDescendant(
    const std::filesystem::path& root,
    const std::filesystem::path& candidate) noexcept {
    auto rootPart = root.begin();
    auto candidatePart = candidate.begin();
    for (; rootPart != root.end(); ++rootPart, ++candidatePart) {
        if (candidatePart == candidate.end() || *rootPart != *candidatePart) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] std::optional<std::filesystem::path>
CanonicalHomeDirectory() noexcept {
    try {
        const passwd* record = ::getpwuid(::getuid());
        if (record == nullptr || record->pw_dir == nullptr ||
            record->pw_dir[0] == '\0') {
            return std::nullopt;
        }
        std::error_code error;
        auto home = std::filesystem::weakly_canonical(
            std::filesystem::path(record->pw_dir), error);
        if (error || home.empty()) {
            return std::nullopt;
        }
        return home;
    } catch (...) {
        return std::nullopt;
    }
}

[[nodiscard]] bool IsPrivateOwnedDirectory(
    const std::filesystem::path& path,
    struct stat& status) noexcept {
    return ::lstat(path.c_str(), &status) == 0 &&
        S_ISDIR(status.st_mode) && status.st_uid == ::getuid() &&
        (status.st_mode & (S_IRWXG | S_IRWXO)) == 0;
}

}  // namespace

MacUiSmokeTestConfiguration EvaluateMacUiSmokeTestRoot(
    const char* value) noexcept {
    if (value == nullptr) {
        return {};
    }
    if (value[0] == '\0') {
        return {MacUiSmokeTestState::Invalid, {}};
    }

    try {
        const std::filesystem::path requested(value);
        if (!requested.is_absolute()) {
            return {MacUiSmokeTestState::Invalid, {}};
        }
        const auto temporary = DarwinUserTemporaryDirectory();
        const auto home = CanonicalHomeDirectory();
        if (!temporary || !home) {
            return {MacUiSmokeTestState::Invalid, {}};
        }

        std::error_code error;
        const std::filesystem::path candidate =
            std::filesystem::weakly_canonical(
                requested, error);
        if (error || candidate.empty() || candidate == *temporary ||
            !IsSameOrDescendant(*temporary, candidate) ||
            IsSameOrDescendant(*home, candidate)) {
            return {MacUiSmokeTestState::Invalid, {}};
        }

        struct stat status {};
        if (!IsPrivateOwnedDirectory(candidate, status)) {
            return {MacUiSmokeTestState::Invalid, {}};
        }
        return {
            MacUiSmokeTestState::Active,
            candidate,
            status.st_dev,
            status.st_ino};
    } catch (...) {
        return {MacUiSmokeTestState::Invalid, {}};
    }
}

const MacUiSmokeTestConfiguration&
MacUiSmokeTestConfigurationForProcess() noexcept {
#if defined(OPA_ENABLE_UI_SMOKE_TEST_MODE)
    static const MacUiSmokeTestConfiguration configuration =
        EvaluateMacUiSmokeTestRoot(
            std::getenv("OPA_MACOS_UI_SMOKE_ROOT"));
#else
    static const MacUiSmokeTestConfiguration configuration;
#endif
    return configuration;
}

bool IsMacUiSmokeTestRootStillValid(
    const MacUiSmokeTestConfiguration& configuration) noexcept {
    if (configuration.state != MacUiSmokeTestState::Active ||
        configuration.root.empty()) {
        return false;
    }
    struct stat status {};
    return IsPrivateOwnedDirectory(configuration.root, status) &&
        status.st_dev == configuration.device &&
        status.st_ino == configuration.inode;
}

int OpenMacUiSmokeTestRootDirectory(
    const MacUiSmokeTestConfiguration& configuration) noexcept {
    if (configuration.state != MacUiSmokeTestState::Active ||
        configuration.root.empty()) {
        return -1;
    }
    const int descriptor = ::open(
        configuration.root.c_str(),
        O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (descriptor < 0) {
        return -1;
    }
    struct stat status {};
    if (::fstat(descriptor, &status) != 0 ||
        !S_ISDIR(status.st_mode) || status.st_uid != ::getuid() ||
        (status.st_mode & (S_IRWXG | S_IRWXO)) != 0 ||
        status.st_dev != configuration.device ||
        status.st_ino != configuration.inode) {
        static_cast<void>(::close(descriptor));
        return -1;
    }
    return descriptor;
}

int OpenMacUiSmokeTestRootDirectory() noexcept {
    return OpenMacUiSmokeTestRootDirectory(
        MacUiSmokeTestConfigurationForProcess());
}

std::optional<std::filesystem::path> MacUiSmokeTestRoot() noexcept {
    const auto& configuration = MacUiSmokeTestConfigurationForProcess();
    const int descriptor = OpenMacUiSmokeTestRootDirectory(configuration);
    if (descriptor < 0) {
        return std::nullopt;
    }
    static_cast<void>(::close(descriptor));
    return configuration.root;
}

bool IsMacUiSmokeTestMode() noexcept {
    return MacUiSmokeTestConfigurationForProcess().requested();
}

bool HasInvalidMacUiSmokeTestConfiguration() noexcept {
    return MacUiSmokeTestConfigurationForProcess().state ==
        MacUiSmokeTestState::Invalid;
}

}  // namespace opa::macos
