#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>

#include "platform/windows/management_operation_host_windows.h"

#include "domain/unlock_state.h"

#include <atomic>
#include <chrono>
#include <iostream>
#include <stop_token>
#include <thread>

namespace {

using namespace std::chrono_literals;

constexpr wchar_t kTestWindowClass[] =
    L"VaultAutoUnlock.ManagementOperationHostTests";

int failures = 0;

void Check(
    const bool condition,
    const char* expression,
    const int line) {
    if (condition) {
        return;
    }
    std::cerr
        << "FAILED line " << line << ": " << expression << '\n';
    ++failures;
}

#define CHECK(expression) Check((expression), #expression, __LINE__)

template <typename Predicate>
bool WaitFor(
    Predicate predicate,
    const std::chrono::steady_clock::duration timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!predicate() && std::chrono::steady_clock::now() < deadline) {
        Sleep(1);
    }
    return predicate();
}

template <typename Predicate>
bool PumpMessagesUntil(
    Predicate predicate,
    const std::chrono::steady_clock::duration timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!predicate() && std::chrono::steady_clock::now() < deadline) {
        MSG message{};
        while (PeekMessageW(
                   &message,
                   nullptr,
                   0,
                   0,
                   PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        Sleep(1);
    }
    return predicate();
}

LRESULT CALLBACK TestWindowProcedure(
    const HWND window,
    const UINT message,
    const WPARAM wParam,
    const LPARAM lParam) {
    static_cast<void>(wParam);
    auto* host =
        reinterpret_cast<opa::windows::WindowsManagementOperationHost*>(
            GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        const auto* create =
            reinterpret_cast<const CREATESTRUCTW*>(lParam);
        host = static_cast<
            opa::windows::WindowsManagementOperationHost*>(
                create->lpCreateParams);
        SetWindowLongPtrW(
            window,
            GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(host));
    }
    if (host != nullptr && host->handleMessage(message)) {
        return 0;
    }
    if (message == WM_NCDESTROY) {
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

HWND CreateTestWindow(
    opa::windows::WindowsManagementOperationHost& host) {
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSW windowClass{};
    windowClass.lpfnWndProc = TestWindowProcedure;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = kTestWindowClass;
    if (RegisterClassW(&windowClass) == 0 &&
        GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return nullptr;
    }
    return CreateWindowExW(
        0,
        kTestWindowClass,
        L"",
        0,
        0,
        0,
        0,
        0,
        HWND_MESSAGE,
        nullptr,
        instance,
        &host);
}

void TestShutdownReturnsBeforeProbeDrains() {
    opa::windows::WindowsManagementOperationHost host;
    const HWND window = CreateTestWindow(host);
    CHECK(window != nullptr);
    if (window == nullptr) {
        return;
    }
    host.attach(window);

    std::atomic_bool taskStarted = false;
    std::atomic_bool cancellationObserved = false;
    std::atomic_bool releaseTask = false;
    std::atomic_bool workerExited = false;
    std::atomic_bool normalCompletionCalled = false;
    std::atomic_bool shutdownCompletionCalled = false;
    std::atomic_bool shutdownCompletionOnUiThread = false;
    const DWORD uiThread = GetCurrentThreadId();

    host.startProbe(
        [&](const std::stop_token stopToken) {
            taskStarted = true;
            while (!stopToken.stop_requested() &&
                   !releaseTask.load()) {
                std::this_thread::yield();
            }
            cancellationObserved = stopToken.stop_requested();
            while (!releaseTask.load()) {
                std::this_thread::yield();
            }
            workerExited = true;
            return opa::management::ProbeResult{
                opa::domain::UnlockObservation{}};
        },
        [&](opa::management::ProbeResult) {
            normalCompletionCalled = true;
        });

    CHECK(WaitFor(
        [&taskStarted] {
            return taskStarted.load();
        },
        500ms));

    const auto shutdownStarted = std::chrono::steady_clock::now();
    host.beginShutdown([&] {
        shutdownCompletionOnUiThread =
            GetCurrentThreadId() == uiThread;
        shutdownCompletionCalled = true;
    });
    const auto shutdownElapsed =
        std::chrono::steady_clock::now() - shutdownStarted;

    CHECK(shutdownElapsed < 100ms);
    CHECK(!releaseTask.load());
    CHECK(!shutdownCompletionCalled.load());
    CHECK(WaitFor(
        [&cancellationObserved] {
            return cancellationObserved.load();
        },
        500ms));

    releaseTask = true;
    CHECK(PumpMessagesUntil(
        [&shutdownCompletionCalled] {
            return shutdownCompletionCalled.load();
        },
        1s));
    CHECK(WaitFor(
        [&workerExited] {
            return workerExited.load();
        },
        1s));
    CHECK(shutdownCompletionOnUiThread.load());
    CHECK(!normalCompletionCalled.load());

    host.attach(nullptr);
    DestroyWindow(window);
}

void TestIdleShutdownCompletesAndRejectsNewWork() {
    opa::windows::WindowsManagementOperationHost host;
    const HWND window = CreateTestWindow(host);
    CHECK(window != nullptr);
    if (window == nullptr) {
        return;
    }
    host.attach(window);

    bool shutdownCompletionCalled = false;
    bool rejectedTaskStarted = false;
    host.beginShutdown([&] {
        shutdownCompletionCalled = true;
    });
    CHECK(shutdownCompletionCalled);

    host.startProbe(
        [&](std::stop_token) {
            rejectedTaskStarted = true;
            return opa::management::ProbeResult{
                opa::domain::UnlockObservation{}};
        },
        [](opa::management::ProbeResult) {});
    Sleep(10);
    CHECK(!rejectedTaskStarted);

    host.attach(nullptr);
    DestroyWindow(window);
}

}  // namespace

int main() {
    TestShutdownReturnsBeforeProbeDrains();
    TestIdleShutdownCompletesAndRejectsNewWork();
    if (failures == 0) {
        std::cout << "All Windows operation-host tests passed.\n";
    }
    return failures == 0 ? 0 : 1;
}
