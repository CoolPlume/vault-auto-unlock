#include "platform/platform_select.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    return opa::platform::Run(0, nullptr);
}
#else
int main(int argument_count, char** arguments) {
    return opa::platform::Run(argument_count, arguments);
}
#endif
