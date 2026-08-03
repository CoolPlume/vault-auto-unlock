#include "platform/macos/settings_macos.h"

#include "application/settings/settings_codec.h"
#include "platform/macos/ui_smoke_mode_macos.h"

#include <fcntl.h>
#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace opa::macos {
namespace {

constexpr char kApplicationDirectoryName[] =
    "VaultAutoUnlock";
constexpr char kLegacyApplicationDirectoryName[] =
    "OnePasswordAutoUnlock";
constexpr char kSettingsFileName[] = "settings.ini";
constexpr char kStatusFileName[] = "last-status.txt";
constexpr char kAccessibilityAuthorizationHistoryFileName[] =
    "accessibility-authorization-history";
constexpr char kSettingsMigrationMarkerFileName[] =
    "settings-migration-completed";
constexpr char kPlaintextRiskAcknowledgementFileName[] =
    "plaintext-risk-acknowledged";

[[nodiscard]] application::Error StorageError(
    std::string diagnostic,
    const int nativeCode = 0) {
    return application::Error{
        application::ErrorCode::SettingsIo,
        std::move(diagnostic),
        nativeCode};
}

class OwnedDescriptor final {
public:
    explicit OwnedDescriptor(const int value) noexcept : value_(value) {}
    ~OwnedDescriptor() {
        if (value_ >= 0) {
            static_cast<void>(::close(value_));
        }
    }

    OwnedDescriptor(const OwnedDescriptor&) = delete;
    OwnedDescriptor& operator=(const OwnedDescriptor&) = delete;

    [[nodiscard]] int get() const noexcept { return value_; }

private:
    int value_ = -1;
};

[[nodiscard]] std::filesystem::path HomeDirectory() {
    const long suggested = ::sysconf(_SC_GETPW_R_SIZE_MAX);
    const std::size_t bufferSize =
        suggested > 0
            ? static_cast<std::size_t>(suggested)
            : static_cast<std::size_t>(16 * 1024);
    std::vector<char> buffer(bufferSize);
    passwd entry{};
    passwd* found = nullptr;
    if (::getpwuid_r(
            ::getuid(),
            &entry,
            buffer.data(),
            buffer.size(),
            &found) == 0 &&
        found != nullptr &&
        found->pw_dir != nullptr &&
        found->pw_dir[0] != '\0') {
        return std::filesystem::path(found->pw_dir);
    }
    return {};
}

[[nodiscard]] std::expected<
    std::optional<std::string>,
    application::Error>
ReadRegularFile(
    const std::filesystem::path& path,
    const std::uintmax_t maximumBytes) {
    std::error_code error;
    const auto status = std::filesystem::symlink_status(path, error);
    if (error == std::errc::no_such_file_or_directory ||
        (!error &&
         status.type() == std::filesystem::file_type::not_found)) {
        return std::optional<std::string>{};
    }
    if (error) {
        return std::unexpected(StorageError(
            "symlink_status", error.value()));
    }
    if (!std::filesystem::is_regular_file(status) ||
        std::filesystem::is_symlink(status)) {
        return std::unexpected(application::Error{
            application::ErrorCode::InvalidSettings,
            "settings_not_regular"});
    }

    const std::uintmax_t size =
        std::filesystem::file_size(path, error);
    if (error || size > maximumBytes) {
        return std::unexpected(application::Error{
            application::ErrorCode::InvalidSettings,
            "settings_size",
            error.value()});
    }

    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return std::unexpected(StorageError("open_settings"));
    }
    std::string text(
        (std::istreambuf_iterator<char>(input)),
        std::istreambuf_iterator<char>());
    if (!input.good() && !input.eof()) {
        return std::unexpected(StorageError("read_settings"));
    }
    return std::optional<std::string>(std::move(text));
}

[[nodiscard]] std::expected<
    std::optional<std::string>,
    application::Error>
ReadRegularFileAt(
    const int directoryDescriptor,
    const char* name,
    const std::uintmax_t maximumBytes) {
    OwnedDescriptor descriptor(::openat(
        directoryDescriptor,
        name,
        O_RDONLY | O_CLOEXEC | O_NOFOLLOW));
    if (descriptor.get() < 0 && errno == ENOENT) {
        return std::optional<std::string>{};
    }
    if (descriptor.get() < 0) {
        return std::unexpected(StorageError("open_settings", errno));
    }

    struct stat status {};
    if (::fstat(descriptor.get(), &status) != 0) {
        return std::unexpected(StorageError("settings_status", errno));
    }
    if (!S_ISREG(status.st_mode)) {
        return std::unexpected(application::Error{
            application::ErrorCode::InvalidSettings,
            "settings_not_regular"});
    }
    if (status.st_size < 0 ||
        static_cast<std::uintmax_t>(status.st_size) > maximumBytes) {
        return std::unexpected(application::Error{
            application::ErrorCode::InvalidSettings,
            "settings_size"});
    }

    std::string text;
    text.reserve(static_cast<std::size_t>(status.st_size));
    char buffer[4096];
    for (;;) {
        const ssize_t count = ::read(
            descriptor.get(), buffer, sizeof(buffer));
        if (count > 0) {
            const auto bytes = static_cast<std::size_t>(count);
            if (text.size() + bytes > maximumBytes) {
                return std::unexpected(application::Error{
                    application::ErrorCode::InvalidSettings,
                    "settings_size"});
            }
            text.append(buffer, bytes);
            continue;
        }
        if (count == 0) {
            break;
        }
        if (errno == EINTR) {
            continue;
        }
        return std::unexpected(StorageError("read_settings", errno));
    }
    return std::optional<std::string>(std::move(text));
}

[[nodiscard]] std::expected<void, application::Error>
WriteSettingsFileAt(
    const int directoryDescriptor,
    const std::string_view serialized) {
    struct stat destinationStatus {};
    if (::fstatat(
            directoryDescriptor,
            kSettingsFileName,
            &destinationStatus,
            AT_SYMLINK_NOFOLLOW) == 0) {
        if (!S_ISREG(destinationStatus.st_mode)) {
            return std::unexpected(application::Error{
                application::ErrorCode::InvalidSettings,
                "settings_not_regular"});
        }
    } else if (errno != ENOENT) {
        return std::unexpected(StorageError("settings_status", errno));
    }

    static std::atomic<std::uint64_t> temporarySequence{0};
    std::string temporary;
    int descriptor = -1;
    int createError = EEXIST;
    for (int attempt = 0; attempt < 32; ++attempt) {
        const std::uint64_t sequence =
            temporarySequence.fetch_add(1, std::memory_order_relaxed);
        temporary = ".opa-settings-" + std::to_string(::getpid()) + "-" +
            std::to_string(sequence) + ".tmp";
        descriptor = ::openat(
            directoryDescriptor,
            temporary.c_str(),
            O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW,
            S_IRUSR | S_IWUSR);
        if (descriptor >= 0) {
            break;
        }
        createError = errno;
        if (createError != EEXIST) {
            break;
        }
    }
    if (descriptor < 0) {
        return std::unexpected(StorageError("create_temporary", createError));
    }

    const auto cleanup = [&] {
        if (descriptor >= 0) {
            static_cast<void>(::close(descriptor));
            descriptor = -1;
        }
        static_cast<void>(::unlinkat(
            directoryDescriptor, temporary.c_str(), 0));
    };
    std::size_t offset = 0;
    while (offset < serialized.size()) {
        const ssize_t written = ::write(
            descriptor,
            serialized.data() + offset,
            serialized.size() - offset);
        if (written > 0) {
            offset += static_cast<std::size_t>(written);
            continue;
        }
        if (written < 0 && errno == EINTR) {
            continue;
        }
        const int code = errno;
        cleanup();
        return std::unexpected(StorageError("write_temporary", code));
    }
    if (::fsync(descriptor) != 0) {
        const int code = errno;
        cleanup();
        return std::unexpected(StorageError("sync_temporary", code));
    }
    if (::close(descriptor) != 0) {
        const int code = errno;
        descriptor = -1;
        static_cast<void>(::unlinkat(
            directoryDescriptor, temporary.c_str(), 0));
        return std::unexpected(StorageError("close_temporary", code));
    }
    descriptor = -1;
    if (::renameat(
            directoryDescriptor,
            temporary.c_str(),
            directoryDescriptor,
            kSettingsFileName) != 0) {
        const int code = errno;
        static_cast<void>(::unlinkat(
            directoryDescriptor, temporary.c_str(), 0));
        return std::unexpected(StorageError("replace_settings", code));
    }
    return {};
}

[[nodiscard]] bool EnsureDirectory(
    const std::filesystem::path& directory) {
    if (directory.empty()) {
        return false;
    }

    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error ||
        !std::filesystem::is_directory(directory, error) ||
        error) {
        return false;
    }
    std::filesystem::permissions(
        directory,
        std::filesystem::perms::owner_all,
        std::filesystem::perm_options::replace,
        error);
    return !error;
}

[[nodiscard]] std::expected<bool, application::Error> PrivateMarkerExists(
    const std::filesystem::path& path,
    const std::string_view diagnosticPrefix) {
    if (path.empty()) {
        return std::unexpected(StorageError(
            std::string(diagnosticPrefix) + "_path"));
    }
    std::error_code error;
    const auto status = std::filesystem::symlink_status(path, error);
    if (error == std::errc::no_such_file_or_directory ||
        (!error && status.type() == std::filesystem::file_type::not_found)) {
        return false;
    }
    if (error) {
        return std::unexpected(StorageError(
            std::string(diagnosticPrefix) + "_status", error.value()));
    }
    if (!std::filesystem::is_regular_file(status) ||
        std::filesystem::is_symlink(status)) {
        return std::unexpected(application::Error{
            application::ErrorCode::InvalidSettings,
            std::string(diagnosticPrefix) + "_not_regular"});
    }
    return true;
}

[[nodiscard]] std::expected<void, application::Error> WritePrivateMarker(
    const std::filesystem::path& path,
    const std::string_view diagnosticPrefix) {
    auto existing = PrivateMarkerExists(path, diagnosticPrefix);
    if (!existing) {
        return std::unexpected(std::move(existing.error()));
    }
    if (*existing) {
        return {};
    }
    if (!EnsureDirectory(path.parent_path())) {
        return std::unexpected(StorageError(
            std::string(diagnosticPrefix) + "_directory"));
    }

    OwnedDescriptor descriptor(::open(
        path.c_str(),
        O_CREAT | O_EXCL | O_WRONLY | O_NOFOLLOW | O_CLOEXEC,
        S_IRUSR | S_IWUSR));
    if (descriptor.get() < 0) {
        const int code = errno;
        if (code == EEXIST) {
            auto raced = PrivateMarkerExists(path, diagnosticPrefix);
            if (raced && *raced) {
                return {};
            }
            if (!raced) {
                return std::unexpected(std::move(raced.error()));
            }
        }
        return std::unexpected(StorageError(
            std::string(diagnosticPrefix) + "_create", code));
    }
    if (::fsync(descriptor.get()) != 0) {
        return std::unexpected(StorageError(
            std::string(diagnosticPrefix) + "_file_sync", errno));
    }

    OwnedDescriptor parent(::open(
        path.parent_path().c_str(),
        O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    if (parent.get() < 0) {
        return std::unexpected(StorageError(
            std::string(diagnosticPrefix) + "_parent_open", errno));
    }
    if (::fsync(parent.get()) != 0) {
        return std::unexpected(StorageError(
            std::string(diagnosticPrefix) + "_parent_sync", errno));
    }
    return {};
}

[[nodiscard]] application::Error ParseError(
    const domain::SettingsError& error,
    std::string source) {
    return application::Error{
        application::ErrorCode::InvalidSettings,
        std::move(source) + "_settings_error_" +
            std::to_string(static_cast<int>(error.code)),
        static_cast<int>(error.line)};
}

void WipeString(std::string& value) noexcept {
    volatile char* bytes = value.empty() ? nullptr : value.data();
    for (std::size_t index = 0; index < value.size(); ++index) {
        bytes[index] = '\0';
    }
    value.clear();
}

void SanitizeLegacySettingsForAutomaticMigration(
    domain::AppSettings& settings) noexcept {
    WipeString(settings.password);
    settings.plaintextRiskAcknowledged = false;
    settings.loginUnlock = false;
    settings.residentStartup = false;
}

[[nodiscard]] std::expected<application::StoredSettings, application::Error>
WithPlaintextRiskAcknowledgement(
    domain::AppSettings settings,
    const bool exists,
    const std::filesystem::path& acknowledgementPath) {
    auto acknowledged = PrivateMarkerExists(
        acknowledgementPath,
        "plaintext_risk_acknowledgement");
    if (!acknowledged) {
        return std::unexpected(std::move(acknowledged.error()));
    }
    settings.plaintextRiskAcknowledged = *acknowledged;
    return application::StoredSettings{std::move(settings), exists};
}

[[nodiscard]] std::expected<void, application::Error>
RejectUnsupportedExistingSettingsFormat(
    const std::optional<std::string>& document) {
    if (!document) {
        return {};
    }
    const auto version = application::SettingsFormatVersion(*document);
    if (version &&
        *version > application::kCurrentSettingsFormatVersion) {
        return std::unexpected(application::Error{
            application::ErrorCode::InvalidSettings,
            "settings_format_newer",
            *version});
    }
    return {};
}

int SyncDescriptor(const int descriptor) {
    return ::fsync(descriptor);
}

}  // namespace

std::filesystem::path ApplicationSupportDirectory() {
    if (IsMacUiSmokeTestMode()) {
        return MacUiSmokeTestRoot().value_or(std::filesystem::path{});
    }
    const auto home = HomeDirectory();
    if (home.empty()) {
        return {};
    }
    return home / "Library" / "Application Support" /
        kApplicationDirectoryName;
}

std::filesystem::path SettingsPath() {
    const auto directory = ApplicationSupportDirectory();
    return directory.empty()
        ? std::filesystem::path{}
        : directory / kSettingsFileName;
}

std::filesystem::path StatusPath() {
    const auto directory = ApplicationSupportDirectory();
    return directory.empty()
        ? std::filesystem::path{}
        : directory / kStatusFileName;
}

std::filesystem::path AccessibilityAuthorizationHistoryPath() {
    const auto directory = ApplicationSupportDirectory();
    return directory.empty()
        ? std::filesystem::path{}
        : directory / kAccessibilityAuthorizationHistoryFileName;
}

std::filesystem::path LegacyApplicationSupportDirectory() {
    if (IsMacUiSmokeTestMode()) {
        return {};
    }
    const auto home = HomeDirectory();
    if (home.empty()) {
        return {};
    }
    return home / "Library" / "Application Support" /
        kLegacyApplicationDirectoryName;
}

std::filesystem::path LegacySettingsPath() {
    const auto directory = LegacyApplicationSupportDirectory();
    return directory.empty()
        ? std::filesystem::path{}
        : directory / kSettingsFileName;
}

std::filesystem::path SettingsMigrationMarkerPath() {
    const auto directory = ApplicationSupportDirectory();
    return directory.empty()
        ? std::filesystem::path{}
        : directory / kSettingsMigrationMarkerFileName;
}

std::filesystem::path PlaintextRiskAcknowledgementPath() {
    const auto directory = ApplicationSupportDirectory();
    return directory.empty()
        ? std::filesystem::path{}
        : directory / kPlaintextRiskAcknowledgementFileName;
}

bool EnsureApplicationSupportDirectory() {
    if (IsMacUiSmokeTestMode()) {
        const int descriptor = OpenMacUiSmokeTestRootDirectory();
        if (descriptor < 0) {
            return false;
        }
        return ::close(descriptor) == 0;
    }
    return EnsureDirectory(ApplicationSupportDirectory());
}

MacSettingsLocations DefaultSettingsLocations() {
    return MacSettingsLocations{
        ApplicationSupportDirectory(),
        SettingsPath(),
        StatusPath(),
        LegacySettingsPath(),
        SettingsMigrationMarkerPath(),
        PlaintextRiskAcknowledgementPath()};
}

std::expected<bool, application::Error> PlaintextRiskAcknowledged(
    const std::filesystem::path& path) {
    return PrivateMarkerExists(path, "plaintext_risk_acknowledgement");
}

std::expected<void, application::Error> RecordPlaintextRiskAcknowledgement(
    const std::filesystem::path& path) {
    return WritePrivateMarker(path, "plaintext_risk_acknowledgement");
}

std::expected<MacKnownDataRemovalResult, application::Error>
RemoveKnownApplicationData(
    const std::filesystem::path& supportDirectory,
    const bool retainData) {
    MacKnownDataRemovalResult result;
    if (supportDirectory.empty()) {
        return std::unexpected(StorageError("application_support_path"));
    }

    std::error_code error;
    const auto directoryStatus =
        std::filesystem::symlink_status(supportDirectory, error);
    if (error == std::errc::no_such_file_or_directory ||
        (!error &&
         directoryStatus.type() == std::filesystem::file_type::not_found)) {
        return result;
    }
    if (error || !std::filesystem::is_directory(directoryStatus) ||
        std::filesystem::is_symlink(directoryStatus)) {
        return std::unexpected(application::Error{
            application::ErrorCode::InvalidSettings,
            "application_support_not_directory",
            error.value()});
    }

    constexpr std::array<std::string_view, 5> knownNames{
        kSettingsFileName,
        kStatusFileName,
        kAccessibilityAuthorizationHistoryFileName,
        kSettingsMigrationMarkerFileName,
        kPlaintextRiskAcknowledgementFileName};
    for (std::filesystem::directory_iterator iterator(
             supportDirectory,
             std::filesystem::directory_options::skip_permission_denied,
             error),
         end;
         iterator != end;
         iterator.increment(error)) {
        if (error) {
            return std::unexpected(StorageError(
                "application_support_iterate", error.value()));
        }
        const std::string name = iterator->path().filename().string();
        const bool known = std::ranges::find(knownNames, name) != knownNames.end();
        std::error_code statusError;
        const auto status = iterator->symlink_status(statusError);
        const bool safeKnownFile = known && !statusError &&
            std::filesystem::is_regular_file(status) &&
            !std::filesystem::is_symlink(status);
        if (!safeKnownFile) {
            ++result.unknownEntries;
            continue;
        }
        if (retainData) {
            ++result.retainedKnownFiles;
            continue;
        }
        if (!std::filesystem::remove(iterator->path(), error) || error) {
            return std::unexpected(StorageError(
                "remove_known_application_data", error.value()));
        }
        ++result.removedKnownFiles;
    }
    if (error) {
        return std::unexpected(StorageError(
            "application_support_iterate", error.value()));
    }

    if (!retainData && result.unknownEntries == 0) {
        result.supportDirectoryRemoved =
            std::filesystem::remove(supportDirectory, error);
        if (error) {
            return std::unexpected(StorageError(
                "remove_application_support_directory", error.value()));
        }
    }
    return result;
}

MacAccessibilityAuthorizationHistoryStore::
    MacAccessibilityAuthorizationHistoryStore()
    : MacAccessibilityAuthorizationHistoryStore(
          AccessibilityAuthorizationHistoryPath()) {}

MacAccessibilityAuthorizationHistoryStore::
    MacAccessibilityAuthorizationHistoryStore(
        std::filesystem::path path)
    : MacAccessibilityAuthorizationHistoryStore(
          std::move(path), SyncDescriptor, SyncDescriptor) {}

MacAccessibilityAuthorizationHistoryStore::
    MacAccessibilityAuthorizationHistoryStore(
        std::filesystem::path path,
        const SyncFunction fileSync,
        const SyncFunction parentSync)
    : path_(std::move(path)),
      fileSync_(fileSync != nullptr ? fileSync : SyncDescriptor),
      parentSync_(parentSync != nullptr ? parentSync : SyncDescriptor) {}

std::expected<bool, AccessibilityAuthorizationHistoryError>
MacAccessibilityAuthorizationHistoryStore::observed() const {
    if (IsMacUiSmokeTestMode()) {
        const int descriptor = OpenMacUiSmokeTestRootDirectory();
        if (descriptor < 0) {
            return std::unexpected(
                AccessibilityAuthorizationHistoryError{
                    "ui_smoke_root_changed"});
        }
        static_cast<void>(::close(descriptor));
        return false;
    }
    if (path_.empty()) {
        return std::unexpected(
            AccessibilityAuthorizationHistoryError{
                "accessibility_history_path"});
    }
    std::error_code error;
    const auto status = std::filesystem::symlink_status(path_, error);
    if (error == std::errc::no_such_file_or_directory ||
        (!error &&
         status.type() == std::filesystem::file_type::not_found)) {
        return false;
    }
    if (error) {
        return std::unexpected(
            AccessibilityAuthorizationHistoryError{
                "accessibility_history_status",
                error.value()});
    }
    if (!std::filesystem::is_regular_file(status) ||
        std::filesystem::is_symlink(status)) {
        return std::unexpected(
            AccessibilityAuthorizationHistoryError{
                "accessibility_history_not_regular"});
    }
    return true;
}

std::expected<void, AccessibilityAuthorizationHistoryError>
MacAccessibilityAuthorizationHistoryStore::recordObserved() {
    if (IsMacUiSmokeTestMode()) {
        return std::unexpected(
            AccessibilityAuthorizationHistoryError{
                "ui_smoke_isolated"});
    }
    if (path_.empty() || path_.parent_path().empty()) {
        return std::unexpected(
            AccessibilityAuthorizationHistoryError{
                "accessibility_history_path"});
    }

    auto existing = observed();
    if (existing && *existing) {
        return {};
    }
    if (!existing) {
        if (existing.error().nativeCode == ENOTDIR) {
            return std::unexpected(
                AccessibilityAuthorizationHistoryError{
                    "accessibility_history_directory"});
        }
        return std::unexpected(std::move(existing.error()));
    }
    if (!EnsureDirectory(path_.parent_path())) {
        return std::unexpected(
            AccessibilityAuthorizationHistoryError{
                "accessibility_history_directory"});
    }

    int descriptor = ::open(
        path_.c_str(),
        O_CREAT | O_EXCL | O_WRONLY | O_NOFOLLOW | O_CLOEXEC,
        S_IRUSR | S_IWUSR);
    if (descriptor < 0) {
        const int code = errno;
        if (code != EEXIST) {
            return std::unexpected(
                AccessibilityAuthorizationHistoryError{
                    "accessibility_history_create", code});
        }
        auto raced = observed();
        if (raced && *raced) {
            return {};
        }
        if (!raced) {
            return std::unexpected(std::move(raced.error()));
        }
        return std::unexpected(
            AccessibilityAuthorizationHistoryError{
                "accessibility_history_create", code});
    }

    if (fileSync_(descriptor) != 0) {
        const int code = errno;
        static_cast<void>(::close(descriptor));
        return std::unexpected(
            AccessibilityAuthorizationHistoryError{
                "accessibility_history_file_sync", code});
    }
    if (::close(descriptor) != 0) {
        return std::unexpected(
            AccessibilityAuthorizationHistoryError{
                "accessibility_history_file_close", errno});
    }

    const int parentDescriptor = ::open(
        path_.parent_path().c_str(),
        O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (parentDescriptor < 0) {
        return std::unexpected(
            AccessibilityAuthorizationHistoryError{
                "accessibility_history_parent_open", errno});
    }
    if (parentSync_(parentDescriptor) != 0) {
        const int code = errno;
        static_cast<void>(::close(parentDescriptor));
        return std::unexpected(
            AccessibilityAuthorizationHistoryError{
                "accessibility_history_parent_sync", code});
    }
    if (::close(parentDescriptor) != 0) {
        return std::unexpected(
            AccessibilityAuthorizationHistoryError{
                "accessibility_history_parent_close", errno});
    }
    return {};
}

MacSettingsStore::MacSettingsStore()
    : MacSettingsStore(DefaultSettingsLocations()) {}

MacSettingsStore::MacSettingsStore(MacSettingsLocations locations)
    : locations_(std::move(locations)) {}

std::expected<opa::application::StoredSettings, application::Error>
MacSettingsStore::load() {
    if (IsMacUiSmokeTestMode()) {
        OwnedDescriptor root(OpenMacUiSmokeTestRootDirectory());
        if (root.get() < 0) {
            return std::unexpected(application::Error{
                application::ErrorCode::StorageUnavailable,
                "ui_smoke_root_changed"});
        }
        auto document = ReadRegularFileAt(
            root.get(), kSettingsFileName, application::kMaximumSettingsBytes);
        if (!document) {
            return std::unexpected(std::move(document.error()));
        }
        if (!document->has_value()) {
            return WithPlaintextRiskAcknowledgement(
                domain::AppSettings{},
                false,
                locations_.plaintextRiskAcknowledgementFile);
        }
        auto parsed = application::ParseSettings(**document);
        if (!parsed) {
            return std::unexpected(ParseError(parsed.error(), "settings"));
        }
        return WithPlaintextRiskAcknowledgement(
            std::move(*parsed),
            true,
            locations_.plaintextRiskAcknowledgementFile);
    }
    if (!EnsureDirectory(locations_.supportDirectory)) {
        return std::unexpected(application::Error{
            application::ErrorCode::StorageUnavailable,
            "application_support"});
    }

    auto document = ReadRegularFile(
        locations_.settingsFile, application::kMaximumSettingsBytes);
    if (!document) {
        return std::unexpected(std::move(document.error()));
    }
    if (document->has_value()) {
        auto parsed = application::ParseSettings(**document);
        if (!parsed) {
            return std::unexpected(
                ParseError(parsed.error(), "settings"));
        }
        return WithPlaintextRiskAcknowledgement(
            std::move(*parsed),
            true,
            locations_.plaintextRiskAcknowledgementFile);
    }

    auto migrationCompleted = PrivateMarkerExists(
        locations_.migrationMarkerFile,
        "settings_migration_marker");
    if (!migrationCompleted) {
        return std::unexpected(std::move(migrationCompleted.error()));
    }
    if (*migrationCompleted || locations_.legacySettingsFile.empty()) {
        return WithPlaintextRiskAcknowledgement(
            domain::AppSettings{},
            false,
            locations_.plaintextRiskAcknowledgementFile);
    }
    auto legacy = ReadRegularFile(
        locations_.legacySettingsFile,
        application::kMaximumSettingsBytes);
    if (!legacy) {
        return std::unexpected(std::move(legacy.error()));
    }
    if (!legacy->has_value()) {
        return WithPlaintextRiskAcknowledgement(
            domain::AppSettings{},
            false,
            locations_.plaintextRiskAcknowledgementFile);
    }

    auto imported = application::ParseSettings(**legacy);
    if (!imported) {
        return std::unexpected(ParseError(imported.error(), "legacy"));
    }
    // Automatic product-identity migration cannot establish awareness of the
    // plaintext-password risk. Preserve non-sensitive preferences, but require
    // the user to explicitly save a password and enable Login Unlock again.
    SanitizeLegacySettingsForAutomaticMigration(*imported);
    if (auto saved = save(*imported); !saved) {
        return std::unexpected(std::move(saved.error()));
    }
    if (auto marked = WritePrivateMarker(
            locations_.migrationMarkerFile,
            "settings_migration_marker");
        !marked) {
        return std::unexpected(std::move(marked.error()));
    }
    return WithPlaintextRiskAcknowledgement(
        std::move(*imported),
        true,
        locations_.plaintextRiskAcknowledgementFile);
}

std::expected<void, application::Error> MacSettingsStore::save(
    const domain::AppSettings& settings) {
    auto serialized = application::SerializeSettings(settings);
    if (!serialized) {
        return std::unexpected(application::Error{
            application::ErrorCode::InvalidSettings,
            "settings_error_" +
                std::to_string(
                    static_cast<int>(serialized.error().code)),
            static_cast<int>(serialized.error().line)});
    }
    if (IsMacUiSmokeTestMode()) {
        OwnedDescriptor root(OpenMacUiSmokeTestRootDirectory());
        if (root.get() < 0) {
            return std::unexpected(application::Error{
                application::ErrorCode::StorageUnavailable,
                "ui_smoke_root_changed"});
        }
        auto existing = ReadRegularFileAt(
            root.get(),
            kSettingsFileName,
            application::kMaximumSettingsBytes);
        if (!existing) {
            return std::unexpected(std::move(existing.error()));
        }
        if (auto compatible =
                RejectUnsupportedExistingSettingsFormat(*existing);
            !compatible) {
            return compatible;
        }
        return WriteSettingsFileAt(root.get(), *serialized);
    }
    if (!EnsureDirectory(locations_.supportDirectory)) {
        return std::unexpected(application::Error{
            application::ErrorCode::StorageUnavailable,
            "application_support"});
    }

    const auto& destination = locations_.settingsFile;
    std::error_code error;
    const auto status =
        std::filesystem::symlink_status(destination, error);
    const bool missing =
        error == std::errc::no_such_file_or_directory ||
        (!error &&
         status.type() == std::filesystem::file_type::not_found);
    if (!missing &&
        (error || !std::filesystem::is_regular_file(status) ||
         std::filesystem::is_symlink(status))) {
        return std::unexpected(application::Error{
            application::ErrorCode::InvalidSettings,
            "settings_not_regular",
            error.value()});
    }
    if (!missing) {
        auto existing = ReadRegularFile(
            destination, application::kMaximumSettingsBytes);
        if (!existing) {
            return std::unexpected(std::move(existing.error()));
        }
        if (auto compatible =
                RejectUnsupportedExistingSettingsFormat(*existing);
            !compatible) {
            return compatible;
        }
    }

    const auto temporary =
        destination.parent_path() /
        (".opa-settings-" + std::to_string(::getpid()) + ".tmp");
    {
        std::ofstream output(
            temporary, std::ios::binary | std::ios::trunc);
        if (!output) {
            return std::unexpected(StorageError("create_temporary"));
        }
        output.write(
            serialized->data(),
            static_cast<std::streamsize>(serialized->size()));
        output.flush();
        if (!output) {
            std::filesystem::remove(temporary, error);
            return std::unexpected(StorageError("write_temporary"));
        }
    }

    if (::chmod(temporary.c_str(), S_IRUSR | S_IWUSR) != 0) {
        const int code = errno;
        std::filesystem::remove(temporary, error);
        return std::unexpected(
            StorageError("chmod_temporary", code));
    }
    const int descriptor = ::open(temporary.c_str(), O_RDONLY);
    if (descriptor >= 0) {
        static_cast<void>(::fsync(descriptor));
        ::close(descriptor);
    }

    error.clear();
    std::filesystem::rename(temporary, destination, error);
    if (error) {
        std::filesystem::remove(temporary, error);
        return std::unexpected(
            StorageError("replace_settings", error.value()));
    }
    return {};
}

}  // namespace opa::macos
