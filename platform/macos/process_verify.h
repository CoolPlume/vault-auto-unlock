#pragma once

#include <sys/types.h>

#include <string>
#include <vector>

namespace opa::macos {

struct VerifiedProcess {
    pid_t processId = 0;
    std::string executablePath;
};

[[nodiscard]] std::vector<VerifiedProcess> GetVerifiedProcesses();

}  // namespace opa::macos
