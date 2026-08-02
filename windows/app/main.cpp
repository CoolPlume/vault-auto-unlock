#include "App.xaml.h"
#include "pch.h"

#include "app/windows/ui_activation_router_windows.h"
#include "application/launch/launch_plan.h"
#include "platform/windows/application_windows.h"
#include "platform/windows/resources.h"
#include "platform/windows/settings_windows.h"
#include "platform/windows/windows_compatibility.h"
#include "secure_storage.h"

#include <commctrl.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>

#include <wil/resource.h>

namespace
{

constexpr wchar_t kUiHostInstanceKey[] = L"VaultAutoUnlock.UIHost.v1";

class CommandLineArguments final
{
  public:
    CommandLineArguments() noexcept
        : values_(CommandLineToArgvW(GetCommandLineW(), &count_))
    {
    }

    CommandLineArguments(const CommandLineArguments&) = delete;
    CommandLineArguments& operator=(const CommandLineArguments&) = delete;

    ~CommandLineArguments()
    {
        if (values_ != nullptr)
        {
            LocalFree(values_);
        }
    }

    [[nodiscard]] bool valid() const noexcept
    {
        return values_ != nullptr && count_ > 0;
    }

    [[nodiscard]] int count() const noexcept
    {
        return count_;
    }

    [[nodiscard]] wchar_t** values() const noexcept
    {
        return values_;
    }

  private:
    int count_ = 0;
    wchar_t** values_ = nullptr;
};

[[nodiscard]] std::string NormalizeCommand(const std::wstring_view command)
{
    std::string result;
    result.reserve(command.size());
    for (const wchar_t character : command)
    {
        if (static_cast<unsigned int>(character) > 0x7f)
        {
            return {};
        }
        result.push_back(
            static_cast<char>(std::tolower(static_cast<unsigned char>(character))));
    }
    return result;
}

[[nodiscard]] bool IsHeadlessSmokeCommand(
    const CommandLineArguments& arguments) noexcept
{
    return arguments.count() == 2 &&
           _wcsicmp(arguments.values()[1], L"headless-smoke") == 0;
}

[[nodiscard]] bool IsDispatcherSmokeCommand(
    const CommandLineArguments& arguments) noexcept
{
    return arguments.count() == 2 &&
           _wcsicmp(arguments.values()[1], L"dispatcher-smoke") == 0;
}

void WriteHeadlessSmokeResult() noexcept
{
    constexpr char message[] = "headless-smoke:ok\r\n";
    const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (output == nullptr || output == INVALID_HANDLE_VALUE)
    {
        return;
    }

    DWORD written = 0;
    static_cast<void>(WriteFile(
        output, message, static_cast<DWORD>(sizeof(message) - 1), &written, nullptr));
}

void ReportXamlBootstrapFailure(
    const opa::application::LaunchDecision& decision) noexcept
{
    opa::WriteStatus(L"fatal_Xaml");
    if (decision.target == opa::application::LaunchTarget::ResidentHost)
    {
        return;
    }

    static_cast<void>(TaskDialog(nullptr, GetModuleHandleW(nullptr),
                                 MAKEINTRESOURCEW(IDS_BOOTSTRAP_WINDOW_TITLE),
                                 MAKEINTRESOURCEW(IDS_BOOTSTRAP_FAILURE_TITLE),
                                 MAKEINTRESOURCEW(IDS_BOOTSTRAP_FAILURE_BODY),
                                 TDCBF_CLOSE_BUTTON, TD_ERROR_ICON, nullptr));
}

void RedirectActivationFromMta(
    const winrt::Microsoft::Windows::AppLifecycle::AppInstance& targetInstance,
    const winrt::Microsoft::Windows::AppLifecycle::AppActivationArguments&
        activationArguments)
{
    // AppActivationArguments must be captured before key registration. The
    // Windows App SDK single-instance contract obtains the activation request
    // from the current instance first, then redirects it to the registered
    // instance. Agile references make both WinRT values safe to consume from
    // the MTA thread used to wait for the async operation.
    const winrt::agile_ref<winrt::Microsoft::Windows::AppLifecycle::AppInstance>
        agileTargetInstance(targetInstance);
    const winrt::agile_ref<
        winrt::Microsoft::Windows::AppLifecycle::AppActivationArguments>
        agileActivationArguments(activationArguments);
    std::exception_ptr failure;
    std::thread redirectThread([
        &failure,
        agileTargetInstance,
        agileActivationArguments] {
        try
        {
            const auto apartment = wil::CoInitializeEx(COINIT_MULTITHREADED);
            agileTargetInstance.get()
                .RedirectActivationToAsync(agileActivationArguments.get())
                .get();
        }
        catch (...)
        {
            failure = std::current_exception();
        }
    });
    redirectThread.join();
    if (failure)
    {
        std::rethrow_exception(failure);
    }
}

[[nodiscard]] int RunXamlHost(const opa::application::LaunchDecision& decision,
                              const bool compatibilityAdvisory)
{
    try
    {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        const auto current =
            winrt::Microsoft::Windows::AppLifecycle::AppInstance::GetCurrent();
        const auto activationArguments = current.GetActivatedEventArgs();
        const auto registered =
            winrt::Microsoft::Windows::AppLifecycle::AppInstance::FindOrRegisterForKey(
                kUiHostInstanceKey);
        if (!registered.IsCurrent())
        {
            RedirectActivationFromMta(registered, activationArguments);
            return 0;
        }
        const auto activationRouter =
            std::make_shared<opa::windows::UiActivationRouterWindows>(registered);
        winrt::Microsoft::UI::Xaml::Application::Start(
            [decision, compatibilityAdvisory, activationRouter](auto&&) {
                winrt::make<winrt::VaultAutoUnlock::implementation::App>(
                    decision, compatibilityAdvisory, activationRouter);
            });
        return 0;
    }
    catch (...)
    {
        ReportXamlBootstrapFailure(decision);
        return 70;
    }
}

[[nodiscard]] int RunDispatcherSmokeHost()
{
    const auto result = std::make_shared<std::atomic_int>(70);
    try
    {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        winrt::Microsoft::UI::Xaml::Application::Start([result](auto&&) {
            winrt::make<winrt::VaultAutoUnlock::implementation::App>(
                opa::application::LaunchDecision{}, false,
                std::shared_ptr<opa::windows::UiActivationRouterWindows>{}, result);
        });
        return result->load();
    }
    catch (...)
    {
        return 70;
    }
}

class WindowsLaunchExecutor final : public opa::application::LaunchExecutor
{
  public:
    WindowsLaunchExecutor(const CommandLineArguments& arguments,
                          const bool compatibilityAdvisoryRequired) noexcept
        : arguments_(arguments),
          compatibilityAdvisoryRequired_(compatibilityAdvisoryRequired)
    {
    }

    int runHeadless(const opa::application::LaunchDecision& decision) override
    {
        if (opa::windows::SelectCompatibilityAdvisoryTarget(
                compatibilityAdvisoryRequired_, decision) ==
            opa::windows::CompatibilityAdvisoryTarget::StandardError)
        {
            opa::windows::WriteCompatibilityAdvisoryToStandardError();
        }
        return opa::platform::RunHeadless(arguments_.count(), arguments_.values(),
                                          decision.request.command);
    }

    int runUiHosted(const opa::application::LaunchDecision& decision) override
    {
        const bool showAdvisory =
            opa::windows::SelectCompatibilityAdvisoryTarget(
                compatibilityAdvisoryRequired_, decision) ==
            opa::windows::CompatibilityAdvisoryTarget::ManagementWindow;
        return RunXamlHost(decision, showAdvisory);
    }

  private:
    const CommandLineArguments& arguments_;
    bool compatibilityAdvisoryRequired_ = false;
};

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    const CommandLineArguments arguments;
    if (!arguments.valid())
    {
        opa::WriteStatus(L"fatal_Arguments");
        return 70;
    }

    std::optional<std::string> command;
    if (arguments.count() > 1)
    {
        command = NormalizeCommand(arguments.values()[1]);
    }
    const auto request = opa::application::ParseLaunchRequest(
        command ? std::optional<std::string_view>(*command) : std::nullopt);

    // This gate deliberately runs before any settings access or XAML bootstrap.
    // An unavailable version probe is treated conservatively as unsupported.
    const opa::windows::WindowsSupportLevel support =
        opa::windows::EvaluateWindowsSupport(opa::windows::CurrentWindowsVersion());
    if (support == opa::windows::WindowsSupportLevel::Unsupported)
    {
        if (request.command == opa::application::LaunchCommand::Gui ||
            request.command == opa::application::LaunchCommand::Setup)
        {
            opa::windows::ShowUnsupportedWindowsDialog();
        }
        else
        {
            opa::windows::WriteUnsupportedWindowsToStandardError();
        }
        return 69;
    }

    if (IsHeadlessSmokeCommand(arguments))
    {
        WriteHeadlessSmokeResult();
        return 0;
    }
    if (IsDispatcherSmokeCommand(arguments))
    {
        return RunDispatcherSmokeHost();
    }

    opa::application::StartupPlan startup;
    if (request.command == opa::application::LaunchCommand::Startup)
    {
        auto loaded = opa::windows::LoadSettings();
        if (loaded.status == opa::windows::SettingsLoadStatus::Loaded)
        {
            startup = opa::application::PlanStartup(loaded.settings);
            std::fill(loaded.settings.password.begin(), loaded.settings.password.end(),
                      '\0');
            loaded.settings.password.clear();
        }
    }

    const auto decision = opa::application::ClassifyLaunch(request, startup);
    WindowsLaunchExecutor executor(
        arguments, support == opa::windows::WindowsSupportLevel::Advisory);
    return opa::application::DispatchLaunch(decision, executor);
}
