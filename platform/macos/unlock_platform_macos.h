#pragma once

#include "application/capabilities.h"

#include <memory>

namespace opa::macos {

class MacUnlockPlatform final : public application::UnlockPlatform {
public:
    MacUnlockPlatform();
    ~MacUnlockPlatform() override;

    MacUnlockPlatform(const MacUnlockPlatform&) = delete;
    MacUnlockPlatform& operator=(const MacUnlockPlatform&) = delete;

    MacUnlockPlatform(MacUnlockPlatform&&) noexcept;
    MacUnlockPlatform& operator=(MacUnlockPlatform&&) noexcept;

    [[nodiscard]] std::expected<
        domain::UnlockObservation,
        application::Error>
    observe(std::stop_token stopToken) override;

    void requestOnePasswordWindow() override;

    void prepareTemporarilyUnavailableTarget() override;

    void finishUnlockAttempt() noexcept override;

    [[nodiscard]] std::expected<void, application::Error> submitCredential(
        std::string_view password,
        std::stop_token stopToken) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace opa::macos
