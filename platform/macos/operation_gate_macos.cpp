#include "platform/macos/operation_gate_macos.h"

#include "platform/macos/settings_macos.h"

#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#include <memory>

namespace opa::macos {
namespace {

class MacOperationLease final : public application::OperationLease {
public:
    explicit MacOperationLease(const int descriptor) noexcept
        : descriptor_(descriptor) {}

    ~MacOperationLease() override {
        if (descriptor_ >= 0) {
            static_cast<void>(::flock(descriptor_, LOCK_UN));
            ::close(descriptor_);
        }
    }

    MacOperationLease(const MacOperationLease&) = delete;
    MacOperationLease& operator=(const MacOperationLease&) = delete;

private:
    int descriptor_ = -1;
};

}  // namespace

std::expected<application::LeaseAttempt, application::Error>
MacOperationGate::tryAcquire() {
    if (!EnsureApplicationSupportDirectory()) {
        return std::unexpected(application::Error{
            application::ErrorCode::StorageUnavailable,
            "application_support"});
    }
    const auto path =
        ApplicationSupportDirectory() / ".autounlock.lock";
    const int descriptor =
        ::open(path.c_str(), O_CREAT | O_RDWR, S_IRUSR | S_IWUSR);
    if (descriptor < 0) {
        return std::unexpected(application::Error{
            application::ErrorCode::PlatformInitialization,
            "open_lock",
            errno});
    }
    if (::flock(descriptor, LOCK_EX | LOCK_NB) != 0) {
        const int code = errno;
        ::close(descriptor);
        if (code == EWOULDBLOCK || code == EAGAIN) {
            return application::LeaseAttempt{};
        }
        return std::unexpected(application::Error{
            application::ErrorCode::PlatformInitialization,
            "flock",
            code});
    }

    application::LeaseAttempt attempt;
    attempt.lease =
        std::make_unique<MacOperationLease>(descriptor);
    return attempt;
}

}  // namespace opa::macos
