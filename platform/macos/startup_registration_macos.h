#pragma once

#include "application/startup/startup_registration.h"

namespace opa::macos {

class MacStartupRegistration final
    : public opa::application::StartupRegistration {
public:
    [[nodiscard]] std::expected<opa::application::StartupState, application::Error>
    inspect(bool desired) override;

    [[nodiscard]] std::expected<opa::application::StartupState, application::Error>
    apply(bool desired) override;

    void openSystemSettings() override;
};

}  // namespace opa::macos
