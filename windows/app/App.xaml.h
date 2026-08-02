#pragma once

#include "App.xaml.g.h"
#include "application/launch/launch_plan.h"

#include <atomic>
#include <functional>
#include <memory>

namespace opa::windows
{
class UiActivationRouterWindows;
}

namespace winrt::VaultAutoUnlock::implementation
{

struct App : AppT<App>
{
    App();
    App(opa::application::LaunchDecision decision, bool showCompatibilityAdvisory,
        std::shared_ptr<opa::windows::UiActivationRouterWindows> activationRouter,
        std::shared_ptr<std::atomic_int> dispatcherSmokeResult = {});
    ~App();
    void OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const& args);

  private:
    struct DispatcherSmokeState;
    struct RuntimeState;

    void StartDispatcherSmoke() noexcept;
    void InitializeApplicationRuntime();
    void ProcessPendingActivations() noexcept;
    void ShowManagementWindow(bool setupIntent, bool residentReopen = false);
    [[nodiscard]] bool EnterResidentMode() noexcept;
    void UnlockFromResidentSurface() noexcept;
    void RefreshResidentSurface() noexcept;
    void RequestDirectQuit() noexcept;
    void ManagementWindowClosed() noexcept;
    void BeginApplicationShutdown() noexcept;

    opa::application::LaunchDecision launchDecision_;
    bool showCompatibilityAdvisory_ = false;
    std::shared_ptr<opa::windows::UiActivationRouterWindows> activationRouter_;
    std::shared_ptr<std::atomic_int> dispatcherSmokeResult_;
    std::shared_ptr<DispatcherSmokeState> dispatcherSmokeState_;
    std::shared_ptr<RuntimeState> runtimeState_;
    Microsoft::UI::Xaml::Window window_{nullptr};
    std::function<void()> requestWindowDirectQuit_;
    std::function<void()> closeWindowForShutdown_;
};

} // namespace winrt::VaultAutoUnlock::implementation
