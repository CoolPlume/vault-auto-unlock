#pragma once

#include "management/management_session.h"

#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace opa::windows
{

class WindowsApplicationRuntime;

// This is a short-lived intent value; the bridge consumes it into the shared
// Settings Draft and does not retain it as member state.
struct WindowsFrontendSettingsDraft
{
    std::string password;
    bool loginUnlock = false;
    bool residentStartup = false;
    int loginDelaySeconds = 20;
    int unlockTimeoutSeconds = 90;
    domain::ClosePreference closePreference = domain::ClosePreference::Ask;
};

// The WinUI shell depends on this boundary, while the bridge remains free of
// WinUI types and does not retain a second copy of the credential.
class WindowsFrontendBridge final
    : public std::enable_shared_from_this<WindowsFrontendBridge>
{
  public:
    using EntryIntent = management::ManagementEntryIntent;
    using StateSink =
        std::function<void(std::optional<management::ManagementEffect>)>;

    struct SurfaceSnapshot
    {
        management::ManagementViewState view;
        bool savedLoginUnlock = false;
        bool savedResidentStartup = false;
        bool draftLoginUnlock = false;
        bool draftResidentStartup = false;
        int draftLoginDelaySeconds = 20;
        int draftUnlockTimeoutSeconds = 90;
        domain::ClosePreference draftClosePreference = domain::ClosePreference::Ask;
        domain::DraftValidation draftValidation;
        application::StartupState startup;
        std::optional<domain::UnlockObservation> lastObservation;
        std::optional<domain::UnlockOutcome> lastUnlockOutcome;
        std::optional<application::Error> lastError;
        std::string lastResult;
        std::optional<application::Error> lastResultError;
    };

    explicit WindowsFrontendBridge(
        std::shared_ptr<WindowsApplicationRuntime> applicationRuntime);
    ~WindowsFrontendBridge();

    WindowsFrontendBridge(const WindowsFrontendBridge&) = delete;
    WindowsFrontendBridge& operator=(const WindowsFrontendBridge&) = delete;

    void connect(StateSink sink);
    void loadAndStart(EntryIntent intent);

    [[nodiscard]] management::ManagementViewState viewState(
        int logicalWindowWidth) const noexcept;
    [[nodiscard]] SurfaceSnapshot surfaceState(
        int logicalWindowWidth) const noexcept;
    [[nodiscard]] std::string credentialForEditing() const;
    [[nodiscard]] bool consumeFocusPasswordRequest() noexcept;

    void selectDestination(management::ManagementDestination destination);
    void updateDraft(WindowsFrontendSettingsDraft draft, bool inputValid);
    void acknowledgePlaintextRisk() noexcept;
    [[nodiscard]] std::expected<application::SaveAndApplyResult, application::Error>
    saveAndApply();
    void discardDraft() noexcept;
    void acknowledgeSaved() noexcept;
    [[nodiscard]] std::expected<application::ApplicationSnapshot, application::Error>
    reload();
    [[nodiscard]] std::expected<application::SaveAndApplyResult, application::Error>
    reset();
    [[nodiscard]] bool refresh();
    [[nodiscard]] bool startProbe();
    [[nodiscard]] bool startManualUnlock();
    void cancelUnlock() noexcept;
    [[nodiscard]] std::expected<application::StartupState, application::Error>
    repairStartup();
    void openStartupSystemSettings();

    void updateSidebarPreference(domain::SidebarPresentationPreference preference);
    [[nodiscard]] bool saveCurrentPresentationSettings();
    [[nodiscard]] domain::WindowPlacement windowPlacement() const noexcept;
    void updateWindowPlacement(domain::WindowPlacement placement) noexcept;
    [[nodiscard]] management::CloseDecision decideClose(
        bool directQuit, std::optional<domain::ClosePreference> selected,
        bool rememberSelection);

    void disconnect() noexcept;

  private:
    void notifyStateChanged(
        std::optional<management::ManagementEffect> effect = std::nullopt) noexcept;

    std::shared_ptr<WindowsApplicationRuntime> runtime_;
    StateSink stateSink_;
    std::optional<std::uint64_t> viewEffectSinkToken_;
};

} // namespace opa::windows
