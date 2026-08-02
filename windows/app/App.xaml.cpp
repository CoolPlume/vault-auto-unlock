#include "App.xaml.h"
#include "MainWindow.xaml.h"
#include "pch.h"

#include "app/windows/application_runtime_windows.h"
#include "app/windows/ui_activation_mailbox.h"
#include "app/windows/ui_activation_router_windows.h"
#include "management/management_session.h"
#include "management/scheduled_management_operation_host.h"
#include "platform/windows/application_windows.h"
#include "platform/windows/dispatcher_queue_completion_queue.h"
#include "platform/windows/resident_surface_windows.h"

#include <algorithm>
#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <variant>

using namespace winrt::Microsoft::UI::Xaml;

namespace winrt::VaultAutoUnlock::implementation
{

namespace
{

[[nodiscard]] std::string ResourceUtf8(const wchar_t* const key)
{
    std::wstring resourceId(key);
    std::replace(resourceId.begin(), resourceId.end(), L'.', L'/');
    return winrt::to_string(
        winrt::Microsoft::Windows::ApplicationModel::Resources::ResourceLoader{}
            .GetString(resourceId));
}

void WriteDispatcherSmokeResult() noexcept
{
    constexpr char message[] = "dispatcher-smoke:ok\r\n";
    const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (output == nullptr || output == INVALID_HANDLE_VALUE)
    {
        return;
    }

    DWORD written = 0;
    static_cast<void>(WriteFile(
        output, message, static_cast<DWORD>(sizeof(message) - 1), &written, nullptr));
}

void ExitApplication() noexcept
{
    try
    {
        Application::Current().Exit();
    }
    catch (...)
    {
    }
}

void RequestApplicationExit(const DWORD ownerThreadId) noexcept
{
    if (GetCurrentThreadId() == ownerThreadId)
    {
        ExitApplication();
        return;
    }
    static_cast<void>(PostThreadMessageW(ownerThreadId, WM_QUIT, 0, 0));
}

[[nodiscard]] std::string ResidentLastResultText(const std::string_view value)
{
    if (value.empty())
    {
        return {};
    }
    if (value == "unlock_success" || value == "already_unlocked")
    {
        return ResourceUtf8(L"LastResult.UnlockSuccess");
    }
    if (value == "already_running")
    {
        return ResourceUtf8(L"Outcome.AlreadyRunning");
    }
    if (value == "credential_missing")
    {
        return ResourceUtf8(L"LastResult.CredentialMissing");
    }
    if (value == "settings_missing")
    {
        return ResourceUtf8(L"LastResult.SettingsMissing");
    }
    if (value == "settings_invalid")
    {
        return ResourceUtf8(L"LastResult.SettingsInvalid");
    }
    if (value == "settings_saved")
    {
        return ResourceUtf8(L"LastResult.SettingsSaved");
    }
    if (value == "startup_repaired")
    {
        return ResourceUtf8(L"LastResult.StartupRepaired");
    }
    if (value == "cancelled")
    {
        return ResourceUtf8(L"LastResult.Cancelled");
    }
    if (value == "shutdown_timeout")
    {
        return ResourceUtf8(L"LastResult.ShutdownTimeout");
    }
    if (value.starts_with("probe_"))
    {
        return ResourceUtf8(L"LastResult.ProbeComplete");
    }
    return ResourceUtf8(L"LastResult.Recorded");
}

[[nodiscard]] std::string UnlockErrorNotificationText(
    const opa::application::ErrorCode code)
{
    switch (code)
    {
    case opa::application::ErrorCode::CredentialMissing:
        return ResourceUtf8(L"Notification.Error.CredentialMissing");
    case opa::application::ErrorCode::CredentialRiskAcknowledgementRequired:
        return ResourceUtf8(L"Notification.Error.RiskAcknowledgement");
    case opa::application::ErrorCode::UnlockTimeout:
        return ResourceUtf8(L"Notification.Error.UnlockTimeout");
    case opa::application::ErrorCode::AmbiguousTargets:
        return ResourceUtf8(L"Notification.Error.AmbiguousTargets");
    case opa::application::ErrorCode::UnsupportedPasswordField:
        return ResourceUtf8(L"Notification.Error.UnsupportedPasswordField");
    case opa::application::ErrorCode::Cancelled:
        return ResourceUtf8(L"Notification.Error.Cancelled");
    default:
        return ResourceUtf8(L"Notification.Error.Default");
    }
}

[[nodiscard]] std::string UnlockCompletionNotificationTitle(const bool residentRequest,
                                                            const bool failed)
{
    if (!failed)
    {
        return ResourceUtf8(L"Notification.Title.UnlockComplete");
    }
    return residentRequest ? ResourceUtf8(L"Notification.Title.UnlockFailed")
                           : ResourceUtf8(L"Notification.Title.AutomaticUnlockFailed");
}

class DispatcherSmokeSettingsStore final : public opa::application::SettingsStore
{
  public:
    std::expected<opa::application::StoredSettings, opa::application::Error> load()
        override
    {
        return opa::application::StoredSettings{};
    }

    std::expected<void, opa::application::Error> save(
        const opa::domain::AppSettings&) override
    {
        return {};
    }
};

class DispatcherSmokeStartupRegistration final
    : public opa::application::StartupRegistration
{
  public:
    std::expected<opa::application::StartupState, opa::application::Error> inspect(
        const bool desired) override
    {
        return opa::application::StartupState{desired, desired, true, {}};
    }

    std::expected<opa::application::StartupState, opa::application::Error> apply(
        const bool desired) override
    {
        return opa::application::StartupState{desired, desired, true, {}};
    }
};

class DispatcherSmokeUnlockObserver final : public opa::application::UnlockObserver
{
  public:
    std::expected<opa::domain::UnlockObservation, opa::application::Error> observe(
        const std::stop_token stopToken) override
    {
        if (stopToken.stop_requested())
        {
            return std::unexpected(
                opa::application::Error{opa::application::ErrorCode::Cancelled, {}, 0});
        }
        return opa::domain::UnlockObservation{};
    }
};

class DispatcherSmokeUnlockAttemptRunner final
    : public opa::application::UnlockAttemptRunner
{
  public:
    std::expected<opa::domain::UnlockOutcome, opa::application::Error> runUnlockAttempt(
        std::string_view, std::chrono::seconds, std::stop_token) override
    {
        return opa::domain::UnlockOutcome::Unlocked;
    }
};

} // namespace

struct App::DispatcherSmokeState final
    : std::enable_shared_from_this<App::DispatcherSmokeState>
{
    struct Runtime final : std::enable_shared_from_this<Runtime>
    {
        explicit Runtime(
            winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcherQueue)
            : completionQueue_(
                  std::make_shared<opa::windows::DispatcherQueueCompletionQueue>(
                      std::move(dispatcherQueue))),
              operationHost_(completionQueue_),
              session_(settingsStore_, startupRegistration_, unlockObserver_,
                       unlockAttemptRunner_, operationHost_)
        {
        }

        void beginShutdown(const std::shared_ptr<std::atomic_int>& result,
                           const bool succeeded, const DWORD ownerThreadId) noexcept
        {
            const std::shared_ptr<Runtime> lifetime = shared_from_this();
            session_.beginShutdown(
                [lifetime, result, succeeded, ownerThreadId]() noexcept {
                    lifetime->completionQueue_->close();
                    const bool rejectedAfterClose =
                        !lifetime->completionQueue_->tryEnqueue([] {});
                    const bool passed = succeeded && rejectedAfterClose;
                    result->store(passed ? 0 : 70);
                    if (passed)
                    {
                        WriteDispatcherSmokeResult();
                    }
                    RequestApplicationExit(ownerThreadId);
                });
        }

        DispatcherSmokeSettingsStore settingsStore_;
        DispatcherSmokeStartupRegistration startupRegistration_;
        DispatcherSmokeUnlockObserver unlockObserver_;
        DispatcherSmokeUnlockAttemptRunner unlockAttemptRunner_;
        std::shared_ptr<opa::windows::DispatcherQueueCompletionQueue> completionQueue_;
        opa::management::ScheduledManagementOperationHost operationHost_;
        opa::management::ManagementSession session_;
    };

    DispatcherSmokeState(
        winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcherQueue,
        std::shared_ptr<std::atomic_int> result)
        : dispatcherQueue_(std::move(dispatcherQueue)),
          runtime_(std::make_shared<Runtime>(dispatcherQueue_)),
          result_(std::move(result)), watchdog_(dispatcherQueue_.CreateTimer()),
          ownerThreadId_(GetCurrentThreadId())
    {
    }

    void start()
    {
        using namespace std::chrono_literals;

        const std::weak_ptr<DispatcherSmokeState> lifetime = weak_from_this();
        presentationRoot_ = winrt::Microsoft::UI::Xaml::Controls::Grid{};
        presentationMarker_ = winrt::Microsoft::UI::Xaml::Controls::TextBlock{};
        presentationMarker_.Text(L"probe-pending");
        presentationRoot_.Children().Append(presentationMarker_);

        closedQueueProbe_ =
            std::make_shared<opa::windows::DispatcherQueueCompletionQueue>(
                dispatcherQueue_);
        if (!closedQueueProbe_->tryEnqueue([lifetime] {
                if (const std::shared_ptr<DispatcherSmokeState> self = lifetime.lock())
                {
                    self->closedQueueTaskRan_ = true;
                }
            }))
        {
            finish(false);
            return;
        }
        closedQueueProbe_->close();

        watchdog_.Interval(5s);
        watchdog_.IsRepeating(false);
        watchdog_.Tick([lifetime](auto&&, auto&&) {
            if (const std::shared_ptr<DispatcherSmokeState> self = lifetime.lock())
            {
                self->finish(false);
            }
        });
        watchdog_.Start();

        const DWORD ownerThreadId = ownerThreadId_;
        runtime_->session_.setEffectSink(
            [lifetime,
             ownerThreadId](opa::management::ManagementEffect effect) mutable {
                if (GetCurrentThreadId() != ownerThreadId)
                {
                    static_cast<void>(TerminateProcess(GetCurrentProcess(), 70));
                    return;
                }
                if (const std::shared_ptr<DispatcherSmokeState> self = lifetime.lock())
                {
                    self->presentEffect(std::move(effect));
                }
            });
        const bool started = runtime_->session_.startProbe();
        if (!started || !runtime_->session_.viewState().probeRunning)
        {
            finish(false);
        }
    }

  private:
    void presentEffect(opa::management::ManagementEffect effect) noexcept
    {
        if (!runtime_)
        {
            finish(false);
            return;
        }

        const auto* completed =
            std::get_if<opa::management::ProbeCompletedEffect>(&effect);
        const opa::management::ManagementViewState state =
            runtime_->session_.viewState();
        const bool presentationCompleted =
            completed != nullptr && completed->result.has_value() &&
            !state.probeRunning && state.presentation.currentState.has_value() &&
            *state.presentation.currentState == opa::domain::CurrentState::NotRunning;
        presentationMarker_.Text(presentationCompleted ? L"probe-complete"
                                                       : L"probe-failed");
        const bool xamlUpdated = presentationRoot_.Children().Size() == 1 &&
                                 presentationMarker_.Text() == L"probe-complete";
        finish(presentationCompleted && xamlUpdated && !closedQueueTaskRan_);
    }

    void finish(const bool succeeded) noexcept
    {
        if (finished_.exchange(true))
        {
            return;
        }
        try
        {
            watchdog_.Stop();
        }
        catch (...)
        {
        }
        if (std::shared_ptr<Runtime> runtime = std::move(runtime_))
        {
            runtime->beginShutdown(result_, succeeded, ownerThreadId_);
        }
        else
        {
            result_->store(70);
            RequestApplicationExit(ownerThreadId_);
        }
    }

    winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcherQueue_{nullptr};
    std::shared_ptr<Runtime> runtime_;
    std::shared_ptr<opa::windows::DispatcherQueueCompletionQueue> closedQueueProbe_;
    std::shared_ptr<std::atomic_int> result_;
    winrt::Microsoft::UI::Xaml::Controls::Grid presentationRoot_{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::TextBlock presentationMarker_{nullptr};
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer watchdog_{nullptr};
    DWORD ownerThreadId_ = 0;
    std::atomic_bool finished_ = false;
    bool closedQueueTaskRan_ = false;
};

struct App::RuntimeState final : std::enable_shared_from_this<App::RuntimeState>
{
    struct ShutdownState final
    {
        std::atomic_bool operationsDrained = false;
        std::function<void()> recordTimeout;
    };

    RuntimeState(
        winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcherQueue,
        winrt::weak_ref<App> ownerValue,
        std::shared_ptr<opa::windows::UiActivationRouterWindows> activationRouterValue)
        : dispatcher(std::move(dispatcherQueue)), owner(std::move(ownerValue)),
          completionQueue(
              std::make_shared<opa::windows::DispatcherQueueCompletionQueue>(
                  dispatcher)),
          runtime(std::make_shared<opa::windows::WindowsApplicationRuntime>(
              completionQueue, [queue = completionQueue] { queue->close(); })),
          activationRouter(std::move(activationRouterValue)),
          activationMailbox(
              activationRouter ? activationRouter->mailbox()
                               : std::make_shared<opa::windows::UiActivationMailbox>()),
          loginUnlockTimer(dispatcher.CreateTimer()),
          ownerThreadId(GetCurrentThreadId())
    {
    }

    ~RuntimeState()
    {
        prepareForUiExit();
    }

    void prepareForUiExit() noexcept
    {
        stopActivationRouting();
        if (GetCurrentThreadId() != ownerThreadId)
        {
            return;
        }
        try
        {
            if (loginUnlockTimer)
            {
                loginUnlockTimer.Stop();
            }
        }
        catch (...)
        {
        }
        loginUnlockTimer = nullptr;
        hideResidentSurface();
        residentSurface.reset();
    }

    void startActivationRouting()
    {
        const std::weak_ptr<RuntimeState> lifetime = weak_from_this();
        activationMailbox->setWakeCallback([lifetime] {
            const std::shared_ptr<RuntimeState> self = lifetime.lock();
            if (!self || self->shutdownStarted.load())
            {
                return;
            }
            static_cast<void>(self->dispatcher.TryEnqueue([lifetime] {
                if (const std::shared_ptr<RuntimeState> queued = lifetime.lock())
                {
                    if (auto application = queued->owner.get())
                    {
                        application->ProcessPendingActivations();
                    }
                }
            }));
        });
    }

    void stopActivationRouting() noexcept
    {
        if (activationMailbox)
        {
            activationMailbox->stop();
        }
        if (activationRouter)
        {
            activationRouter->stop();
        }
    }

    [[nodiscard]] bool showResidentSurface()
    {
        if (!residentSurface)
        {
            const std::weak_ptr<RuntimeState> lifetime = weak_from_this();
            opa::windows::ResidentSurfaceActions actions;
            actions.refresh = [lifetime] {
                if (const std::shared_ptr<RuntimeState> self = lifetime.lock())
                {
                    if (auto application = self->owner.get())
                    {
                        application->RefreshResidentSurface();
                    }
                }
            };
            actions.openManagementWindow = [lifetime] {
                if (const std::shared_ptr<RuntimeState> self = lifetime.lock())
                {
                    if (auto application = self->owner.get())
                    {
                        application->ShowManagementWindow(false, true);
                    }
                }
            };
            actions.unlockNow = [lifetime] {
                if (const std::shared_ptr<RuntimeState> self = lifetime.lock())
                {
                    if (auto application = self->owner.get())
                    {
                        application->UnlockFromResidentSurface();
                    }
                }
            };
            actions.directQuit = [lifetime] {
                if (const std::shared_ptr<RuntimeState> self = lifetime.lock())
                {
                    if (auto application = self->owner.get())
                    {
                        application->RequestDirectQuit();
                    }
                }
            };
            actions.systemShutdown = [lifetime] {
                if (const std::shared_ptr<RuntimeState> self = lifetime.lock())
                {
                    if (auto application = self->owner.get())
                    {
                        application->BeginApplicationShutdown();
                    }
                }
            };
            residentSurface = std::make_unique<opa::windows::WindowsResidentSurface>(
                std::move(actions));
        }
        residentSurface->show();
        return residentSurface->visible();
    }

    void hideResidentSurface() noexcept
    {
        if (residentSurface)
        {
            residentSurface->hide();
        }
    }

    void scheduleLoginUnlock(const int delaySeconds, const int timeoutSeconds)
    {
        if (loginUnlockScheduled || shutdownStarted.load())
        {
            return;
        }
        loginUnlockScheduled = true;
        const std::weak_ptr<RuntimeState> lifetime = weak_from_this();
        loginUnlockTimer.Interval(
            std::chrono::milliseconds(delaySeconds <= 0 ? 1 : delaySeconds * 1000));
        loginUnlockTimer.IsRepeating(false);
        loginUnlockTimer.Tick([lifetime, timeoutSeconds](auto&&, auto&&) {
            const std::shared_ptr<RuntimeState> self = lifetime.lock();
            if (!self || self->shutdownStarted.load())
            {
                return;
            }
            static_cast<void>(self->runtime->requestLoginUnlock(
                std::chrono::seconds(timeoutSeconds)));
        });
        loginUnlockTimer.Start();
    }

    void beginShutdown() noexcept
    {
        if (shutdownStarted.exchange(true))
        {
            return;
        }
        prepareForUiExit();

        const auto state = std::make_shared<ShutdownState>();
        state->recordTimeout = runtime->makeShutdownTimeoutRecorder();
        try
        {
            std::thread([state] {
                std::this_thread::sleep_for(std::chrono::seconds(2));
                if (!state->operationsDrained.load(std::memory_order_acquire))
                {
                    try
                    {
                        const std::function<void()> recordTimeout =
                            state->recordTimeout;
                        std::thread([recordTimeout] {
                            try
                            {
                                recordTimeout();
                            }
                            catch (...)
                            {
                            }
                        }).detach();
                    }
                    catch (...)
                    {
                    }
                }
                static_cast<void>(TerminateProcess(GetCurrentProcess(), 0));
            }).detach();
        }
        catch (...)
        {
            static_cast<void>(TerminateProcess(GetCurrentProcess(), 0));
            return;
        }

        runtime->beginOperationShutdown([state, ownerThreadId = ownerThreadId] {
            state->operationsDrained.store(true, std::memory_order_release);
            RequestApplicationExit(ownerThreadId);
        });
    }

    winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher{nullptr};
    winrt::weak_ref<App> owner;
    std::shared_ptr<opa::windows::DispatcherQueueCompletionQueue> completionQueue;
    std::shared_ptr<opa::windows::WindowsApplicationRuntime> runtime;
    std::shared_ptr<opa::windows::UiActivationRouterWindows> activationRouter;
    std::shared_ptr<opa::windows::UiActivationMailbox> activationMailbox;
    std::unique_ptr<opa::windows::WindowsResidentSurface> residentSurface;
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer loginUnlockTimer{nullptr};
    DWORD ownerThreadId = 0;
    std::atomic_bool shutdownStarted = false;
    bool loginUnlockScheduled = false;
};

App::App() : App(opa::application::LaunchDecision{}, false, {}, {})
{
}

App::App(opa::application::LaunchDecision decision,
         const bool showCompatibilityAdvisory,
         std::shared_ptr<opa::windows::UiActivationRouterWindows> activationRouter,
         std::shared_ptr<std::atomic_int> dispatcherSmokeResult)
    : launchDecision_(decision), showCompatibilityAdvisory_(showCompatibilityAdvisory),
      activationRouter_(std::move(activationRouter)),
      dispatcherSmokeResult_(std::move(dispatcherSmokeResult))
{
#if defined(_DEBUG) && !defined(DISABLE_XAML_GENERATED_BREAK_ON_UNHANDLED_EXCEPTION)
    UnhandledException(
        [](IInspectable const&, UnhandledExceptionEventArgs const& event) {
            if (IsDebuggerPresent())
            {
                auto const message = event.Message();
                static_cast<void>(message);
                __debugbreak();
            }
        });
#endif
}

App::~App()
{
    if (const std::shared_ptr<RuntimeState> state = std::move(runtimeState_))
    {
        state->prepareForUiExit();
    }
}

void App::OnLaunched(LaunchActivatedEventArgs const&)
{
    if (dispatcherSmokeResult_)
    {
        StartDispatcherSmoke();
        return;
    }

    InitializeApplicationRuntime();
}

void App::InitializeApplicationRuntime()
{
    using opa::application::LaunchTarget;

    const auto dispatcher =
        winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
    if (!dispatcher)
    {
        throw winrt::hresult_error(E_UNEXPECTED);
    }
    runtimeState_ = std::make_shared<RuntimeState>(dispatcher, get_weak(),
                                                   std::move(activationRouter_));
    if (!runtimeState_->runtime->lifecycle().configureHidden())
    {
        throw winrt::hresult_error(E_UNEXPECTED);
    }

    const std::weak_ptr<RuntimeState> lifetime = runtimeState_;
    runtimeState_->runtime->setLifecycleEffectSink(
        [lifetime](opa::management::ManagementEffect effect) {
            const auto* completed =
                std::get_if<opa::management::UnlockCompletedEffect>(&effect);
            if (const std::shared_ptr<RuntimeState> state = lifetime.lock())
            {
                if (auto application = state->owner.get())
                {
                    application->RefreshResidentSurface();
                    if (completed != nullptr && state->residentSurface)
                    {
                        const bool residentRequest =
                            completed->origin ==
                            opa::management::ManagementUnlockOrigin::ResidentSurface;
                        const bool failed = !completed->result.has_value();
                        if (residentRequest || failed)
                        {
                            const std::string title = UnlockCompletionNotificationTitle(
                                residentRequest, failed);
                            const std::string message =
                                failed ? UnlockErrorNotificationText(
                                             completed->result.error().code)
                                       : ResourceUtf8(
                                             L"Notification.Message.UnlockComplete");
                            state->residentSurface->notify(title, message, failed);
                        }
                    }
                    if (completed != nullptr && completed->exitWhenComplete)
                    {
                        application->BeginApplicationShutdown();
                    }
                }
            }
        });
    runtimeState_->startActivationRouting();

    const opa::management::ManagementEntryIntent entryIntent =
        launchDecision_.target == LaunchTarget::ManagementSetup
            ? opa::management::ManagementEntryIntent::SetupCommand
        : launchDecision_.target == LaunchTarget::ResidentHost
            ? opa::management::ManagementEntryIntent::ResidentReopen
        : launchDecision_.request.implicit
            ? opa::management::ManagementEntryIntent::ManualOpen
            : opa::management::ManagementEntryIntent::GuiCommand;
    auto initialized = runtimeState_->runtime->initialize(entryIntent);

    if (launchDecision_.target == LaunchTarget::ResidentHost)
    {
        if (!EnterResidentMode())
        {
            BeginApplicationShutdown();
        }
        if (launchDecision_.startup.automaticUnlock && initialized)
        {
            runtimeState_->scheduleLoginUnlock(
                initialized->settings.loginDelaySeconds,
                initialized->settings.unlockTimeoutSeconds);
        }
    }
    else
    {
        ShowManagementWindow(launchDecision_.target == LaunchTarget::ManagementSetup);
    }

    if (initialized)
    {
        std::fill(initialized->settings.password.begin(),
                  initialized->settings.password.end(), '\0');
        initialized->settings.password.clear();
    }
}

void App::ProcessPendingActivations() noexcept
{
    try
    {
        if (!runtimeState_ || runtimeState_->runtime->lifecycle().stopping() ||
            !runtimeState_->activationMailbox)
        {
            return;
        }
        for (const opa::application::LaunchRequest request :
             runtimeState_->activationMailbox->drain())
        {
            const opa::application::StartupPlan startup = opa::application::PlanStartup(
                runtimeState_->runtime->session().state().savedSettings);
            const opa::application::LaunchDecision decision =
                opa::application::ClassifyLaunch(request, startup);
            switch (decision.target)
            {
            case opa::application::LaunchTarget::ManagementOverview:
                ShowManagementWindow(
                    false, runtimeState_->runtime->lifecycle().presence() ==
                               opa::application::ApplicationPresence::ResidentSurface);
                break;
            case opa::application::LaunchTarget::ManagementSetup:
                ShowManagementWindow(true);
                break;
            case opa::application::LaunchTarget::ResidentHost:
                if (!window_)
                {
                    static_cast<void>(EnterResidentMode());
                }
                if (decision.startup.automaticUnlock)
                {
                    const opa::domain::AppSettings& settings =
                        runtimeState_->runtime->session().state().savedSettings;
                    runtimeState_->scheduleLoginUnlock(settings.loginDelaySeconds,
                                                       settings.unlockTimeoutSeconds);
                }
                break;
            case opa::application::LaunchTarget::Headless:
                break;
            }
        }
    }
    catch (...)
    {
    }
}

void App::ShowManagementWindow(const bool setupIntent, const bool residentReopen)
{
    if (!runtimeState_)
    {
        return;
    }
    auto& lifecycle = runtimeState_->runtime->lifecycle();
    const bool wasResident =
        lifecycle.presence() == opa::application::ApplicationPresence::ResidentSurface;
    if (!lifecycle.showManagementWindow(setupIntent))
    {
        return;
    }
    const opa::management::ManagementEntryIntent entryIntent =
        setupIntent      ? opa::management::ManagementEntryIntent::SetupCommand
        : residentReopen ? opa::management::ManagementEntryIntent::ResidentReopen
                         : opa::management::ManagementEntryIntent::GuiCommand;
    try
    {
        runtimeState_->runtime->enter(entryIntent);
        if (!window_)
        {
            const bool showCompatibilityAdvisory = showCompatibilityAdvisory_;
            const auto owner = get_weak();
            MainWindowActions actions;
            actions.enterResidentMode = [owner] {
                if (auto application = owner.get())
                {
                    return application->EnterResidentMode();
                }
                return false;
            };
            actions.beginApplicationShutdown = [owner] {
                if (auto application = owner.get())
                {
                    application->BeginApplicationShutdown();
                }
            };
            actions.windowClosed = [owner] {
                if (auto application = owner.get())
                {
                    application->ManagementWindowClosed();
                }
            };
            const auto implementation = winrt::make_self<MainWindow>(
                showCompatibilityAdvisory, setupIntent, runtimeState_->runtime,
                std::move(actions), entryIntent);
            const auto windowLifetime = implementation->get_weak();
            requestWindowDirectQuit_ = [windowLifetime] {
                if (auto window = windowLifetime.get())
                {
                    window->RequestDirectQuit();
                }
            };
            closeWindowForShutdown_ = [windowLifetime] {
                if (auto window = windowLifetime.get())
                {
                    window->CloseForApplicationShutdown();
                }
            };
            window_ = implementation.as<Microsoft::UI::Xaml::Window>();
        }
        window_.Activate();
        showCompatibilityAdvisory_ = false;
        runtimeState_->hideResidentSurface();
    }
    catch (...)
    {
        if (wasResident)
        {
            static_cast<void>(lifecycle.enterResidentMode());
        }
        throw;
    }
}

bool App::EnterResidentMode() noexcept
{
    if (!runtimeState_ || !runtimeState_->runtime->lifecycle().enterResidentMode())
    {
        return false;
    }
    try
    {
        const bool visible = runtimeState_->showResidentSurface();
        RefreshResidentSurface();
        if (!visible && window_)
        {
            static_cast<void>(
                runtimeState_->runtime->lifecycle().showManagementWindow(false));
        }
        return visible;
    }
    catch (...)
    {
        if (window_)
        {
            static_cast<void>(
                runtimeState_->runtime->lifecycle().showManagementWindow(false));
        }
        return false;
    }
}

void App::UnlockFromResidentSurface() noexcept
{
    if (!runtimeState_ || runtimeState_->runtime->lifecycle().stopping())
    {
        return;
    }
    const opa::management::ManagementPresentationState& state =
        runtimeState_->runtime->session().state();
    if (!state.settingsUsable || !state.settingsExist ||
        state.savedSettings.password.empty() || state.probeRunning ||
        state.unlockRunning)
    {
        RefreshResidentSurface();
        return;
    }
    opa::management::ManagementUnlockRequest request;
    request.origin = opa::management::ManagementUnlockOrigin::ResidentSurface;
    request.timeoutOverride =
        std::chrono::seconds(state.savedSettings.unlockTimeoutSeconds);
    static_cast<void>(
        runtimeState_->runtime->session().startUnlock(std::move(request)));
    RefreshResidentSurface();
}

void App::RefreshResidentSurface() noexcept
{
    if (!runtimeState_ || !runtimeState_->residentSurface ||
        !runtimeState_->residentSurface->visible())
    {
        return;
    }
    try
    {
        const opa::management::ManagementPresentationState& state =
            runtimeState_->runtime->session().state();
        opa::windows::ResidentSurfacePresentation presentation;
        presentation.unlockEnabled = state.settingsUsable && state.settingsExist &&
                                     !state.savedSettings.password.empty() &&
                                     !state.probeRunning && !state.unlockRunning;
        presentation.lastResult = state.lastResultError
                                      ? ResourceUtf8(L"LastResult.Unavailable")
                                      : ResidentLastResultText(state.lastResult);
        runtimeState_->residentSurface->update(presentation);
    }
    catch (...)
    {
    }
}

void App::RequestDirectQuit() noexcept
{
    if (runtimeState_ && runtimeState_->runtime->lifecycle().stopping())
    {
        return;
    }
    if (window_ && requestWindowDirectQuit_)
    {
        try
        {
            requestWindowDirectQuit_();
            return;
        }
        catch (...)
        {
        }
    }
    BeginApplicationShutdown();
}

void App::ManagementWindowClosed() noexcept
{
    window_ = nullptr;
    requestWindowDirectQuit_ = {};
    closeWindowForShutdown_ = {};
}

void App::BeginApplicationShutdown() noexcept
{
    if (!runtimeState_ || !runtimeState_->runtime->lifecycle().beginShutdown())
    {
        return;
    }
    runtimeState_->prepareForUiExit();
    const std::function<void()> closeWindow = closeWindowForShutdown_;
    requestWindowDirectQuit_ = {};
    closeWindowForShutdown_ = {};
    if (window_ && closeWindow)
    {
        try
        {
            closeWindow();
        }
        catch (...)
        {
        }
    }
    runtimeState_->beginShutdown();
}

void App::StartDispatcherSmoke() noexcept
{
    try
    {
        const auto dispatcherQueue =
            winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        if (!dispatcherQueue)
        {
            dispatcherSmokeResult_->store(70);
            ExitApplication();
            return;
        }
        dispatcherSmokeState_ = std::make_shared<DispatcherSmokeState>(
            dispatcherQueue, dispatcherSmokeResult_);
        dispatcherSmokeState_->start();
    }
    catch (...)
    {
        dispatcherSmokeResult_->store(70);
        ExitApplication();
    }
}

} // namespace winrt::VaultAutoUnlock::implementation
