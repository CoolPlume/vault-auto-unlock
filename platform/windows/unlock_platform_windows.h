#pragma once

#include "application/capabilities.h"

#include <chrono>
#include <memory>
#include <stop_token>
#include <string_view>

struct IUIAutomation;

namespace opa::windows {

class WindowsCurrentStateProbe final : public opa::application::UnlockObserver {
public:
    [[nodiscard]] std::expected<
        opa::domain::UnlockObservation,
        opa::application::Error>
    observe(std::stop_token stopToken) override;
};

class WindowsUnlockAttemptRunner final
    : public opa::application::UnlockAttemptRunner {
public:
    [[nodiscard]] std::expected<
        opa::domain::UnlockOutcome,
        opa::application::Error>
    runUnlockAttempt(
        std::string_view password,
        std::chrono::seconds timeout,
        std::stop_token stopToken) override;
};

class WindowsUnlockPlatform final : public opa::application::UnlockPlatform {
public:
    explicit WindowsUnlockPlatform(IUIAutomation* automation);
    ~WindowsUnlockPlatform() override;

    WindowsUnlockPlatform(const WindowsUnlockPlatform&) = delete;
    WindowsUnlockPlatform& operator=(const WindowsUnlockPlatform&) = delete;

    WindowsUnlockPlatform(WindowsUnlockPlatform&&) noexcept;
    WindowsUnlockPlatform& operator=(WindowsUnlockPlatform&&) noexcept;

    [[nodiscard]] std::expected<
        opa::domain::UnlockObservation,
        opa::application::Error>
    observe(std::stop_token stopToken) override;

    void requestOnePasswordWindow() override;

    [[nodiscard]] std::expected<void, opa::application::Error> submitCredential(
        std::string_view password,
        std::stop_token stopToken) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace opa::windows
