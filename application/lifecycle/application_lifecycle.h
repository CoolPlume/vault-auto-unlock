#pragma once

namespace opa::application {

enum class ApplicationPresence {
    Unconfigured,
    Hidden,
    ManagementWindow,
    ResidentSurface,
    Stopping,
};

class ApplicationLifecycle final {
public:
    [[nodiscard]] ApplicationPresence presence() const noexcept;
    [[nodiscard]] bool configured() const noexcept;
    [[nodiscard]] bool stopping() const noexcept;

    [[nodiscard]] bool configureHidden() noexcept;
    [[nodiscard]] bool showManagementWindow(
        bool focusPassword = false) noexcept;
    [[nodiscard]] bool enterResidentMode() noexcept;
    [[nodiscard]] bool beginShutdown() noexcept;
    [[nodiscard]] bool consumeFocusPasswordRequest() noexcept;

private:
    ApplicationPresence presence_ = ApplicationPresence::Unconfigured;
    bool focusPasswordRequested_ = false;
};

}  // namespace opa::application
