#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <optional>
#include <string>
#include <unordered_map>

namespace opa {

struct VerifiedProcess {
    DWORD processId = 0;
    std::wstring imagePath;
    std::wstring packagePath;
    std::wstring packageFullName;
};

std::optional<VerifiedProcess> VerifyProcess(DWORD pid);
std::unordered_map<DWORD, VerifiedProcess> GetVerifiedProcesses();

}  // namespace opa
