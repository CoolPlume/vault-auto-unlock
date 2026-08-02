#pragma once

// All operating-system selection is intentionally kept here.  Code outside
// this file uses the same opa::platform interface on every supported system.
#if defined(_WIN32)
#include "platform/windows/application_windows.h"
#elif defined(__APPLE__)
#include "platform/macos/application_macos.h"
#else
#error "VaultAutoUnlock supports only Windows and macOS."
#endif
