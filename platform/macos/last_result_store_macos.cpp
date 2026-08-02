#include "platform/macos/last_result_store_macos.h"

#include "platform/macos/settings_macos.h"
#include "platform/macos/ui_smoke_mode_macos.h"

#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>

namespace opa::macos {
namespace {

constexpr char kSmokeStatusFileName[] = "last-status.txt";

[[nodiscard]] application::Error LastResultError(
    std::string diagnostic,
    const int nativeCode = 0) {
    return application::Error{
        application::ErrorCode::StorageUnavailable,
        std::move(diagnostic),
        nativeCode};
}

[[nodiscard]] std::expected<std::string, application::Error>
ReadLastResultFile(const std::filesystem::path& path) {
    if (path.empty() || path.parent_path().empty()) {
        return std::unexpected(LastResultError(
            "last_result_directory"));
    }

    const int descriptor = ::open(
        path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (descriptor < 0 && errno == ENOENT) {
        return std::string{};
    }
    if (descriptor < 0) {
        return std::unexpected(LastResultError(
            errno == ELOOP
                ? "last_result_not_regular"
                : "open_last_result",
            errno));
    }

    struct stat status {};
    if (::fstat(descriptor, &status) != 0) {
        const int code = errno;
        ::close(descriptor);
        return std::unexpected(LastResultError(
            "last_result_status", code));
    }
    if (!S_ISREG(status.st_mode)) {
        ::close(descriptor);
        return std::unexpected(LastResultError(
            "last_result_not_regular"));
    }
    if (status.st_size < 0 ||
        static_cast<std::uintmax_t>(status.st_size) >
            opa::application::kMaximumLastResultBytes + 2) {
        ::close(descriptor);
        return std::unexpected(LastResultError(
            "last_result_size"));
    }

    std::string value;
    char buffer[128];
    for (;;) {
        const ssize_t count = ::read(
            descriptor, buffer, sizeof(buffer));
        if (count > 0) {
            const std::size_t bytes =
                static_cast<std::size_t>(count);
            if (value.size() + bytes >
                opa::application::kMaximumLastResultBytes + 2) {
                ::close(descriptor);
                return std::unexpected(LastResultError(
                    "last_result_size"));
            }
            value.append(buffer, bytes);
            continue;
        }
        if (count == 0) {
            break;
        }
        if (errno == EINTR) {
            continue;
        }
        const int code = errno;
        ::close(descriptor);
        return std::unexpected(LastResultError(
            "read_last_result", code));
    }
    if (::close(descriptor) != 0) {
        const int code = errno;
        return std::unexpected(LastResultError(
            "close_last_result", code));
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

[[nodiscard]] std::expected<std::string, application::Error>
ReadLastResultFileAt(const int directoryDescriptor) {
    const int descriptor = ::openat(
        directoryDescriptor,
        kSmokeStatusFileName,
        O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (descriptor < 0 && errno == ENOENT) {
        return std::string{};
    }
    if (descriptor < 0) {
        return std::unexpected(LastResultError(
            errno == ELOOP
                ? "last_result_not_regular"
                : "open_last_result",
            errno));
    }

    struct stat status {};
    if (::fstat(descriptor, &status) != 0) {
        const int code = errno;
        static_cast<void>(::close(descriptor));
        return std::unexpected(LastResultError(
            "last_result_status", code));
    }
    if (!S_ISREG(status.st_mode)) {
        static_cast<void>(::close(descriptor));
        return std::unexpected(LastResultError(
            "last_result_not_regular"));
    }
    if (status.st_size < 0 ||
        static_cast<std::uintmax_t>(status.st_size) >
            opa::application::kMaximumLastResultBytes + 2) {
        static_cast<void>(::close(descriptor));
        return std::unexpected(LastResultError("last_result_size"));
    }

    std::string value;
    char buffer[128];
    for (;;) {
        const ssize_t count = ::read(descriptor, buffer, sizeof(buffer));
        if (count > 0) {
            const std::size_t bytes = static_cast<std::size_t>(count);
            if (value.size() + bytes >
                opa::application::kMaximumLastResultBytes + 2) {
                static_cast<void>(::close(descriptor));
                return std::unexpected(LastResultError(
                    "last_result_size"));
            }
            value.append(buffer, bytes);
            continue;
        }
        if (count == 0) {
            break;
        }
        if (errno == EINTR) {
            continue;
        }
        const int code = errno;
        static_cast<void>(::close(descriptor));
        return std::unexpected(LastResultError(
            "read_last_result", code));
    }
    if (::close(descriptor) != 0) {
        return std::unexpected(LastResultError(
            "close_last_result", errno));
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

[[nodiscard]] std::expected<void, application::Error>
WriteLastResultFile(
    const std::filesystem::path& path,
    const std::string_view value) {
    if (!opa::application::IsValidLastResult(value)) {
        return std::unexpected(application::Error{
            application::ErrorCode::Internal,
            "invalid_last_result"});
    }
    if (path.empty() || path.parent_path().empty()) {
        return std::unexpected(LastResultError(
            "last_result_directory"));
    }

    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    if (error ||
        !std::filesystem::is_directory(path.parent_path(), error) ||
        error) {
        return std::unexpected(LastResultError(
            "last_result_directory", error.value()));
    }
    std::filesystem::permissions(
        path.parent_path(),
        std::filesystem::perms::owner_all,
        std::filesystem::perm_options::replace,
        error);
    if (error) {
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

    static std::atomic<std::uint64_t> temporarySequence{0};
    std::filesystem::path temporary;
    int descriptor = -1;
    int createError = EEXIST;
    for (int attempt = 0; attempt < 32; ++attempt) {
        const std::uint64_t sequence =
            temporarySequence.fetch_add(1, std::memory_order_relaxed);
        temporary = path.parent_path() /
            (".opa-last-result-" + std::to_string(::getpid()) + "-" +
             std::to_string(sequence) + ".tmp");
        descriptor = ::open(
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
        return std::unexpected(LastResultError(
            "create_last_result", createError));
    }

    const auto writeAll = [descriptor](const std::string_view bytes) {
        std::size_t offset = 0;
        while (offset < bytes.size()) {
            const ssize_t written = ::write(
                descriptor,
                bytes.data() + offset,
                bytes.size() - offset);
            if (written > 0) {
                offset += static_cast<std::size_t>(written);
                continue;
            }
            if (written < 0 && errno == EINTR) {
                continue;
            }
            return false;
        }
        return true;
    };
    constexpr std::string_view newline = "\n";
    if (!writeAll(value) || !writeAll(newline)) {
        const int code = errno;
        ::close(descriptor);
        std::filesystem::remove(temporary, error);
        return std::unexpected(LastResultError(
            "write_last_result", code));
    }
    const int closeResult = ::close(descriptor);
    if (closeResult != 0) {
        const int code = errno;
        std::filesystem::remove(temporary, error);
        return std::unexpected(LastResultError(
            "close_last_result", code));
    }

    if (::rename(temporary.c_str(), path.c_str()) != 0) {
        const int code = errno;
        std::filesystem::remove(temporary, error);
        return std::unexpected(LastResultError(
            "replace_last_result", code));
    }
    return {};
}

[[nodiscard]] std::expected<void, application::Error>
WriteLastResultFileAt(
    const int directoryDescriptor,
    const std::string_view value) {
    if (!opa::application::IsValidLastResult(value)) {
        return std::unexpected(application::Error{
            application::ErrorCode::Internal,
            "invalid_last_result"});
    }

    struct stat destinationStatus {};
    if (::fstatat(
            directoryDescriptor,
            kSmokeStatusFileName,
            &destinationStatus,
            AT_SYMLINK_NOFOLLOW) == 0) {
        if (!S_ISREG(destinationStatus.st_mode)) {
            return std::unexpected(LastResultError(
                "last_result_not_regular"));
        }
    } else if (errno != ENOENT) {
        return std::unexpected(LastResultError(
            "last_result_status", errno));
    }

    static std::atomic<std::uint64_t> temporarySequence{0};
    std::string temporary;
    int descriptor = -1;
    int createError = EEXIST;
    for (int attempt = 0; attempt < 32; ++attempt) {
        const std::uint64_t sequence =
            temporarySequence.fetch_add(1, std::memory_order_relaxed);
        temporary = ".opa-last-result-" + std::to_string(::getpid()) + "-" +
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
        return std::unexpected(LastResultError(
            "create_last_result", createError));
    }

    const auto cleanup = [&] {
        if (descriptor >= 0) {
            static_cast<void>(::close(descriptor));
            descriptor = -1;
        }
        static_cast<void>(::unlinkat(
            directoryDescriptor, temporary.c_str(), 0));
    };
    const auto writeAll = [descriptor](const std::string_view bytes) {
        std::size_t offset = 0;
        while (offset < bytes.size()) {
            const ssize_t written = ::write(
                descriptor,
                bytes.data() + offset,
                bytes.size() - offset);
            if (written > 0) {
                offset += static_cast<std::size_t>(written);
                continue;
            }
            if (written < 0 && errno == EINTR) {
                continue;
            }
            return false;
        }
        return true;
    };
    constexpr std::string_view newline = "\n";
    if (!writeAll(value) || !writeAll(newline)) {
        const int code = errno;
        cleanup();
        return std::unexpected(LastResultError(
            "write_last_result", code));
    }
    if (::fsync(descriptor) != 0) {
        const int code = errno;
        cleanup();
        return std::unexpected(LastResultError(
            "sync_last_result", code));
    }
    if (::close(descriptor) != 0) {
        const int code = errno;
        descriptor = -1;
        static_cast<void>(::unlinkat(
            directoryDescriptor, temporary.c_str(), 0));
        return std::unexpected(LastResultError(
            "close_last_result", code));
    }
    descriptor = -1;
    if (::renameat(
            directoryDescriptor,
            temporary.c_str(),
            directoryDescriptor,
            kSmokeStatusFileName) != 0) {
        const int code = errno;
        static_cast<void>(::unlinkat(
            directoryDescriptor, temporary.c_str(), 0));
        return std::unexpected(LastResultError(
            "replace_last_result", code));
    }
    return {};
}

}  // namespace

MacLastResultStore::MacLastResultStore()
    : MacLastResultStore(StatusPath()) {}

MacLastResultStore::MacLastResultStore(
    std::filesystem::path path)
    : path_(std::move(path)) {}

std::expected<std::string, application::Error>
MacLastResultStore::read() {
    if (IsMacUiSmokeTestMode()) {
        const int root = OpenMacUiSmokeTestRootDirectory();
        if (root < 0) {
            return std::unexpected(LastResultError(
                "ui_smoke_root_changed"));
        }
        auto result = ReadLastResultFileAt(root);
        static_cast<void>(::close(root));
        return result;
    }
    return ReadLastResultFile(path_);
}

std::expected<void, application::Error>
MacLastResultStore::record(
    const std::string_view value) {
    if (IsMacUiSmokeTestMode()) {
        const int root = OpenMacUiSmokeTestRootDirectory();
        if (root < 0) {
            return std::unexpected(LastResultError(
                "ui_smoke_root_changed"));
        }
        auto result = WriteLastResultFileAt(root, value);
        static_cast<void>(::close(root));
        return result;
    }
    return WriteLastResultFile(path_, value);
}

}  // namespace opa::macos
