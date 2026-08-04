#pragma once

#include <sys/types.h>

#include <string>
#include <string_view>
#include <vector>

namespace opa::macos {

namespace detail {

struct UnverifiedRunningApplicationProcess {
    pid_t processId = 0;
    std::string executablePath;
};

[[nodiscard]] std::vector<UnverifiedRunningApplicationProcess>
GetUnverifiedRunningApplicationProcesses(std::string_view bundleIdentifier);

}  // namespace detail

struct VerifiedProcess {
    pid_t processId = 0;
    std::string executablePath;
};

[[nodiscard]] std::vector<VerifiedProcess> GetVerifiedProcesses();

}  // namespace opa::macos
