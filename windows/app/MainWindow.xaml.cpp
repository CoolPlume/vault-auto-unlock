#include "MainWindow.xaml.h"
#include "pch.h"

#include "app/windows/application_runtime_windows.h"
#include "app/windows/frontend_bridge_windows.h"
#include "platform/windows/settings_windows.h"
#include "platform/windows/window_placement_windows.h"

#include <commctrl.h>
#include <microsoft.ui.xaml.window.h>
#include <shobjidl_core.h>
#include <wrl/client.h>

#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

namespace winrt::VaultAutoUnlock::implementation
{

namespace
{

constexpr int kDefaultWindowWidth = 960;
constexpr int kDefaultWindowHeight = 680;
constexpr int kMinimumWindowWidth = 640;
constexpr int kMinimumWindowHeight = 480;

using opa::application::Error;
using opa::application::ErrorCode;
using opa::management::ManagementDestination;
using opa::management::OverviewCondition;
using opa::management::PresentationAction;

[[nodiscard]] winrt::hstring ResourceText(const wchar_t* const key)
{
    std::wstring resourceId(key);
    std::replace(resourceId.begin(), resourceId.end(), L'.', L'/');
    return winrt::Microsoft::Windows::ApplicationModel::Resources::ResourceLoader{}
        .GetString(resourceId);
}

[[nodiscard]] std::wstring ResourceString(const wchar_t* const key)
{
    const auto value = ResourceText(key);
    return std::wstring(value.c_str());
}

[[nodiscard]] winrt::hstring DisplayVersion()
{
    return winrt::to_hstring(std::string_view{VAU_DISPLAY_VERSION});
}

[[nodiscard]] winrt::Microsoft::UI::Xaml::Visibility VisibleIf(
    const bool visible) noexcept
{
    return visible ? winrt::Microsoft::UI::Xaml::Visibility::Visible
                   : winrt::Microsoft::UI::Xaml::Visibility::Collapsed;
}

[[nodiscard]] constexpr std::size_t DestinationIndex(
    const ManagementDestination destination) noexcept
{
    switch (destination)
    {
    case ManagementDestination::Overview:
        return 0;
    case ManagementDestination::AutomaticUnlock:
        return 1;
    case ManagementDestination::ResidentMode:
        return 2;
    case ManagementDestination::Diagnostics:
        return 3;
    }
    return 0;
}

[[nodiscard]] winrt::hstring ToDisplayText(const std::string_view value)
{
    try
    {
        return winrt::to_hstring(value);
    }
    catch (...)
    {
        return ResourceText(L"Text.InvalidDisplayContent");
    }
}

[[nodiscard]] winrt::hstring ErrorText(const ErrorCode code)
{
    switch (code)
    {
    case ErrorCode::StorageUnavailable:
        return ResourceText(L"Error.StorageUnavailable");
    case ErrorCode::SettingsMissing:
        return ResourceText(L"Error.SettingsMissing");
    case ErrorCode::InvalidSettings:
        return ResourceText(L"Error.InvalidSettings");
    case ErrorCode::SettingsIo:
        return ResourceText(L"Error.SettingsIo");
    case ErrorCode::StartupRegistration:
        return ResourceText(L"Error.StartupRegistration");
    case ErrorCode::CredentialMissing:
        return ResourceText(L"Error.CredentialMissing");
    case ErrorCode::CredentialRiskAcknowledgementRequired:
        return ResourceText(L"Error.CredentialRiskAcknowledgementRequired");
    case ErrorCode::AmbiguousTargets:
        return ResourceText(L"Error.AmbiguousTargets");
    case ErrorCode::UnsupportedPasswordField:
        return ResourceText(L"Error.UnsupportedPasswordField");
    case ErrorCode::UnlockTimeout:
        return ResourceText(L"Error.UnlockTimeout");
    case ErrorCode::Cancelled:
        return ResourceText(L"Error.Cancelled");
    case ErrorCode::TargetRevalidationFailed:
    case ErrorCode::TargetChanged:
        return ResourceText(L"Error.TargetChanged");
    case ErrorCode::CredentialEncoding:
        return ResourceText(L"Error.CredentialEncoding");
    case ErrorCode::CredentialWrite:
        return ResourceText(L"Error.CredentialWrite");
    case ErrorCode::SubmitFailed:
        return ResourceText(L"Error.SubmitFailed");
    case ErrorCode::UnlockNotConfirmed:
        return ResourceText(L"Error.UnlockNotConfirmed");
    case ErrorCode::PlatformInitialization:
        return ResourceText(L"Error.PlatformInitialization");
    case ErrorCode::PermissionRequired:
        return ResourceText(L"Error.PermissionRequired");
    case ErrorCode::UnsupportedPlatform:
        return ResourceText(L"Error.UnsupportedPlatform");
    case ErrorCode::Internal:
        return ResourceText(L"Error.Internal");
    }
    return ResourceText(L"Error.Unknown");
}

[[nodiscard]] winrt::hstring OverviewTitle(const OverviewCondition condition)
{
    switch (condition)
    {
    case OverviewCondition::SettingsUnavailable:
        return ResourceText(L"Overview.Title.SettingsUnavailable");
    case OverviewCondition::CredentialMissing:
        return ResourceText(L"Overview.Title.CredentialMissing");
    case OverviewCondition::FirstAuthorizationRequired:
    case OverviewCondition::PermissionRecoveryRequired:
        return ResourceText(L"Overview.Title.PermissionRequired");
    case OverviewCondition::StartupDrift:
        return ResourceText(L"Overview.Title.StartupDrift");
    case OverviewCondition::StartupInspectionFailed:
        return ResourceText(L"Overview.Title.StartupInspectionFailed");
    case OverviewCondition::UnlockRunning:
        return ResourceText(L"Overview.Title.UnlockRunning");
    case OverviewCondition::UnlockCancelling:
        return ResourceText(L"Overview.Title.UnlockCancelling");
    case OverviewCondition::UnsupportedTarget:
        return ResourceText(L"Overview.Title.UnsupportedTarget");
    case OverviewCondition::IndeterminateTarget:
        return ResourceText(L"Overview.Title.IndeterminateTarget");
    case OverviewCondition::NotRunningOrLocked:
        return ResourceText(L"Overview.Title.ReadyToUnlock");
    case OverviewCondition::Ready:
        return ResourceText(L"Overview.Title.Ready");
    }
    return ResourceText(L"Overview.Title.Default");
}

[[nodiscard]] winrt::hstring OverviewBody(const OverviewCondition condition)
{
    switch (condition)
    {
    case OverviewCondition::SettingsUnavailable:
        return ResourceText(L"Overview.Body.SettingsUnavailable");
    case OverviewCondition::CredentialMissing:
        return ResourceText(L"Overview.Body.CredentialMissing");
    case OverviewCondition::FirstAuthorizationRequired:
    case OverviewCondition::PermissionRecoveryRequired:
        return ResourceText(L"Overview.Body.PermissionRequired");
    case OverviewCondition::StartupDrift:
        return ResourceText(L"Overview.Body.StartupDrift");
    case OverviewCondition::StartupInspectionFailed:
        return ResourceText(L"Overview.Body.StartupInspectionFailed");
    case OverviewCondition::UnlockRunning:
        return ResourceText(L"Overview.Body.UnlockRunning");
    case OverviewCondition::UnlockCancelling:
        return ResourceText(L"Overview.Body.UnlockCancelling");
    case OverviewCondition::UnsupportedTarget:
        return ResourceText(L"Overview.Body.UnsupportedTarget");
    case OverviewCondition::IndeterminateTarget:
        return ResourceText(L"Overview.Body.IndeterminateTarget");
    case OverviewCondition::NotRunningOrLocked:
        return ResourceText(L"Overview.Body.ReadyToUnlock");
    case OverviewCondition::Ready:
        return ResourceText(L"Overview.Body.Ready");
    }
    return {};
}

[[nodiscard]] winrt::hstring ActionText(const PresentationAction action)
{
    switch (action)
    {
    case PresentationAction::InspectDamagedSettings:
        return ResourceText(L"Action.InspectSettings");
    case PresentationAction::FocusPassword:
        return ResourceText(L"Action.FocusPassword");
    case PresentationAction::RequestFirstAuthorization:
    case PresentationAction::RecoverPermission:
        return ResourceText(L"Action.RefreshStatus");
    case PresentationAction::RepairStartup:
        return ResourceText(L"Action.RepairStartup");
    case PresentationAction::InspectStartup:
        return ResourceText(L"Action.InspectStartup");
    case PresentationAction::CancelUnlock:
        return ResourceText(L"Action.CancelUnlock");
    case PresentationAction::InspectTarget:
        return ResourceText(L"Action.InspectTarget");
    case PresentationAction::ManualUnlockTest:
        return ResourceText(L"Action.ManualUnlockTest");
    case PresentationAction::SaveAndApply:
        return ResourceText(L"Action.SaveAndApply");
    case PresentationAction::None:
        return {};
    }
    return {};
}

[[nodiscard]] winrt::hstring ObservationText(
    const opa::domain::UnlockObservation& observation)
{
    switch (observation.state)
    {
    case opa::domain::CurrentState::NotRunning:
        return ResourceText(L"Observation.NotRunning");
    case opa::domain::CurrentState::Locked:
        return observation.readiness ==
                       opa::domain::LockTargetReadiness::TemporarilyUnavailable
                   ? ResourceText(L"Observation.LockedTemporarilyUnavailable")
                   : ResourceText(L"Observation.Locked");
    case opa::domain::CurrentState::Unlocked:
        return ResourceText(L"Observation.Unlocked");
    case opa::domain::CurrentState::Unsupported:
        return ResourceText(L"Observation.Unsupported");
    case opa::domain::CurrentState::Indeterminate:
        return ResourceText(L"Observation.Indeterminate");
    }
    return ResourceText(L"Observation.Unknown");
}

[[nodiscard]] winrt::hstring UnlockOutcomeText(const opa::domain::UnlockOutcome outcome)
{
    switch (outcome)
    {
    case opa::domain::UnlockOutcome::Unlocked:
        return ResourceText(L"Outcome.Unlocked");
    case opa::domain::UnlockOutcome::AlreadyUnlocked:
        return ResourceText(L"Outcome.AlreadyUnlocked");
    case opa::domain::UnlockOutcome::AlreadyRunning:
        return ResourceText(L"Outcome.AlreadyRunning");
    }
    return ResourceText(L"Outcome.Complete");
}

[[nodiscard]] winrt::hstring LastResultText(const std::string_view value)
{
    if (value.empty())
    {
        return ResourceText(L"LastResult.None");
    }
    if (value == "unlock_success" || value == "already_unlocked")
    {
        return ResourceText(L"LastResult.UnlockSuccess");
    }
    if (value == "already_running")
    {
        return ResourceText(L"Outcome.AlreadyRunning");
    }
    if (value == "credential_missing")
    {
        return ResourceText(L"LastResult.CredentialMissing");
    }
    if (value == "settings_missing")
    {
        return ResourceText(L"LastResult.SettingsMissing");
    }
    if (value == "settings_invalid")
    {
        return ResourceText(L"LastResult.SettingsInvalid");
    }
    if (value == "settings_saved")
    {
        return ResourceText(L"LastResult.SettingsSaved");
    }
    if (value == "startup_repaired")
    {
        return ResourceText(L"LastResult.StartupRepaired");
    }
    if (value == "startup_disabled")
    {
        return ResourceText(L"LastResult.StartupDisabled");
    }
    if (value == "startup_settings_unavailable")
    {
        return ResourceText(L"LastResult.StartupUnavailable");
    }
    if (value == "ambiguous_password_fields")
    {
        return ResourceText(L"LastResult.AmbiguousTargets");
    }
    if (value == "password_field_unsupported")
    {
        return ResourceText(L"LastResult.UnsupportedPasswordField");
    }
    if (value == "timeout_no_password_field")
    {
        return ResourceText(L"LastResult.UnlockTimeout");
    }
    if (value == "cancelled")
    {
        return ResourceText(L"LastResult.Cancelled");
    }
    if (value == "unlock_not_confirmed")
    {
        return ResourceText(L"LastResult.UnlockNotConfirmed");
    }
    if (value == "shutdown_timeout")
    {
        return ResourceText(L"LastResult.ShutdownTimeout");
    }
    if (value == "probe_not_running")
    {
        return ResourceText(L"Observation.NotRunning");
    }
    if (value == "probe_locked" || value == "probe_locked_temporarily_unavailable")
    {
        return ResourceText(L"LastResult.ProbeLocked");
    }
    if (value == "probe_unlocked")
    {
        return ResourceText(L"LastResult.ProbeUnlocked");
    }
    if (value == "probe_unsupported")
    {
        return ResourceText(L"Overview.Title.UnsupportedTarget");
    }
    if (value.starts_with("probe_indeterminate_"))
    {
        return ResourceText(L"Overview.Title.IndeterminateTarget");
    }
    if (value.starts_with("probe_verified_"))
    {
        return ResourceText(L"LastResult.ProbeComplete");
    }
    if (value.starts_with("fatal_") || value.starts_with("set_value_failed_") ||
        value == "submit_failed" || value == "target_changed_before_write" ||
        value == "target_revalidation_failed")
    {
        return ResourceText(L"LastResult.OperationFailed");
    }
    return ResourceText(L"LastResult.Recorded");
}

[[nodiscard]] int ScaleLogicalPixels(const int value, const UINT dpi) noexcept
{
    return MulDiv(value, static_cast<int>(dpi == 0 ? USER_DEFAULT_SCREEN_DPI : dpi),
                  USER_DEFAULT_SCREEN_DPI);
}

void StopDispatcherTimer(
    const winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer& timer) noexcept
{
    if (!timer)
    {
        return;
    }
    try
    {
        timer.Stop();
    }
    catch (...)
    {
    }
}

void RestartDispatcherTimer(
    const winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer& timer) noexcept
{
    if (!timer)
    {
        return;
    }
    try
    {
        timer.Stop();
        timer.Start();
    }
    catch (...)
    {
    }
}

LRESULT CALLBACK MinimumWindowSizeSubclass(const HWND window, const UINT message,
                                           const WPARAM wParam, const LPARAM lParam,
                                           const UINT_PTR subclassId,
                                           const DWORD_PTR referenceData) noexcept
{
    if (message == WM_GETMINMAXINFO)
    {
        auto* minimum = reinterpret_cast<MINMAXINFO*>(lParam);
        const UINT dpi = GetDpiForWindow(window);
        minimum->ptMinTrackSize.x = std::max<LONG>(
            minimum->ptMinTrackSize.x,
            static_cast<LONG>(ScaleLogicalPixels(kMinimumWindowWidth, dpi)));
        minimum->ptMinTrackSize.y = std::max<LONG>(
            minimum->ptMinTrackSize.y,
            static_cast<LONG>(ScaleLogicalPixels(kMinimumWindowHeight, dpi)));
    }
    else if (message == WM_QUERYENDSESSION)
    {
        return TRUE;
    }
    else if (message == WM_ENDSESSION)
    {
        if (wParam != FALSE)
        {
            if (auto* self = reinterpret_cast<MainWindow*>(referenceData))
            {
                self->RequestSystemShutdown();
            }
        }
        return 0;
    }
    else if (message == WM_ACTIVATE || message == WM_SETFOCUS)
    {
        const bool active = message == WM_SETFOCUS || LOWORD(wParam) != WA_INACTIVE;
        winrt::weak_ref<MainWindow> lifetime;
        if (auto* self = reinterpret_cast<MainWindow*>(referenceData))
        {
            lifetime = self->get_weak();
        }
        const LRESULT result = DefSubclassProc(window, message, wParam, lParam);
        if (auto self = lifetime.get())
        {
            self->HandleNativeWindowActivation(active);
        }
        return result;
    }
    else if (message == WM_NCDESTROY)
    {
        static_cast<void>(
            RemoveWindowSubclass(window, MinimumWindowSizeSubclass, subclassId));
    }
    return DefSubclassProc(window, message, wParam, lParam);
}

} // namespace

using FrontendBridge = opa::windows::WindowsFrontendBridge;

MainWindow::MainWindow() : MainWindow(false, false)
{
}

MainWindow::MainWindow(const bool showCompatibilityAdvisory, const bool setupIntent)
    : MainWindow(showCompatibilityAdvisory, setupIntent, false)
{
}

MainWindow::MainWindow(
    const bool showCompatibilityAdvisory, const bool setupIntent,
    std::shared_ptr<opa::windows::WindowsApplicationRuntime> applicationRuntime)
    : MainWindow(showCompatibilityAdvisory, setupIntent, std::move(applicationRuntime),
                 {},
                 setupIntent ? opa::management::ManagementEntryIntent::SetupCommand
                             : opa::management::ManagementEntryIntent::GuiCommand)
{
}

MainWindow::MainWindow(
    const bool showCompatibilityAdvisory, const bool setupIntent,
    std::shared_ptr<opa::windows::WindowsApplicationRuntime> applicationRuntime,
    MainWindowActions actions, const opa::management::ManagementEntryIntent entryIntent)
    : MainWindow(showCompatibilityAdvisory, setupIntent, false)
{
    if (!applicationRuntime)
    {
        throw winrt::hresult_invalid_argument(
            L"The management window requires a WindowsApplicationRuntime.");
    }
    actions_ = std::move(actions);
    InitializeManagement(entryIntent, std::move(applicationRuntime));
}

MainWindow::MainWindow(const bool showCompatibilityAdvisory, const bool setupIntent,
                       const bool initializeManagement)
{
    if (initializeManagement)
    {
        throw winrt::hresult_invalid_argument(
            L"A shared WindowsApplicationRuntime is required for management.");
    }
    static_cast<void>(setupIntent);
    InitializeComponent();
    ConfigureWindowShell();
    WireShellEvents();
    WireManagementEvents();
    CompatibilityAdvisory().IsOpen(showCompatibilityAdvisory);
    DiagnosticsVersionValue().Text(DisplayVersion());
    ApplyResponsiveState(static_cast<double>(LogicalWindowWidth()));
}

MainWindow::~MainWindow()
{
    ShutdownManagement();
    if (windowHandle_ != nullptr)
    {
        const HWND window = static_cast<HWND>(windowHandle_);
        static_cast<void>(RemoveWindowSubclass(window, MinimumWindowSizeSubclass,
                                               reinterpret_cast<UINT_PTR>(this)));
        windowHandle_ = nullptr;
    }
}

void MainWindow::ConfigureWindowShell()
{
    ExtendsContentIntoTitleBar(true);
    SetTitleBar(AppTitleBar());
    AppWindow().Title(ResourceText(L"Window.Title"));

    const auto windowNative = this->try_as<::IWindowNative>();
    if (!windowNative)
    {
        return;
    }

    HWND window = nullptr;
    if (FAILED(windowNative->get_WindowHandle(&window)) || window == nullptr)
    {
        return;
    }
    windowHandle_ = window;
    static_cast<void>(SetWindowSubclass(window, MinimumWindowSizeSubclass,
                                        reinterpret_cast<UINT_PTR>(this),
                                        reinterpret_cast<DWORD_PTR>(this)));

    MONITORINFO monitorInfo{sizeof(MONITORINFO)};
    const HMONITOR monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    if (!GetMonitorInfoW(monitor, &monitorInfo))
    {
        return;
    }

    const UINT dpi = GetDpiForWindow(window);
    const int workWidth = monitorInfo.rcWork.right - monitorInfo.rcWork.left;
    const int workHeight = monitorInfo.rcWork.bottom - monitorInfo.rcWork.top;
    const int maximumTargetWidth = std::max(1, workWidth * 85 / 100);
    const int maximumTargetHeight = std::max(1, workHeight * 85 / 100);
    const int minimumTargetWidth =
        std::min(ScaleLogicalPixels(kMinimumWindowWidth, dpi), maximumTargetWidth);
    const int minimumTargetHeight =
        std::min(ScaleLogicalPixels(kMinimumWindowHeight, dpi), maximumTargetHeight);
    const int targetWidth = std::clamp(ScaleLogicalPixels(kDefaultWindowWidth, dpi),
                                       minimumTargetWidth, maximumTargetWidth);
    const int targetHeight = std::clamp(ScaleLogicalPixels(kDefaultWindowHeight, dpi),
                                        minimumTargetHeight, maximumTargetHeight);
    const int targetX = monitorInfo.rcWork.left + (workWidth - targetWidth) / 2;
    const int targetY = monitorInfo.rcWork.top + (workHeight - targetHeight) / 2;
    AppWindow().MoveAndResize({targetX, targetY, targetWidth, targetHeight});
}

void MainWindow::WireShellEvents()
{
    const auto lifetime = get_weak();

    sidebarCommitTimer_ = DispatcherQueue().CreateTimer();
    sidebarCommitTimer_.Interval(std::chrono::milliseconds(350));
    sidebarCommitTimer_.IsRepeating(false);
    sidebarCommitTimer_.Tick([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->CommitSidebarWidth();
        }
    });

    placementCommitTimer_ = DispatcherQueue().CreateTimer();
    placementCommitTimer_.Interval(std::chrono::milliseconds(500));
    placementCommitTimer_.IsRepeating(false);
    placementCommitTimer_.Tick([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->SaveWindowPlacement();
        }
    });
    AppWindow().Changed([lifetime](auto&&, const auto& event) {
        if (auto self = lifetime.get();
            self && !self->applyingWindowPlacement_ && self->frontendBridge_ &&
            (event.DidPositionChange() || event.DidSizeChange()))
        {
            RestartDispatcherTimer(self->placementCommitTimer_);
        }
    });

    RootLayout().SizeChanged([lifetime](auto&&, const auto& event) {
        if (auto self = lifetime.get())
        {
            self->ApplyResponsiveState(event.NewSize().Width);
            self->RefreshManagementSurface();
        }
    });

    NavigationSidebar().SelectionChanged([lifetime](auto&&, const auto& event) {
        if (auto self = lifetime.get())
        {
            if (self->applyingProjection_ || event.IsSettingsSelected())
            {
                return;
            }
            const auto selected = event.SelectedItem();
            if (selected == self->OverviewNavigationItem())
            {
                self->SelectDestination(
                    opa::management::ManagementDestination::Overview);
            }
            else if (selected == self->AutomaticUnlockNavigationItem())
            {
                self->SelectDestination(
                    opa::management::ManagementDestination::AutomaticUnlock);
            }
            else if (selected == self->ResidentModeNavigationItem())
            {
                self->SelectDestination(
                    opa::management::ManagementDestination::ResidentMode);
            }
            else if (selected == self->DiagnosticsNavigationItem())
            {
                self->SelectDestination(
                    opa::management::ManagementDestination::Diagnostics);
            }
        }
    });

    const auto wireAutomationSelection =
        [lifetime](const auto& item,
                   const opa::management::ManagementDestination destination) {
            static_cast<void>(item.RegisterPropertyChangedCallback(
                winrt::Microsoft::UI::Xaml::Controls::NavigationViewItemBase::
                    IsSelectedProperty(),
                [lifetime, destination](const auto& sender, const auto&) {
                    const auto navigationItem = sender.template try_as<
                        winrt::Microsoft::UI::Xaml::Controls::NavigationViewItemBase>();
                    if (navigationItem && navigationItem.IsSelected())
                    {
                        if (auto self = lifetime.get();
                            self && !self->applyingProjection_)
                        {
                            self->SelectDestination(destination);
                        }
                    }
                }));
        };
    wireAutomationSelection(OverviewNavigationItem(),
                            opa::management::ManagementDestination::Overview);
    wireAutomationSelection(AutomaticUnlockNavigationItem(),
                            opa::management::ManagementDestination::AutomaticUnlock);
    wireAutomationSelection(ResidentModeNavigationItem(),
                            opa::management::ManagementDestination::ResidentMode);
    wireAutomationSelection(DiagnosticsNavigationItem(),
                            opa::management::ManagementDestination::Diagnostics);

    AppTitleBar().PaneToggleRequested([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->ToggleSidebarPreference();
        }
    });

    SidebarWidthSlider().ValueChanged([lifetime](auto&&, const auto& event) {
        if (auto self = lifetime.get())
        {
            self->UpdateSidebarWidth(event.NewValue());
        }
    });
    SidebarWidthSlider().PointerReleased([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            StopDispatcherTimer(self->sidebarCommitTimer_);
            self->CommitSidebarWidth();
        }
    });
    SidebarWidthSlider().KeyUp([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            StopDispatcherTimer(self->sidebarCommitTimer_);
            self->CommitSidebarWidth();
        }
    });
    SidebarWidthSlider().LostFocus([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            StopDispatcherTimer(self->sidebarCommitTimer_);
            self->CommitSidebarWidth();
        }
    });

    SidebarResizeThumb().DragStarted([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            StopDispatcherTimer(self->sidebarCommitTimer_);
            self->sidebarDragStartWidth_ = self->SidebarWidthSlider().Value();
        }
    });
    SidebarResizeThumb().DragDelta([lifetime](auto&&, const auto& event) {
        if (auto self = lifetime.get())
        {
            self->sidebarDragStartWidth_ += event.HorizontalChange();
            self->UpdateSidebarWidth(self->sidebarDragStartWidth_);
        }
    });
    SidebarResizeThumb().DragCompleted([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            StopDispatcherTimer(self->sidebarCommitTimer_);
            self->CommitSidebarWidth();
        }
    });
}

void MainWindow::WireManagementEvents()
{
    const auto lifetime = get_weak();
    const auto updateDraft = [lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->UpdateDraftFromControls();
        }
    };

    PasswordInput().PasswordChanged(updateDraft);
    PasswordConfirmationInput().PasswordChanged(updateDraft);
    PasswordInput().Loaded([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->ApplyPendingPasswordFocus();
        }
    });
    const auto remaskPassword = [lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->RemaskPasswordFields();
        }
    };
    PasswordInput().LostFocus(remaskPassword);
    PasswordConfirmationInput().LostFocus(remaskPassword);
    LoginUnlockToggle().Toggled(updateDraft);
    ResidentStartupToggle().Toggled(updateDraft);
    LoginDelayInput().ValueChanged(updateDraft);
    UnlockTimeoutInput().ValueChanged(updateDraft);
    ClosePreferenceInput().SelectionChanged(updateDraft);

    OverviewPrimaryAction().Click([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->InvokeOverviewAction();
        }
    });
    OverviewRefreshButton().Click([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get(); self && self->frontendBridge_)
        {
            static_cast<void>(self->frontendBridge_->refresh());
        }
    });
    FirstConfigurationPasswordAction().Click([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->SelectDestination(ManagementDestination::AutomaticUnlock);
            static_cast<void>(self->DispatcherQueue().TryEnqueue([lifetime] {
                if (auto queued = lifetime.get())
                {
                    static_cast<void>(queued->PasswordInput().Focus(
                        winrt::Microsoft::UI::Xaml::FocusState::Programmatic));
                }
            }));
        }
    });
    LegacyImportButton().Click([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->ImportLegacySettings();
        }
    });
    FirstConfigurationLoginBehaviorAction().Click([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->SelectDestination(ManagementDestination::AutomaticUnlock);
            static_cast<void>(self->DispatcherQueue().TryEnqueue([lifetime] {
                if (auto queued = lifetime.get())
                {
                    static_cast<void>(queued->LoginUnlockToggle().Focus(
                        winrt::Microsoft::UI::Xaml::FocusState::Programmatic));
                }
            }));
        }
    });
    FirstConfigurationApplyAction().Click([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            if (self->firstConfigurationRepairStartup_)
            {
                self->RepairStartup();
            }
            else
            {
                self->SaveAndApplyDraft();
            }
        }
    });
    FirstConfigurationManualTestAction().Click([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->StartManualUnlockTest();
        }
    });

    ClearPasswordButton().Click([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->ConfirmClearPassword();
        }
    });
    ManualUnlockTestButton().Click([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->StartManualUnlockTest();
        }
    });
    CancelUnlockTestButton().Click([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get(); self && self->frontendBridge_)
        {
            self->frontendBridge_->cancelUnlock();
        }
    });
    SaveAndApplyButton().Click([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->SaveAndApplyDraft();
        }
    });
    DiscardDraftButton().Click([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->DiscardDraft();
        }
    });

    const auto repairStartup = [lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->RepairStartup();
        }
    };
    RepairStartupButton().Click(repairStartup);
    DiagnosticsRepairStartupButton().Click(repairStartup);

    const auto openStartupSettings = [lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->OpenStartupSettings();
        }
    };
    OpenStartupSettingsButton().Click(openStartupSettings);
    DiagnosticsOpenStartupSettingsButton().Click(openStartupSettings);

    CopyDiagnosticsButton().Click([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->CopyDiagnostics();
        }
    });
    OpenSettingsFolderButton().Click([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->OpenSettingsFolder();
        }
    });
    ReloadSettingsButton().Click([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->ConfirmReloadSettings();
        }
    });
    ResetSettingsButton().Click([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->ConfirmResetSettings();
        }
    });

    Activated([lifetime](auto&&, const auto& event) {
        if (event.WindowActivationState() ==
            winrt::Microsoft::UI::Xaml::WindowActivationState::Deactivated)
        {
            if (auto self = lifetime.get())
            {
                self->RemaskPasswordFields();
            }
        }
    });

    savedFeedbackTimer_ = DispatcherQueue().CreateTimer();
    savedFeedbackTimer_.Interval(std::chrono::seconds(3));
    savedFeedbackTimer_.IsRepeating(false);
    savedFeedbackTimer_.Tick([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get(); self && self->frontendBridge_)
        {
            self->frontendBridge_->acknowledgeSaved();
        }
    });
}

void MainWindow::InitializeManagement(
    const opa::management::ManagementEntryIntent entryIntent,
    std::shared_ptr<opa::windows::WindowsApplicationRuntime> applicationRuntime)
{
    const auto lifetime = get_weak();
    AppWindow().Closing([lifetime](auto&&, const auto& event) {
        if (auto self = lifetime.get(); self && !self->allowClose_)
        {
            event.Cancel(true);
            self->RequestWindowClose(false);
        }
    });
    Closed([lifetime](auto&&, auto&&) {
        if (auto self = lifetime.get())
        {
            self->RemaskPasswordFields();
            StopDispatcherTimer(self->sidebarCommitTimer_);
            StopDispatcherTimer(self->savedFeedbackTimer_);
            StopDispatcherTimer(self->probeRefreshTimer_);
            StopDispatcherTimer(self->placementCommitTimer_);
            self->ShutdownManagement();
            const std::function<void()> windowClosed =
                std::move(self->actions_.windowClosed);
            self->actions_ = {};
            if (windowClosed)
            {
                windowClosed();
            }
        }
    });

    try
    {
        frontendBridge_ =
            std::make_shared<FrontendBridge>(std::move(applicationRuntime));
        frontendBridge_->connect(
            [lifetime](std::optional<opa::management::ManagementEffect> effect) {
                if (auto self = lifetime.get())
                {
                    self->HandleManagementEffect(std::move(effect));
                }
            });
        frontendBridge_->loadAndStart(entryIntent);
        RestoreWindowPlacement();
        probeRefreshTimer_ = DispatcherQueue().CreateTimer();
        probeRefreshTimer_.Interval(std::chrono::seconds(2));
        probeRefreshTimer_.IsRepeating(true);
        probeRefreshTimer_.Tick([lifetime](auto&&, auto&&) {
            if (auto self = lifetime.get();
                self && self->frontendBridge_ && self->windowHandle_ != nullptr)
            {
                const HWND window = static_cast<HWND>(self->windowHandle_);
                if (IsWindowVisible(window) && !IsIconic(window))
                {
                    static_cast<void>(self->frontendBridge_->startProbe());
                }
            }
        });
        probeRefreshTimer_.Start();
    }
    catch (...)
    {
        frontendBridge_.reset();
    }
}

void MainWindow::HandleManagementEffect(
    std::optional<opa::management::ManagementEffect> effect) noexcept
{
    try
    {
        if (effect)
        {
            if (const auto* unlock =
                    std::get_if<opa::management::UnlockCompletedEffect>(&*effect))
            {
                unlockFeedback_ =
                    unlock->result
                        ? winrt::hstring{UnlockOutcomeText(*unlock->result)}
                        : winrt::hstring{ErrorText(unlock->result.error().code)};
                RemaskPasswordFields();
            }
        }
        RefreshManagementSurface();
    }
    catch (...)
    {
    }
}

void MainWindow::ShutdownManagement() noexcept
{
    if (const std::shared_ptr<FrontendBridge> bridge = frontendBridge_)
    {
        bridge->disconnect();
    }
    frontendBridge_.reset();
}

void MainWindow::RequestDirectQuit() noexcept
{
    RequestWindowClose(true);
}

void MainWindow::HandleNativeWindowActivation(const bool active) noexcept
{
    windowActive_ = active;
    if (active)
    {
        ApplyPendingPasswordFocus();
    }
    else
    {
        RemaskPasswordFields();
    }
}

void MainWindow::RequestSystemShutdown() noexcept
{
    if (allowClose_)
    {
        return;
    }
    allowClose_ = true;
    closeFlowRunning_ = false;
    closePending_ = false;
    directQuitRequested_ = true;
    RemaskPasswordFields();
    if (actions_.beginApplicationShutdown)
    {
        try
        {
            actions_.beginApplicationShutdown();
        }
        catch (...)
        {
        }
    }
}

void MainWindow::CloseForApplicationShutdown() noexcept
{
    if (allowClose_)
    {
        try
        {
            Close();
        }
        catch (...)
        {
        }
        return;
    }

    allowClose_ = true;
    closeFlowRunning_ = false;
    closePending_ = false;
    directQuitRequested_ = true;
    RemaskPasswordFields();
    try
    {
        Close();
    }
    catch (...)
    {
    }
}

void MainWindow::RequestWindowClose(const bool directQuit) noexcept
{
    if (allowClose_)
    {
        return;
    }
    directQuitRequested_ = directQuitRequested_ || directQuit;
    if (closeFlowRunning_)
    {
        return;
    }
    if (dialogOpen_)
    {
        closePending_ = true;
        return;
    }
    closePending_ = false;
    RunCloseFlow();
}

winrt::fire_and_forget MainWindow::RunCloseFlow()
{
    const auto lifetime = get_strong();
    if (closeFlowRunning_ || allowClose_ || !frontendBridge_)
    {
        co_return;
    }

    closeFlowRunning_ = true;
    try
    {
        UpdateDraftFromControls();
        RemaskPasswordFields();
        auto view = frontendBridge_->viewState(LogicalWindowWidth());
        if (view.dirty)
        {
            winrt::Microsoft::UI::Xaml::Controls::ContentDialog dialog;
            dialog.XamlRoot(DialogHost().XamlRoot());
            dialog.Title(winrt::box_value(ResourceText(L"Dialog.CloseDirty.Title")));
            dialog.Content(winrt::box_value(
                view.draftValid ? ResourceText(L"Dialog.CloseDirty.ValidContent")
                                : ResourceText(L"Dialog.CloseDirty.InvalidContent")));
            dialog.PrimaryButtonText(ResourceText(L"Dialog.CloseDirty.Save"));
            dialog.SecondaryButtonText(ResourceText(L"Dialog.CloseDirty.Discard"));
            dialog.CloseButtonText(ResourceText(L"Dialog.CloseDirty.Cancel"));
            dialog.IsPrimaryButtonEnabled(view.draftValid);
            dialog.DefaultButton(
                winrt::Microsoft::UI::Xaml::Controls::ContentDialogButton::Close);
            dialogOpen_ = true;
            const auto result = co_await dialog.ShowAsync();
            dialogOpen_ = false;

            if (result ==
                winrt::Microsoft::UI::Xaml::Controls::ContentDialogResult::Primary)
            {
                if (!SaveAndApplyDraft())
                {
                    closeFlowRunning_ = false;
                    directQuitRequested_ = false;
                    co_return;
                }
            }
            else if (result == winrt::Microsoft::UI::Xaml::Controls::
                                   ContentDialogResult::Secondary)
            {
                DiscardDraft();
            }
            else
            {
                closeFlowRunning_ = false;
                directQuitRequested_ = false;
                co_return;
            }
        }

        if (directQuitRequested_)
        {
            static_cast<void>(frontendBridge_->decideClose(true, std::nullopt, false));
            CompleteWindowClose(opa::management::CloseDisposition::Exit);
            co_return;
        }

        opa::management::CloseDecision decision =
            frontendBridge_->decideClose(false, std::nullopt, false);
        if (decision.disposition == opa::management::CloseDisposition::Ask)
        {
            winrt::Microsoft::UI::Xaml::Controls::StackPanel content;
            content.Spacing(12.0);
            winrt::Microsoft::UI::Xaml::Controls::TextBlock message;
            message.Text(ResourceText(L"Dialog.CloseResident.Message"));
            message.TextWrapping(winrt::Microsoft::UI::Xaml::TextWrapping::Wrap);
            content.Children().Append(message);

            winrt::Microsoft::UI::Xaml::Controls::CheckBox remember;
            remember.Content(
                winrt::box_value(ResourceText(L"Dialog.CloseResident.Remember")));
            view = frontendBridge_->viewState(LogicalWindowWidth());
            remember.Visibility(VisibleIf(view.settingsUsable));
            content.Children().Append(remember);

            winrt::Microsoft::UI::Xaml::Controls::ContentDialog dialog;
            dialog.XamlRoot(DialogHost().XamlRoot());
            dialog.Title(winrt::box_value(ResourceText(L"Dialog.CloseResident.Title")));
            dialog.Content(content);
            dialog.PrimaryButtonText(ResourceText(L"Dialog.CloseResident.Resident"));
            dialog.SecondaryButtonText(ResourceText(L"Dialog.CloseResident.Exit"));
            dialog.CloseButtonText(ResourceText(L"Dialog.CloseResident.Cancel"));
            dialog.DefaultButton(
                winrt::Microsoft::UI::Xaml::Controls::ContentDialogButton::Close);
            dialogOpen_ = true;
            const auto result = co_await dialog.ShowAsync();
            dialogOpen_ = false;

            if (directQuitRequested_)
            {
                static_cast<void>(
                    frontendBridge_->decideClose(true, std::nullopt, false));
                CompleteWindowClose(opa::management::CloseDisposition::Exit);
                co_return;
            }
            if (result ==
                winrt::Microsoft::UI::Xaml::Controls::ContentDialogResult::None)
            {
                closeFlowRunning_ = false;
                directQuitRequested_ = false;
                co_return;
            }

            const opa::domain::ClosePreference selected =
                result == winrt::Microsoft::UI::Xaml::Controls::ContentDialogResult::
                              Primary
                    ? opa::domain::ClosePreference::Resident
                    : opa::domain::ClosePreference::Exit;
            const auto checked = remember.IsChecked();
            const bool rememberSelection =
                view.settingsUsable && checked && checked.Value();
            decision = frontendBridge_->decideClose(false, selected, rememberSelection);
        }

        if (decision.rememberError)
        {
            ShellNotice().Severity(
                winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Warning);
            ShellNotice().Title(ResourceText(L"Notice.ClosePreferenceFailure.Title"));
            ShellNotice().Message(ErrorText(decision.rememberError->code));
            ShellNotice().IsOpen(true);
        }
        CompleteWindowClose(decision.disposition);
    }
    catch (...)
    {
        dialogOpen_ = false;
        closeFlowRunning_ = false;
        closePending_ = false;
        directQuitRequested_ = false;
    }
}

void MainWindow::ResumePendingCloseRequest() noexcept
{
    if (!closePending_ || dialogOpen_ || closeFlowRunning_ || allowClose_)
    {
        return;
    }
    closePending_ = false;
    const bool directQuit = directQuitRequested_;
    const auto lifetime = get_weak();
    static_cast<void>(DispatcherQueue().TryEnqueue([lifetime, directQuit] {
        if (auto self = lifetime.get())
        {
            self->RequestWindowClose(directQuit);
        }
    }));
}

void MainWindow::CompleteWindowClose(
    const opa::management::CloseDisposition disposition) noexcept
{
    SaveWindowPlacement();
    if (disposition == opa::management::CloseDisposition::Resident)
    {
        bool residentReady = false;
        try
        {
            residentReady = actions_.enterResidentMode && actions_.enterResidentMode();
        }
        catch (...)
        {
        }
        if (!residentReady)
        {
            try
            {
                ShellNotice().Severity(
                    winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
                ShellNotice().Title(ResourceText(L"Notice.ResidentUnavailable.Title"));
                ShellNotice().Message(
                    ResourceText(L"Notice.ResidentUnavailable.Message"));
                ShellNotice().IsOpen(true);
            }
            catch (...)
            {
            }
            closeFlowRunning_ = false;
            directQuitRequested_ = false;
            return;
        }
        closeFlowRunning_ = false;
        closePending_ = false;
        directQuitRequested_ = false;
        try
        {
            AppWindow().Hide();
        }
        catch (...)
        {
        }
        return;
    }

    allowClose_ = true;
    closeFlowRunning_ = false;
    if (actions_.beginApplicationShutdown)
    {
        try
        {
            actions_.beginApplicationShutdown();
        }
        catch (...)
        {
            allowClose_ = false;
            directQuitRequested_ = false;
        }
    }
    else
    {
        try
        {
            Close();
        }
        catch (...)
        {
            allowClose_ = false;
            directQuitRequested_ = false;
        }
    }
}

void MainWindow::RestoreWindowPlacement() noexcept
{
    if (!frontendBridge_ || windowHandle_ == nullptr)
    {
        return;
    }
    try
    {
        const HWND window = static_cast<HWND>(windowHandle_);
        const opa::domain::WindowPlacement saved = frontendBridge_->windowPlacement();
        HMONITOR monitor = nullptr;
        if (saved.valid)
        {
            const RECT savedBounds{saved.x, saved.y, saved.x + saved.width,
                                   saved.y + saved.height};
            monitor = MonitorFromRect(&savedBounds, MONITOR_DEFAULTTONEAREST);
        }
        else
        {
            monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
        }

        MONITORINFO monitorInfo{sizeof(MONITORINFO)};
        if (monitor == nullptr || !GetMonitorInfoW(monitor, &monitorInfo))
        {
            return;
        }

        applyingWindowPlacement_ = true;
        static_cast<void>(SetWindowPos(window, nullptr, monitorInfo.rcWork.left,
                                       monitorInfo.rcWork.top, 0, 0,
                                       SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE));
        const UINT dpi = GetDpiForWindow(window);
        const opa::windows::WindowWorkArea workArea{
            monitorInfo.rcWork.left, monitorInfo.rcWork.top,
            monitorInfo.rcWork.right - monitorInfo.rcWork.left,
            monitorInfo.rcWork.bottom - monitorInfo.rcWork.top, dpi};
        const opa::domain::WindowPlacement resolved =
            opa::windows::ResolveWindowPlacement(saved, workArea);
        if (resolved.valid)
        {
            AppWindow().MoveAndResize(
                {resolved.x, resolved.y, resolved.width, resolved.height});
            frontendBridge_->updateWindowPlacement(resolved);
        }
        applyingWindowPlacement_ = false;
    }
    catch (...)
    {
        applyingWindowPlacement_ = false;
    }
}

void MainWindow::CaptureWindowPlacement() noexcept
{
    if (!frontendBridge_ || windowHandle_ == nullptr)
    {
        return;
    }
    const HWND window = static_cast<HWND>(windowHandle_);
    if (IsIconic(window) || IsZoomed(window))
    {
        return;
    }
    RECT bounds{};
    if (!GetWindowRect(window, &bounds) || bounds.right <= bounds.left ||
        bounds.bottom <= bounds.top)
    {
        return;
    }
    frontendBridge_->updateWindowPlacement(
        {true, bounds.left, bounds.top, bounds.right - bounds.left,
         bounds.bottom - bounds.top, GetDpiForWindow(window)});
}

void MainWindow::SaveWindowPlacement() noexcept
{
    if (!frontendBridge_)
    {
        return;
    }
    try
    {
        if (placementCommitTimer_)
        {
            placementCommitTimer_.Stop();
        }
        CaptureWindowPlacement();
        if (!frontendBridge_->saveCurrentPresentationSettings())
        {
            ShellNotice().Severity(
                winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Warning);
            ShellNotice().Title(ResourceText(L"Notice.WindowPlacement.Title"));
            ShellNotice().Message(ResourceText(L"Notice.WindowPlacement.Message"));
            ShellNotice().IsOpen(true);
        }
    }
    catch (...)
    {
    }
}

void MainWindow::RefreshManagementSurface() noexcept
{
    if (!frontendBridge_ || applyingProjection_)
    {
        return;
    }

    applyingProjection_ = true;
    try
    {
        const FrontendBridge::SurfaceSnapshot state =
            frontendBridge_->surfaceState(LogicalWindowWidth());
        const opa::management::ManagementViewState& view = state.view;
        const opa::domain::SidebarPresentationState& sidebar =
            view.presentation.sidebar;

        NavigationSidebar().OpenPaneLength(
            static_cast<double>(sidebar.effectiveExpandedWidth));
        NavigationSidebar().PaneDisplayMode(
            sidebar.effectiveForm == opa::domain::SidebarForm::Expanded
                ? winrt::Microsoft::UI::Xaml::Controls::NavigationViewPaneDisplayMode::
                      Left
                : winrt::Microsoft::UI::Xaml::Controls::NavigationViewPaneDisplayMode::
                      LeftCompact);
        NavigationSidebar().IsPaneOpen(sidebar.effectiveForm ==
                                       opa::domain::SidebarForm::Expanded);
        SidebarWidthSlider().Value(static_cast<double>(sidebar.effectiveExpandedWidth));
        SidebarWidthSlider().Visibility(
            sidebar.effectiveForm == opa::domain::SidebarForm::Expanded
                ? winrt::Microsoft::UI::Xaml::Visibility::Visible
                : winrt::Microsoft::UI::Xaml::Visibility::Collapsed);
        SidebarResizeThumb().Visibility(
            sidebar.effectiveForm == opa::domain::SidebarForm::Expanded
                ? winrt::Microsoft::UI::Xaml::Visibility::Visible
                : winrt::Microsoft::UI::Xaml::Visibility::Collapsed);
        SidebarResizeThumb().Margin(winrt::Microsoft::UI::Xaml::Thickness{
            static_cast<double>(sidebar.effectiveWidth) - 4.0, 0.0, 0.0, 0.0});

        ApplyDestination(view.presentation.destination);

        if (projectDraftInputs_)
        {
            std::wstring password;
            if (!opa::windows::Utf8ToWide(frontendBridge_->credentialForEditing(),
                                          password))
            {
                password.clear();
                passwordInputValid_ = false;
            }
            PasswordInput().Password(password);
            PasswordConfirmationInput().Password(password);
            LoginUnlockToggle().IsOn(state.draftLoginUnlock);
            ResidentStartupToggle().IsOn(state.draftResidentStartup);
            LoginDelayInput().Value(static_cast<double>(state.draftLoginDelaySeconds));
            UnlockTimeoutInput().Value(
                static_cast<double>(state.draftUnlockTimeoutSeconds));
            ClosePreferenceInput().SelectedIndex(
                state.draftClosePreference == opa::domain::ClosePreference::Exit ? 1
                : state.draftClosePreference == opa::domain::ClosePreference::Resident
                    ? 2
                    : 0);
            passwordConfirmationMatches_ = true;
            loginDelayInputValid_ = true;
            unlockTimeoutInputValid_ = true;
            projectDraftInputs_ = false;
        }
        LoginDelayInput().IsEnabled(state.draftLoginUnlock);

        PasswordValidationError().Visibility(
            VisibleIf(!passwordInputValid_ || !state.draftValidation.passwordValid));
        PasswordValidationError().Text(
            passwordInputValid_ ? ResourceText(L"Validation.PasswordTooLong")
                                : ResourceText(L"Validation.PasswordCharacters"));
        PasswordConfirmationValidationError().Visibility(
            VisibleIf(!passwordConfirmationMatches_));
        LoginUnlockValidationError().Visibility(
            VisibleIf(!state.draftValidation.loginUnlockPasswordPresent));
        LoginDelayValidationError().Visibility(VisibleIf(
            !loginDelayInputValid_ || !state.draftValidation.loginDelayValid));
        UnlockTimeoutValidationError().Visibility(VisibleIf(
            !unlockTimeoutInputValid_ || !state.draftValidation.unlockTimeoutValid));

        const opa::management::ManagementPresentation& presentation = view.presentation;
        OverviewSummaryTitle().Text(OverviewTitle(presentation.overview));
        DestinationStatus().Text(OverviewBody(presentation.overview));
        overviewAction_ = presentation.contextualAction;
        const bool hasOverviewAction =
            !view.dirty && presentation.contextualAction != PresentationAction::None;
        OverviewPrimaryAction().Visibility(VisibleIf(hasOverviewAction));
        OverviewPrimaryAction().Content(
            winrt::box_value(ActionText(presentation.contextualAction)));
        winrt::Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(
            OverviewPrimaryAction(), ActionText(presentation.contextualAction));
        OverviewPrimaryAction().IsEnabled(hasOverviewAction &&
                                          presentation.contextualActionEnabled);

        const auto& first = presentation.firstConfiguration;
        OverviewFirstConfigurationRegion().Visibility(VisibleIf(first.active));
        FirstConfigurationPasswordStatus().Text(
            first.passwordReady ? ResourceText(L"First.PasswordSaved")
                                : ResourceText(L"First.PasswordMissing"));
        FirstConfigurationLoginBehaviorStatus().Text(
            state.draftLoginUnlock && state.draftResidentStartup
                ? ResourceText(L"First.LoginAndResidentSelected")
            : state.draftLoginUnlock     ? ResourceText(L"First.LoginSelected")
            : state.draftResidentStartup ? ResourceText(L"First.ResidentSelected")
                                         : ResourceText(L"First.NeitherSelected"));
        const bool firstConfigurationStartupDrift =
            view.startupInspected && view.startupAvailable && !state.startup.matches;
        FirstConfigurationApplyStatus().Text(
            view.dirty                       ? ResourceText(L"First.ApplyDirty")
            : !view.startupInspected         ? ResourceText(L"First.ApplyNotInspected")
            : !view.startupAvailable         ? ResourceText(L"First.ApplyUnavailable")
            : firstConfigurationStartupDrift ? ResourceText(L"First.ApplyNeedsRepair")
                                             : ResourceText(L"First.ApplyConsistent"));
        if (view.unlockCancelling)
        {
            FirstConfigurationManualTestStatus().Text(
                ResourceText(L"First.ManualCancelling"));
        }
        else if (view.unlockRunning)
        {
            FirstConfigurationManualTestStatus().Text(
                ResourceText(L"First.ManualRunning"));
        }
        else if (!unlockFeedback_.empty())
        {
            FirstConfigurationManualTestStatus().Text(unlockFeedback_);
        }
        else if (state.lastUnlockOutcome)
        {
            FirstConfigurationManualTestStatus().Text(
                UnlockOutcomeText(*state.lastUnlockOutcome));
        }
        else
        {
            FirstConfigurationManualTestStatus().Text(
                first.manualTestAvailable ? ResourceText(L"First.ManualAvailable")
                                          : ResourceText(L"First.ManualSaveFirst"));
        }
        FirstConfigurationPasswordAction().IsEnabled(!view.unlockRunning);
        FirstConfigurationLoginBehaviorAction().IsEnabled(!view.unlockRunning);
        firstConfigurationRepairStartup_ =
            !view.dirty && firstConfigurationStartupDrift;
        FirstConfigurationApplyAction().Content(winrt::box_value(
            firstConfigurationRepairStartup_ ? ResourceText(L"Action.RepairStartup")
                                             : ResourceText(L"Action.SaveAndApply")));
        FirstConfigurationApplyAction().Visibility(
            VisibleIf(view.dirty || firstConfigurationStartupDrift));
        FirstConfigurationApplyAction().IsEnabled(
            !view.unlockRunning &&
            (firstConfigurationRepairStartup_ || view.draftValid));
        FirstConfigurationManualTestAction().IsEnabled(first.manualTestAvailable);

        if (view.probeRunning)
        {
            OverviewOnePasswordStatus().Text(ResourceText(L"OverviewProbe.Running"));
        }
        else if (presentation.currentStateFailed)
        {
            OverviewOnePasswordStatus().Text(ResourceText(L"OverviewProbe.Failed"));
        }
        else if (state.lastObservation)
        {
            OverviewOnePasswordStatus().Text(ObservationText(*state.lastObservation));
        }
        else
        {
            OverviewOnePasswordStatus().Text(ResourceText(L"OverviewProbe.NotChecked"));
        }

        if (state.savedLoginUnlock && state.savedResidentStartup)
        {
            OverviewLoginBehaviorStatus().Text(
                ResourceText(L"LoginBehavior.BothEnabled"));
        }
        else if (state.savedLoginUnlock)
        {
            OverviewLoginBehaviorStatus().Text(
                ResourceText(L"LoginBehavior.LoginOnly"));
        }
        else if (state.savedResidentStartup)
        {
            OverviewLoginBehaviorStatus().Text(
                ResourceText(L"LoginBehavior.ResidentOnly"));
        }
        else
        {
            OverviewLoginBehaviorStatus().Text(ResourceText(L"LoginBehavior.Neither"));
        }
        OverviewCredentialStatus().Text(
            view.savedCredentialPresent ? ResourceText(L"CredentialStatus.Saved")
                                        : ResourceText(L"CredentialStatus.Missing"));
        OverviewLastResultText().Text(state.lastResultError
                                          ? ResourceText(L"LastResult.Unavailable")
                                          : LastResultText(state.lastResult));
        OverviewLastResultTime().Text(ResourceText(L"LastResult.TimePlaceholder"));
        OverviewLastResultTime().Visibility(VisibleIf(state.lastResult.empty()));
        OverviewRefreshButton().IsEnabled(!view.probeRunning && !view.unlockRunning);

        ManualUnlockTestButton().IsEnabled(
            view.settingsUsable && view.settingsExist && view.savedCredentialPresent &&
            !view.dirty && !view.unlockRunning && !view.unlockCancelling);
        CancelUnlockTestButton().Visibility(
            VisibleIf(view.unlockRunning || view.unlockCancelling));
        CancelUnlockTestButton().IsEnabled(view.unlockRunning &&
                                           !view.unlockCancelling);
        UnlockTestProgress().Visibility(
            VisibleIf(view.unlockRunning || view.unlockCancelling));
        UnlockTestProgress().IsActive(view.unlockRunning);
        if (view.unlockCancelling)
        {
            UnlockTestStatus().Text(ResourceText(L"ManualTest.Cancelling"));
        }
        else if (view.unlockRunning)
        {
            UnlockTestStatus().Text(ResourceText(L"ManualTest.Running"));
        }
        else if (!unlockFeedback_.empty())
        {
            UnlockTestStatus().Text(unlockFeedback_);
        }
        else if (state.lastUnlockOutcome)
        {
            UnlockTestStatus().Text(UnlockOutcomeText(*state.lastUnlockOutcome));
        }
        else
        {
            UnlockTestStatus().Text(ResourceText(L"ManualTest.NotRun"));
        }

        const bool desiredStartup =
            state.draftLoginUnlock || state.draftResidentStartup;
        StartupDesiredState().Text(desiredStartup
                                       ? ResourceText(L"Startup.DesiredEnabled")
                                       : ResourceText(L"Startup.DesiredDisabled"));
        if (!view.startupInspected)
        {
            StartupActualState().Text(ResourceText(L"Startup.ActualNotChecked"));
        }
        else if (!view.startupAvailable)
        {
            StartupActualState().Text(ResourceText(L"Startup.ActualFailed"));
        }
        else
        {
            StartupActualState().Text(state.startup.present
                                          ? ResourceText(L"Startup.ActualPresent")
                                          : ResourceText(L"Startup.ActualAbsent"));
        }
        const bool startupDrift =
            view.startupInspected && view.startupAvailable && !state.startup.matches;
        StartupDriftNotice().IsOpen(startupDrift);
        const bool canRepairStartup =
            startupDrift && !view.dirty && !view.unlockRunning;
        RepairStartupButton().IsEnabled(canRepairStartup);
        DiagnosticsRepairStartupButton().IsEnabled(canRepairStartup);
        StartupRepairProgress().Visibility(VisibleIf(false));
        StartupRepairProgress().IsActive(false);
        StartupRepairStatus().Text(
            startupRepairFeedback_.empty()
                ? (startupDrift ? ResourceText(L"StartupRepair.CanRepair")
                                : ResourceText(L"StartupRepair.NotNeeded"))
                : startupRepairFeedback_);

        DiagnosticsStartupStatus().Text(
            !view.startupInspected   ? ResourceText(L"Diagnostics.StartupNotChecked")
            : !view.startupAvailable ? ResourceText(L"Diagnostics.StartupFailed")
            : state.startup.matches  ? ResourceText(L"Diagnostics.StartupConsistent")
                                     : ResourceText(L"Diagnostics.StartupDrift"));
        DiagnosticsStartupDetail().Text(
            !view.startupInspected
                ? ResourceText(L"Diagnostics.ActualUnknownNotChecked")
            : !view.startupAvailable ? ResourceText(L"Diagnostics.ActualUnknownFailed")
            : state.startup.present  ? ResourceText(L"Diagnostics.ActualPresent")
                                     : ResourceText(L"Diagnostics.ActualAbsent"));

        const std::wstring settingsState =
            !view.settingsUsable ? ResourceString(L"State.SettingsUnavailable")
            : view.settingsExist ? ResourceString(L"State.SettingsLoaded")
                                 : ResourceString(L"State.SettingsMissing");
        const std::wstring credentialState =
            view.savedCredentialPresent ? ResourceString(L"State.CredentialSaved")
                                        : ResourceString(L"State.CredentialMissing");
        const winrt::hstring currentState =
            presentation.currentStateFailed ? ResourceText(L"State.CurrentFailed")
            : state.lastObservation         ? ObservationText(*state.lastObservation)
                                            : ResourceText(L"State.CurrentNotChecked");
        std::wstring summary = ResourceString(L"Summary.SettingsLabel");
        summary.append(settingsState);
        summary.append(ResourceString(L"Summary.CredentialLabel"));
        summary.append(credentialState);
        summary.append(ResourceString(L"Summary.OnePasswordLabel"));
        summary.append(std::wstring(currentState.c_str()));
        summary.append(ResourceString(L"Summary.StartupLabel"));
        summary.append(
            view.startupInspected
                ? (view.startupAvailable
                       ? (state.startup.matches ? ResourceString(L"Summary.Consistent")
                                                : ResourceString(L"Summary.Drift"))
                       : ResourceString(L"Summary.Failed"))
                : ResourceString(L"Summary.NotChecked"));
        summary.append(ResourceString(L"Summary.LastResultLabel"));
        summary.append(state.lastResultError
                           ? ResourceString(L"Summary.Unavailable")
                           : std::wstring(LastResultText(state.lastResult).c_str()));
        DiagnosticsSummary().Text(summary);

        opa::domain::UnlockDiagnostics diagnostics;
        if (state.lastObservation)
        {
            diagnostics = state.lastObservation->diagnostics;
        }
        std::wostringstream raw;
        raw << L"verified_process_count=" << diagnostics.verifiedProcessCount
            << L"\r\nvisible_window_count=" << diagnostics.visibleWindowCount
            << L"\r\nraw_password_element_count=" << diagnostics.rawPasswordElementCount
            << L"\r\ncompatible_target_count=" << diagnostics.compatibleTargetCount
            << L"\r\nsupported_lock_window_count="
            << diagnostics.supportedLockWindowCount
            << L"\r\nknown_unlocked_window_count="
            << diagnostics.knownUnlockedWindowCount << L"\r\nsubmit_element_count="
            << diagnostics.submitElementCount << L"\r\nlast_result_code="
            << ToDisplayText(state.lastResult).c_str();
        RawDiagnosticsText().Text(raw.str());
        SettingsFilePath().Text(opa::windows::SettingsPath().wstring());
        LastResultFilePath().Text(opa::windows::StatusPath().wstring());
        CopyDiagnosticsButton().IsEnabled(true);
        ReloadSettingsButton().IsEnabled(!view.unlockRunning);
        ResetSettingsButton().IsEnabled(!view.unlockRunning);

        const bool showDraftActions =
            view.draftPhase == opa::management::DraftPhase::Dirty ||
            view.draftPhase == opa::management::DraftPhase::Invalid ||
            view.draftPhase == opa::management::DraftPhase::Saving;
        switch (view.draftPhase)
        {
        case opa::management::DraftPhase::Clean:
            DraftStatusTitle().Text(ResourceText(L"Draft.CleanTitle"));
            DraftStatusDetail().Text(ResourceText(L"Draft.CleanDetail"));
            break;
        case opa::management::DraftPhase::Dirty:
            DraftStatusTitle().Text(ResourceText(L"Draft.DirtyTitle"));
            DraftStatusDetail().Text(ResourceText(L"Draft.DirtyDetail"));
            break;
        case opa::management::DraftPhase::Invalid:
            DraftStatusTitle().Text(ResourceText(L"Draft.InvalidTitle"));
            DraftStatusDetail().Text(ResourceText(L"Draft.InvalidDetail"));
            break;
        case opa::management::DraftPhase::Saving:
            DraftStatusTitle().Text(ResourceText(L"Draft.SavingTitle"));
            DraftStatusDetail().Text(ResourceText(L"Draft.SavingDetail"));
            break;
        case opa::management::DraftPhase::Saved:
            DraftStatusTitle().Text(ResourceText(L"Draft.SavedTitle"));
            DraftStatusDetail().Text(ResourceText(L"Draft.SavedDetail"));
            break;
        }
        DraftProgressRing().Visibility(
            VisibleIf(view.draftPhase == opa::management::DraftPhase::Saving));
        DraftProgressRing().IsActive(view.draftPhase ==
                                     opa::management::DraftPhase::Saving);
        SaveAndApplyButton().Visibility(VisibleIf(showDraftActions));
        DiscardDraftButton().Visibility(VisibleIf(showDraftActions));
        SaveAndApplyButton().IsEnabled(
            view.draftValid && view.draftPhase != opa::management::DraftPhase::Saving &&
            !view.unlockRunning);
        DiscardDraftButton().IsEnabled(view.draftPhase !=
                                           opa::management::DraftPhase::Saving &&
                                       !view.unlockRunning);

        const bool focusPassword = frontendBridge_->consumeFocusPasswordRequest();
        if (focusPassword)
        {
            passwordFocusPending_ = true;
            ApplyPendingPasswordFocus();
        }
    }
    catch (...)
    {
    }
    applyingProjection_ = false;
}

void MainWindow::ApplyPendingPasswordFocus() noexcept
{
    const HWND window = static_cast<HWND>(windowHandle_);
    if (!windowActive_ || !passwordFocusPending_ || window == nullptr)
    {
        return;
    }

    const auto lifetime = get_weak();
    static_cast<void>(DispatcherQueue().TryEnqueue([lifetime] {
        if (auto self = lifetime.get();
            self && self->windowActive_ && self->passwordFocusPending_)
        {
            try
            {
                const HWND window = static_cast<HWND>(self->windowHandle_);
                const bool focused =
                    window != nullptr && GetForegroundWindow() == window &&
                    self->PasswordInput().Focus(
                        winrt::Microsoft::UI::Xaml::FocusState::Programmatic);
                if (focused)
                {
                    self->passwordFocusPending_ = false;
                }
            }
            catch (...)
            {
            }
        }
    }));
}

void MainWindow::ApplyDestination(
    const opa::management::ManagementDestination destination)
{
    const bool changed =
        !presentedDestination_ || *presentedDestination_ != destination;
    if (changed)
    {
        PageSurface().Opacity(UseShellTransitions() ? 0.82 : 1.0);
        if (presentedDestination_)
        {
            const auto focused =
                winrt::Microsoft::UI::Xaml::Input::FocusManager::GetFocusedElement(
                    DialogHost().XamlRoot())
                    .try_as<winrt::Microsoft::UI::Xaml::Controls::Control>();
            if (focused)
            {
                pageFocus_[DestinationIndex(*presentedDestination_)] = focused;
            }
        }
    }

    winrt::Microsoft::UI::Xaml::Controls::NavigationViewItem selected{nullptr};
    switch (destination)
    {
    case opa::management::ManagementDestination::Overview:
        selected = OverviewNavigationItem();
        break;
    case opa::management::ManagementDestination::AutomaticUnlock:
        selected = AutomaticUnlockNavigationItem();
        break;
    case opa::management::ManagementDestination::ResidentMode:
        selected = ResidentModeNavigationItem();
        break;
    case opa::management::ManagementDestination::Diagnostics:
        selected = DiagnosticsNavigationItem();
        break;
    }

    NavigationSidebar().SelectedItem(selected);
    OverviewPage().Visibility(
        VisibleIf(destination == ManagementDestination::Overview));
    AutomaticUnlockPage().Visibility(
        VisibleIf(destination == ManagementDestination::AutomaticUnlock));
    ResidentModePage().Visibility(
        VisibleIf(destination == ManagementDestination::ResidentMode));
    DiagnosticsPage().Visibility(
        VisibleIf(destination == ManagementDestination::Diagnostics));
    presentedDestination_ = destination;

    if (changed)
    {
        auto focusTarget = pageFocus_[DestinationIndex(destination)];
        if (!focusTarget)
        {
            switch (destination)
            {
            case ManagementDestination::Overview:
                focusTarget = OverviewRefreshButton();
                break;
            case ManagementDestination::AutomaticUnlock:
                focusTarget = PasswordInput();
                break;
            case ManagementDestination::ResidentMode:
                focusTarget = ResidentStartupToggle();
                break;
            case ManagementDestination::Diagnostics:
                focusTarget = CopyDiagnosticsButton();
                break;
            }
        }
        const auto lifetime = get_weak();
        static_cast<void>(DispatcherQueue().TryEnqueue([lifetime, focusTarget] {
            if (auto self = lifetime.get())
            {
                self->PageSurface().Opacity(1.0);
                if (focusTarget)
                {
                    static_cast<void>(focusTarget.Focus(
                        winrt::Microsoft::UI::Xaml::FocusState::Programmatic));
                }
            }
        }));
    }
}

void MainWindow::SelectDestination(
    const opa::management::ManagementDestination destination)
{
    if (!frontendBridge_ || applyingProjection_)
    {
        return;
    }
    frontendBridge_->selectDestination(destination);
}

void MainWindow::UpdateDraftFromControls()
{
    if (!frontendBridge_ || applyingProjection_)
    {
        return;
    }

    const FrontendBridge::SurfaceSnapshot current =
        frontendBridge_->surfaceState(LogicalWindowWidth());
    const winrt::hstring passwordText = PasswordInput().Password();
    const winrt::hstring confirmationText = PasswordConfirmationInput().Password();
    std::string password;
    passwordInputValid_ = opa::windows::WideToUtf8(
        std::wstring_view{passwordText.c_str(), passwordText.size()}, password);
    passwordConfirmationMatches_ = passwordText == confirmationText;

    const auto readInteger = [](const double value, const int minimum,
                                const int maximum, int& output) noexcept {
        if (!std::isfinite(value))
        {
            return false;
        }
        const double rounded = std::round(value);
        if (std::abs(value - rounded) > 0.000001 || rounded < minimum ||
            rounded > maximum)
        {
            return false;
        }
        output = static_cast<int>(rounded);
        return true;
    };

    int loginDelay = current.draftLoginDelaySeconds;
    int unlockTimeout = current.draftUnlockTimeoutSeconds;
    loginDelayInputValid_ =
        readInteger(LoginDelayInput().Value(), opa::domain::kMinimumLoginDelaySeconds,
                    opa::domain::kMaximumLoginDelaySeconds, loginDelay);
    unlockTimeoutInputValid_ = readInteger(
        UnlockTimeoutInput().Value(), opa::domain::kMinimumUnlockTimeoutSeconds,
        opa::domain::kMaximumUnlockTimeoutSeconds, unlockTimeout);
    const int closePreferenceIndex = ClosePreferenceInput().SelectedIndex();
    const opa::domain::ClosePreference closePreference =
        closePreferenceIndex == 1   ? opa::domain::ClosePreference::Exit
        : closePreferenceIndex == 2 ? opa::domain::ClosePreference::Resident
                                    : opa::domain::ClosePreference::Ask;

    const bool inputValid = passwordInputValid_ && passwordConfirmationMatches_ &&
                            loginDelayInputValid_ && unlockTimeoutInputValid_;
    opa::windows::WindowsFrontendSettingsDraft draft;
    draft.password = std::move(password);
    draft.loginUnlock = LoginUnlockToggle().IsOn();
    draft.residentStartup = ResidentStartupToggle().IsOn();
    draft.loginDelaySeconds = loginDelay;
    draft.unlockTimeoutSeconds = unlockTimeout;
    draft.closePreference = closePreference;
    frontendBridge_->updateDraft(std::move(draft), inputValid);
    DraftSaveErrorNotice().IsOpen(false);
    ReloadSettingsNotice().IsOpen(false);
}

void MainWindow::InvokeOverviewAction()
{
    if (!overviewAction_)
    {
        return;
    }
    switch (*overviewAction_)
    {
    case PresentationAction::InspectDamagedSettings:
    case PresentationAction::InspectTarget:
        SelectDestination(ManagementDestination::Diagnostics);
        return;
    case PresentationAction::FocusPassword:
        SelectDestination(ManagementDestination::AutomaticUnlock);
        static_cast<void>(DispatcherQueue().TryEnqueue([lifetime = get_weak()] {
            if (auto self = lifetime.get())
            {
                static_cast<void>(self->PasswordInput().Focus(
                    winrt::Microsoft::UI::Xaml::FocusState::Programmatic));
            }
        }));
        return;
    case PresentationAction::RequestFirstAuthorization:
    case PresentationAction::RecoverPermission:
        if (frontendBridge_)
        {
            static_cast<void>(frontendBridge_->refresh());
        }
        return;
    case PresentationAction::RepairStartup:
        RepairStartup();
        return;
    case PresentationAction::InspectStartup:
        SelectDestination(ManagementDestination::ResidentMode);
        return;
    case PresentationAction::CancelUnlock:
        if (frontendBridge_)
        {
            frontendBridge_->cancelUnlock();
        }
        return;
    case PresentationAction::ManualUnlockTest:
        StartManualUnlockTest();
        return;
    case PresentationAction::SaveAndApply:
        SaveAndApplyDraft();
        return;
    case PresentationAction::None:
        return;
    }
}

bool MainWindow::SaveAndApplyDraft()
{
    if (!frontendBridge_)
    {
        return false;
    }
    UpdateDraftFromControls();
    RemaskPasswordFields();
    const opa::management::ManagementViewState view =
        frontendBridge_->viewState(LogicalWindowWidth());
    if (!view.draftValid)
    {
        SelectDestination(ManagementDestination::AutomaticUnlock);
        const auto lifetime = get_weak();
        static_cast<void>(DispatcherQueue().TryEnqueue([lifetime] {
            if (auto self = lifetime.get())
            {
                if (self->PasswordValidationError().Visibility() ==
                        winrt::Microsoft::UI::Xaml::Visibility::Visible ||
                    self->PasswordConfirmationValidationError().Visibility() ==
                        winrt::Microsoft::UI::Xaml::Visibility::Visible ||
                    self->LoginUnlockValidationError().Visibility() ==
                        winrt::Microsoft::UI::Xaml::Visibility::Visible)
                {
                    static_cast<void>(self->PasswordInput().Focus(
                        winrt::Microsoft::UI::Xaml::FocusState::Programmatic));
                }
                else if (self->LoginDelayValidationError().Visibility() ==
                         winrt::Microsoft::UI::Xaml::Visibility::Visible)
                {
                    static_cast<void>(self->LoginDelayInput().Focus(
                        winrt::Microsoft::UI::Xaml::FocusState::Programmatic));
                }
                else
                {
                    static_cast<void>(self->UnlockTimeoutInput().Focus(
                        winrt::Microsoft::UI::Xaml::FocusState::Programmatic));
                }
            }
        }));
        return false;
    }

    std::string credential = frontendBridge_->credentialForEditing();
    const bool riskAccepted = ConfirmPlaintextRiskIfNeeded(!credential.empty());
    std::fill(credential.begin(), credential.end(), '\0');
    credential.clear();
    if (!riskAccepted)
    {
        return false;
    }

    auto saved = frontendBridge_->saveAndApply();
    if (!saved)
    {
        DraftSaveErrorNotice().Severity(
            winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
        DraftSaveErrorNotice().Title(ResourceText(L"Notice.SaveFailed.Title"));
        DraftSaveErrorNotice().Message(ErrorText(saved.error().code));
        DraftSaveErrorNotice().IsOpen(true);
        return false;
    }

    projectDraftInputs_ = true;
    RemaskPasswordFields();
    if (saved->startupError)
    {
        DraftSaveErrorNotice().Severity(
            winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Warning);
        DraftSaveErrorNotice().Title(ResourceText(L"Notice.StartupPartial.Title"));
        DraftSaveErrorNotice().Message(ErrorText(saved->startupError->code));
        DraftSaveErrorNotice().IsOpen(true);
    }
    else
    {
        DraftSaveErrorNotice().IsOpen(false);
    }
    RestartDispatcherTimer(savedFeedbackTimer_);
    RefreshManagementSurface();
    return true;
}

bool MainWindow::ConfirmPlaintextRiskIfNeeded(const bool credentialPresent)
{
    if (!credentialPresent)
    {
        return true;
    }
    if (opa::windows::IsPlaintextRiskAcknowledged())
    {
        if (frontendBridge_)
        {
            frontendBridge_->acknowledgePlaintextRisk();
        }
        return true;
    }

    TASKDIALOGCONFIG config{};
    config.cbSize = sizeof(config);
    config.hwndParent = static_cast<HWND>(windowHandle_);
    config.hInstance = GetModuleHandleW(nullptr);
    config.dwFlags = TDF_POSITION_RELATIVE_TO_WINDOW | TDF_ALLOW_DIALOG_CANCELLATION;
    config.dwCommonButtons = TDCBF_YES_BUTTON | TDCBF_NO_BUTTON;
    const std::wstring riskTitle = ResourceString(L"Risk.Title");
    const std::wstring riskInstruction = ResourceString(L"Risk.Instruction");
    const std::wstring riskContent = ResourceString(L"Risk.Content");
    config.pszWindowTitle = riskTitle.c_str();
    config.pszMainInstruction = riskInstruction.c_str();
    config.pszContent = riskContent.c_str();
    config.pszMainIcon = TD_WARNING_ICON;
    config.nDefaultButton = IDNO;

    int selectedButton = IDNO;
    if (FAILED(TaskDialogIndirect(&config, &selectedButton, nullptr, nullptr)) ||
        selectedButton != IDYES)
    {
        return false;
    }

    std::wstring error;
    if (opa::windows::RecordPlaintextRiskAcknowledgement(error))
    {
        if (frontendBridge_)
        {
            frontendBridge_->acknowledgePlaintextRisk();
        }
        return true;
    }

    const std::wstring riskRecordFailureTitle =
        ResourceString(L"Risk.RecordFailure.Title");
    const std::wstring riskRecordFailureContent =
        ResourceString(L"Risk.RecordFailure.Content");
    static_cast<void>(TaskDialog(
        static_cast<HWND>(windowHandle_), GetModuleHandleW(nullptr), riskTitle.c_str(),
        riskRecordFailureTitle.c_str(), riskRecordFailureContent.c_str(),
        TDCBF_CLOSE_BUTTON, TD_ERROR_ICON, nullptr));
    return false;
}

void MainWindow::ImportLegacySettings()
{
    if (!frontendBridge_)
    {
        return;
    }

    ::Microsoft::WRL::ComPtr<IFileOpenDialog> picker;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&picker))))
    {
        LegacyImportNotice().Severity(
            winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
        LegacyImportNotice().Title(ResourceText(L"Import.SelectFailure.Title"));
        LegacyImportNotice().Message(ResourceText(L"Import.SelectFailure.Message"));
        LegacyImportNotice().IsOpen(true);
        return;
    }

    const std::wstring settingsFilter = ResourceString(L"Import.Filter.Settings");
    const std::wstring iniFilter = ResourceString(L"Import.Filter.Ini");
    const COMDLG_FILTERSPEC filters[] = {{settingsFilter.c_str(), L"settings.ini"},
                                         {iniFilter.c_str(), L"*.ini"}};
    static_cast<void>(
        picker->SetFileTypes(static_cast<UINT>(std::size(filters)), filters));
    static_cast<void>(picker->SetFileName(L"settings.ini"));
    const std::wstring pickerTitle = ResourceString(L"Import.PickerTitle");
    static_cast<void>(picker->SetTitle(pickerTitle.c_str()));
    const HRESULT shown = picker->Show(static_cast<HWND>(windowHandle_));
    if (shown == HRESULT_FROM_WIN32(ERROR_CANCELLED))
    {
        return;
    }
    if (FAILED(shown))
    {
        LegacyImportNotice().Severity(
            winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
        LegacyImportNotice().Title(ResourceText(L"Import.SelectFailure.Title"));
        LegacyImportNotice().Message(ResourceText(L"Import.ResultFailure.Message"));
        LegacyImportNotice().IsOpen(true);
        return;
    }

    ::Microsoft::WRL::ComPtr<IShellItem> selected;
    PWSTR selectedPath = nullptr;
    if (FAILED(picker->GetResult(&selected)) ||
        FAILED(selected->GetDisplayName(SIGDN_FILESYSPATH, &selectedPath)) ||
        selectedPath == nullptr)
    {
        if (selectedPath != nullptr)
        {
            CoTaskMemFree(selectedPath);
        }
        LegacyImportNotice().Severity(
            winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
        LegacyImportNotice().Title(ResourceText(L"Import.PathFailure.Title"));
        LegacyImportNotice().Message(ResourceText(L"Import.PathFailure.Message"));
        LegacyImportNotice().IsOpen(true);
        return;
    }

    const std::filesystem::path source(selectedPath);
    CoTaskMemFree(selectedPath);
    auto inspected = opa::windows::LoadSettingsFromPath(source);
    const bool credentialPresent =
        inspected.status == opa::windows::SettingsLoadStatus::Loaded &&
        !inspected.settings.password.empty();
    std::fill(inspected.settings.password.begin(), inspected.settings.password.end(),
              '\0');
    inspected.settings.password.clear();
    if (inspected.status != opa::windows::SettingsLoadStatus::Loaded)
    {
        LegacyImportNotice().Severity(
            winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
        LegacyImportNotice().Title(ResourceText(L"Import.Invalid.Title"));
        LegacyImportNotice().Message(ResourceText(L"Import.Invalid.Message"));
        LegacyImportNotice().IsOpen(true);
        return;
    }
    if (!ConfirmPlaintextRiskIfNeeded(credentialPresent))
    {
        return;
    }

    std::wstring importError;
    if (!opa::windows::ImportLegacySettingsFromPath(source, importError))
    {
        LegacyImportNotice().Severity(
            winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
        LegacyImportNotice().Title(ResourceText(L"Import.Failure.Title"));
        LegacyImportNotice().Message(ResourceText(L"Import.Failure.Message"));
        LegacyImportNotice().IsOpen(true);
        return;
    }

    auto reloaded = frontendBridge_->reload();
    if (!reloaded)
    {
        LegacyImportNotice().Severity(
            winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Warning);
        LegacyImportNotice().Title(ResourceText(L"Import.NotReloaded.Title"));
        LegacyImportNotice().Message(ResourceText(L"Import.NotReloaded.Message"));
        LegacyImportNotice().IsOpen(true);
        return;
    }
    std::fill(reloaded->settings.password.begin(), reloaded->settings.password.end(),
              '\0');
    reloaded->settings.password.clear();
    projectDraftInputs_ = true;
    LegacyImportNotice().Severity(
        winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Success);
    LegacyImportNotice().Title(ResourceText(L"Import.Success.Title"));
    LegacyImportNotice().Message(ResourceText(L"Import.Success.Message"));
    LegacyImportNotice().IsOpen(true);
    RefreshManagementSurface();
}

void MainWindow::DiscardDraft()
{
    if (!frontendBridge_)
    {
        return;
    }
    frontendBridge_->discardDraft();
    projectDraftInputs_ = true;
    passwordInputValid_ = true;
    passwordConfirmationMatches_ = true;
    loginDelayInputValid_ = true;
    unlockTimeoutInputValid_ = true;
    DraftSaveErrorNotice().IsOpen(false);
    ReloadSettingsNotice().IsOpen(false);
    RemaskPasswordFields();
    RefreshManagementSurface();
}

void MainWindow::StartManualUnlockTest()
{
    if (!frontendBridge_)
    {
        return;
    }
    unlockFeedback_.clear();
    if (!frontendBridge_->startManualUnlock())
    {
        UnlockTestStatus().Text(ResourceText(L"ManualTest.SaveFirst"));
        SelectDestination(ManagementDestination::AutomaticUnlock);
    }
}

void MainWindow::RepairStartup()
{
    if (!frontendBridge_)
    {
        return;
    }
    auto repaired = frontendBridge_->repairStartup();
    startupRepairFeedback_ = repaired ? ResourceText(L"Status.StartupRepaired")
                                      : ErrorText(repaired.error().code);
    RefreshManagementSurface();
}

void MainWindow::ReloadSettings()
{
    if (!frontendBridge_)
    {
        return;
    }
    auto reloaded = frontendBridge_->reload();
    if (!reloaded)
    {
        ReloadSettingsNotice().Message(ErrorText(reloaded.error().code));
        ReloadSettingsNotice().IsOpen(true);
        return;
    }
    projectDraftInputs_ = true;
    passwordInputValid_ = true;
    passwordConfirmationMatches_ = true;
    loginDelayInputValid_ = true;
    unlockTimeoutInputValid_ = true;
    ReloadSettingsNotice().IsOpen(false);
    DraftSaveErrorNotice().IsOpen(false);
    RemaskPasswordFields();
    RefreshManagementSurface();
}

void MainWindow::ResetSettings()
{
    if (!frontendBridge_)
    {
        return;
    }
    auto reset = frontendBridge_->reset();
    if (!reset)
    {
        DraftSaveErrorNotice().Severity(
            winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
        DraftSaveErrorNotice().Title(ResourceText(L"Notice.ResetFailure.Title"));
        DraftSaveErrorNotice().Message(ErrorText(reset.error().code));
        DraftSaveErrorNotice().IsOpen(true);
        return;
    }
    projectDraftInputs_ = true;
    passwordInputValid_ = true;
    passwordConfirmationMatches_ = true;
    loginDelayInputValid_ = true;
    unlockTimeoutInputValid_ = true;
    DraftSaveErrorNotice().IsOpen(false);
    RemaskPasswordFields();
    if (reset->startupError)
    {
        DraftSaveErrorNotice().Severity(
            winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Warning);
        DraftSaveErrorNotice().Title(ResourceText(L"Notice.ResetPartial.Title"));
        DraftSaveErrorNotice().Message(ErrorText(reset->startupError->code));
        DraftSaveErrorNotice().IsOpen(true);
    }
    RefreshManagementSurface();
}

void MainWindow::CopyDiagnostics()
{
    try
    {
        winrt::Windows::ApplicationModel::DataTransfer::DataPackage package;
        package.SetText(DiagnosticsSummary().Text() + L"\r\n\r\n" +
                        RawDiagnosticsText().Text());
        winrt::Windows::ApplicationModel::DataTransfer::Clipboard::SetContent(package);
        winrt::Windows::ApplicationModel::DataTransfer::Clipboard::Flush();
        CopyDiagnosticsStatus().Text(ResourceText(L"Clipboard.Copied"));
    }
    catch (...)
    {
        CopyDiagnosticsStatus().Text(ResourceText(L"Clipboard.Failed"));
    }
}

void MainWindow::OpenSettingsFolder()
{
    const std::wstring directory = opa::windows::ExecutableDirectory().wstring();
    const HWND owner = static_cast<HWND>(windowHandle_);
    static_cast<void>(ShellExecuteW(owner, L"open", directory.c_str(), nullptr, nullptr,
                                    SW_SHOWNORMAL));
}

void MainWindow::OpenStartupSettings()
{
    if (frontendBridge_)
    {
        frontendBridge_->openStartupSystemSettings();
    }
}

void MainWindow::RemaskPasswordFields() noexcept
{
    try
    {
        PasswordInput().PasswordRevealMode(
            winrt::Microsoft::UI::Xaml::Controls::PasswordRevealMode::Hidden);
        PasswordConfirmationInput().PasswordRevealMode(
            winrt::Microsoft::UI::Xaml::Controls::PasswordRevealMode::Hidden);
        const auto lifetime = get_weak();
        static_cast<void>(DispatcherQueue().TryEnqueue([lifetime] {
            if (auto self = lifetime.get())
            {
                self->PasswordInput().PasswordRevealMode(
                    winrt::Microsoft::UI::Xaml::Controls::PasswordRevealMode::Peek);
                self->PasswordConfirmationInput().PasswordRevealMode(
                    winrt::Microsoft::UI::Xaml::Controls::PasswordRevealMode::Peek);
            }
        }));
    }
    catch (...)
    {
    }
}

winrt::fire_and_forget MainWindow::ConfirmClearPassword()
{
    const auto lifetime = get_strong();
    if (dialogOpen_)
    {
        co_return;
    }
    dialogOpen_ = true;
    RemaskPasswordFields();
    try
    {
        winrt::Microsoft::UI::Xaml::Controls::ContentDialog dialog;
        dialog.XamlRoot(DialogHost().XamlRoot());
        dialog.Title(winrt::box_value(ResourceText(L"Dialog.ClearPassword.Title")));
        dialog.Content(winrt::box_value(ResourceText(L"Dialog.ClearPassword.Content")));
        dialog.PrimaryButtonText(ResourceText(L"Dialog.ClearPassword.Clear"));
        dialog.CloseButtonText(ResourceText(L"Dialog.ClearPassword.Cancel"));
        dialog.DefaultButton(
            winrt::Microsoft::UI::Xaml::Controls::ContentDialogButton::Close);
        const auto result = co_await dialog.ShowAsync();
        dialogOpen_ = false;
        if (result ==
            winrt::Microsoft::UI::Xaml::Controls::ContentDialogResult::Primary)
        {
            PasswordInput().Password(L"");
            PasswordConfirmationInput().Password(L"");
            LoginUnlockToggle().IsOn(false);
            UpdateDraftFromControls();
        }
        RemaskPasswordFields();
        ResumePendingCloseRequest();
    }
    catch (...)
    {
        dialogOpen_ = false;
        RemaskPasswordFields();
        ResumePendingCloseRequest();
    }
}

winrt::fire_and_forget MainWindow::ConfirmReloadSettings()
{
    const auto lifetime = get_strong();
    if (dialogOpen_ || !frontendBridge_)
    {
        co_return;
    }
    const opa::management::ManagementViewState view =
        frontendBridge_->viewState(LogicalWindowWidth());
    if (!view.dirty)
    {
        ReloadSettings();
        co_return;
    }

    dialogOpen_ = true;
    RemaskPasswordFields();
    try
    {
        winrt::Microsoft::UI::Xaml::Controls::ContentDialog dialog;
        dialog.XamlRoot(DialogHost().XamlRoot());
        dialog.Title(winrt::box_value(ResourceText(L"Dialog.Reload.Title")));
        dialog.Content(winrt::box_value(ResourceText(L"Dialog.Reload.Content")));
        dialog.PrimaryButtonText(ResourceText(L"Dialog.Reload.Reload"));
        dialog.CloseButtonText(ResourceText(L"Dialog.Reload.Cancel"));
        dialog.DefaultButton(
            winrt::Microsoft::UI::Xaml::Controls::ContentDialogButton::Close);
        const auto result = co_await dialog.ShowAsync();
        dialogOpen_ = false;
        if (result ==
            winrt::Microsoft::UI::Xaml::Controls::ContentDialogResult::Primary)
        {
            ReloadSettings();
        }
        RemaskPasswordFields();
        ResumePendingCloseRequest();
    }
    catch (...)
    {
        dialogOpen_ = false;
        RemaskPasswordFields();
        ResumePendingCloseRequest();
    }
}

winrt::fire_and_forget MainWindow::ConfirmResetSettings()
{
    const auto lifetime = get_strong();
    if (dialogOpen_)
    {
        co_return;
    }
    dialogOpen_ = true;
    RemaskPasswordFields();
    try
    {
        winrt::Microsoft::UI::Xaml::Controls::ContentDialog dialog;
        dialog.XamlRoot(DialogHost().XamlRoot());
        dialog.Title(winrt::box_value(ResourceText(L"Dialog.Reset.Title")));
        dialog.Content(winrt::box_value(ResourceText(L"Dialog.Reset.Content")));
        dialog.PrimaryButtonText(ResourceText(L"Dialog.Reset.Reset"));
        dialog.CloseButtonText(ResourceText(L"Dialog.Reset.Cancel"));
        dialog.DefaultButton(
            winrt::Microsoft::UI::Xaml::Controls::ContentDialogButton::Close);
        const auto result = co_await dialog.ShowAsync();
        dialogOpen_ = false;
        if (result ==
            winrt::Microsoft::UI::Xaml::Controls::ContentDialogResult::Primary)
        {
            ResetSettings();
        }
        RemaskPasswordFields();
        ResumePendingCloseRequest();
    }
    catch (...)
    {
        dialogOpen_ = false;
        RemaskPasswordFields();
        ResumePendingCloseRequest();
    }
}

void MainWindow::ToggleSidebarPreference()
{
    if (!frontendBridge_ || applyingProjection_)
    {
        return;
    }

    const opa::management::ManagementViewState state =
        frontendBridge_->viewState(LogicalWindowWidth());
    opa::domain::SidebarPresentationPreference preference =
        state.presentation.sidebar.preference;
    if (preference.form == opa::domain::SidebarForm::Expanded)
    {
        preference.form = opa::domain::SidebarForm::Compact;
    }
    else
    {
        preference.form = opa::domain::SidebarForm::Expanded;
        if (!preference.expandedWidth)
        {
            preference.expandedWidth =
                state.presentation.sidebar.effectiveExpandedWidth;
        }
    }

    frontendBridge_->updateSidebarPreference(preference);
    const bool saved = frontendBridge_->saveCurrentPresentationSettings();
    ShellNotice().IsOpen(!saved);
}

void MainWindow::UpdateSidebarWidth(const double width)
{
    if (!frontendBridge_ || applyingProjection_)
    {
        return;
    }

    const int roundedWidth = std::clamp(static_cast<int>(std::lround(width)),
                                        opa::domain::kSidebarMinimumExpandedWidth,
                                        opa::domain::kSidebarMaximumExpandedWidth);
    const opa::management::ManagementViewState state =
        frontendBridge_->viewState(LogicalWindowWidth());
    opa::domain::SidebarPresentationPreference preference =
        state.presentation.sidebar.preference;
    if (preference.form == opa::domain::SidebarForm::Expanded &&
        preference.expandedWidth == roundedWidth)
    {
        return;
    }

    preference.form = opa::domain::SidebarForm::Expanded;
    preference.expandedWidth = roundedWidth;
    sidebarWidthPendingCommit_ = true;
    frontendBridge_->updateSidebarPreference(std::move(preference));
    if (sidebarCommitTimer_)
    {
        RestartDispatcherTimer(sidebarCommitTimer_);
    }
}

void MainWindow::CommitSidebarWidth()
{
    if (!frontendBridge_ || !sidebarWidthPendingCommit_)
    {
        return;
    }
    sidebarWidthPendingCommit_ = false;
    const bool saved = frontendBridge_->saveCurrentPresentationSettings();
    ShellNotice().IsOpen(!saved);
}

void MainWindow::ApplyResponsiveState(const double logicalWidth)
{
    PageContent().Padding(
        logicalWidth < opa::domain::kSidebarForcedCompactBreakpoint
            ? winrt::Microsoft::UI::Xaml::Thickness{20.0, 16.0, 20.0, 16.0}
        : logicalWidth < opa::domain::kSidebarWideBreakpoint
            ? winrt::Microsoft::UI::Xaml::Thickness{32.0, 24.0, 32.0, 24.0}
            : winrt::Microsoft::UI::Xaml::Thickness{48.0, 28.0, 48.0, 28.0});
}

int MainWindow::LogicalWindowWidth() noexcept
{
    try
    {
        const double width = RootLayout().ActualWidth();
        if (std::isfinite(width) && width > 0.0)
        {
            return std::max(1, static_cast<int>(std::lround(width)));
        }
    }
    catch (...)
    {
    }
    return kDefaultWindowWidth;
}

bool MainWindow::UseShellTransitions() const noexcept
{
    try
    {
        return winrt::Windows::UI::ViewManagement::UISettings{}.AnimationsEnabled();
    }
    catch (...)
    {
        return false;
    }
}

} // namespace winrt::VaultAutoUnlock::implementation
