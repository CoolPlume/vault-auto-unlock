#pragma once

#include "MainWindow.g.h"

#include <array>
#include <functional>
#include <memory>
#include <optional>

#include "domain/settings.h"
#include "management/close_flow.h"
#include "management/management_operation_host.h"
#include "management/presentation_model.h"

namespace opa::windows
{
class WindowsApplicationRuntime;
class WindowsFrontendBridge;
}

namespace winrt::VaultAutoUnlock::implementation
{

struct MainWindowActions final
{
    std::function<bool()> enterResidentMode;
    std::function<void()> beginApplicationShutdown;
    std::function<void()> windowClosed;
};

struct MainWindow : MainWindowT<MainWindow>
{
    MainWindow();
    MainWindow(bool showCompatibilityAdvisory, bool setupIntent);
    MainWindow(
        bool showCompatibilityAdvisory, bool setupIntent,
        std::shared_ptr<opa::windows::WindowsApplicationRuntime> applicationRuntime);
    MainWindow(
        bool showCompatibilityAdvisory, bool setupIntent,
        std::shared_ptr<opa::windows::WindowsApplicationRuntime> applicationRuntime,
        MainWindowActions actions, opa::management::ManagementEntryIntent entryIntent);
    MainWindow(bool showCompatibilityAdvisory, bool setupIntent,
               bool initializeManagement);
    ~MainWindow();

    void RequestDirectQuit() noexcept;
    void RequestSystemShutdown() noexcept;
    void CloseForApplicationShutdown() noexcept;
    void HandleNativeWindowActivation(bool active) noexcept;

  private:
    void ConfigureWindowShell();
    void WireShellEvents();
    void WireManagementEvents();
    void InitializeManagement(
        opa::management::ManagementEntryIntent entryIntent,
        std::shared_ptr<opa::windows::WindowsApplicationRuntime> applicationRuntime);
    void ShutdownManagement() noexcept;
    void HandleManagementEffect(
        std::optional<opa::management::ManagementEffect> effect) noexcept;
    void RefreshManagementSurface() noexcept;
    void ApplyDestination(opa::management::ManagementDestination destination);
    void SelectDestination(opa::management::ManagementDestination destination);
    void UpdateDraftFromControls();
    void InvokeOverviewAction();
    bool SaveAndApplyDraft();
    void DiscardDraft();
    void StartManualUnlockTest();
    void RepairStartup();
    void ReloadSettings();
    void ResetSettings();
    void ImportLegacySettings();
    void CopyDiagnostics();
    void OpenSettingsFolder();
    void OpenStartupSettings();
    void RequestWindowClose(bool directQuit) noexcept;
    winrt::fire_and_forget RunCloseFlow();
    void ResumePendingCloseRequest() noexcept;
    void CompleteWindowClose(opa::management::CloseDisposition disposition) noexcept;
    void RestoreWindowPlacement() noexcept;
    void CaptureWindowPlacement() noexcept;
    void SaveWindowPlacement() noexcept;
    void RemaskPasswordFields() noexcept;
    void ApplyPendingPasswordFocus() noexcept;
    winrt::fire_and_forget ConfirmClearPassword();
    winrt::fire_and_forget ConfirmReloadSettings();
    winrt::fire_and_forget ConfirmResetSettings();
    void ToggleSidebarPreference();
    void UpdateSidebarWidth(double width);
    void CommitSidebarWidth();
    void ApplyResponsiveState(double logicalWidth);
    [[nodiscard]] int LogicalWindowWidth() noexcept;
    [[nodiscard]] bool UseShellTransitions() const noexcept;
    [[nodiscard]] bool ConfirmPlaintextRiskIfNeeded(bool credentialPresent);

    std::shared_ptr<opa::windows::WindowsFrontendBridge> frontendBridge_;
    std::optional<opa::management::ManagementDestination> presentedDestination_;
    std::optional<opa::management::PresentationAction> overviewAction_;
    winrt::hstring unlockFeedback_;
    winrt::hstring startupRepairFeedback_;
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer sidebarCommitTimer_{
        nullptr};
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer savedFeedbackTimer_{
        nullptr};
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer probeRefreshTimer_{nullptr};
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer placementCommitTimer_{
        nullptr};
    MainWindowActions actions_;
    void* windowHandle_ = nullptr;
    double sidebarDragStartWidth_ =
        static_cast<double>(opa::domain::kSidebarDefaultExpandedWidth);
    bool applyingProjection_ = false;
    bool sidebarWidthPendingCommit_ = false;
    bool projectDraftInputs_ = true;
    bool passwordInputValid_ = true;
    bool passwordConfirmationMatches_ = true;
    bool loginDelayInputValid_ = true;
    bool unlockTimeoutInputValid_ = true;
    bool dialogOpen_ = false;
    bool closeFlowRunning_ = false;
    bool closePending_ = false;
    bool directQuitRequested_ = false;
    bool allowClose_ = false;
    bool applyingWindowPlacement_ = false;
    bool firstConfigurationRepairStartup_ = false;
    bool windowActive_ = false;
    bool passwordFocusPending_ = false;
    std::array<winrt::Microsoft::UI::Xaml::Controls::Control, 4> pageFocus_{
        nullptr, nullptr, nullptr, nullptr};
};

} // namespace winrt::VaultAutoUnlock::implementation

namespace winrt::VaultAutoUnlock::factory_implementation
{
struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
{
};
} // namespace winrt::VaultAutoUnlock::factory_implementation
