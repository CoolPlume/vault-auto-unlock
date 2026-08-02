#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include <shellapi.h>

#include "app/windows/ui_activation_router_windows.h"

#include "application/launch/launch_plan.h"

#include <atomic>
#include <cctype>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.Foundation.h>

namespace opa::windows
{
namespace
{

class LocalCommandLineArguments final
{
  public:
    explicit LocalCommandLineArguments(const wchar_t* commandLine) noexcept
        : values_(CommandLineToArgvW(commandLine, &count_))
    {
    }

    ~LocalCommandLineArguments()
    {
        if (values_ != nullptr)
        {
            LocalFree(values_);
        }
    }

    LocalCommandLineArguments(const LocalCommandLineArguments&) = delete;
    LocalCommandLineArguments& operator=(const LocalCommandLineArguments&) = delete;

    [[nodiscard]] bool valid() const noexcept
    {
        return values_ != nullptr && count_ > 0;
    }

    [[nodiscard]] int count() const noexcept
    {
        return count_;
    }

    [[nodiscard]] const wchar_t* operator[](const int index) const noexcept
    {
        return values_[index];
    }

  private:
    int count_ = 0;
    wchar_t** values_ = nullptr;
};

[[nodiscard]] std::string NormalizeActivationCommand(const std::wstring_view command)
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

[[nodiscard]] std::optional<application::LaunchRequest> RequestFromActivation(
    const winrt::Microsoft::Windows::AppLifecycle::AppActivationArguments&
        activation) noexcept
{
    try
    {
        using winrt::Microsoft::Windows::AppLifecycle::ExtendedActivationKind;
        winrt::hstring arguments;
        if (activation.Kind() == ExtendedActivationKind::CommandLineLaunch)
        {
            const auto commandLine =
                activation.Data()
                    .try_as<winrt::Windows::ApplicationModel::Activation::
                                CommandLineActivatedEventArgs>();
            if (!commandLine)
            {
                return std::nullopt;
            }
            arguments = commandLine.Operation().Arguments();
        }
        else if (activation.Kind() == ExtendedActivationKind::Launch)
        {
            const auto launch =
                activation.Data()
                    .try_as<winrt::Windows::ApplicationModel::Activation::
                                LaunchActivatedEventArgs>();
            if (!launch)
            {
                return std::nullopt;
            }
            arguments = launch.Arguments();
        }
        else
        {
            return std::nullopt;
        }

        if (arguments.empty())
        {
            return application::ParseLaunchRequest(std::nullopt);
        }

        const LocalCommandLineArguments values(arguments.c_str());
        if (!values.valid())
        {
            return std::nullopt;
        }

        std::optional<std::string> parsedCommand;
        for (int index = 0; index < values.count(); ++index)
        {
            std::string candidate = NormalizeActivationCommand(values[index]);
            const application::LaunchCommand command =
                application::ParseLaunchCommand(candidate);
            if (command != application::LaunchCommand::Invalid)
            {
                parsedCommand = std::move(candidate);
                break;
            }
        }

        return application::ParseLaunchRequest(
            parsedCommand ? std::optional<std::string_view>(*parsedCommand)
                          : std::nullopt);
    }
    catch (...)
    {
        return std::nullopt;
    }
}

} // namespace

struct UiActivationRouterWindows::Impl final
{
    struct RoutingState final
    {
        void route(
            const winrt::Microsoft::Windows::AppLifecycle::AppActivationArguments&
                activation) noexcept
        {
            if (stopped.load(std::memory_order_acquire))
            {
                return;
            }

            const std::optional<application::LaunchRequest> request =
                RequestFromActivation(activation);
            if (!request || stopped.load(std::memory_order_acquire))
            {
                return;
            }

            try
            {
                static_cast<void>(activationMailbox->enqueue(*request));
            }
            catch (...)
            {
            }
        }

        void stop() noexcept
        {
            if (!stopped.exchange(true, std::memory_order_acq_rel))
            {
                activationMailbox->stop();
            }
        }

        std::shared_ptr<UiActivationMailbox> activationMailbox =
            std::make_shared<UiActivationMailbox>();
        std::atomic_bool stopped = false;
    };

    explicit Impl(winrt::Microsoft::Windows::AppLifecycle::AppInstance appInstanceValue)
        : appInstance(std::move(appInstanceValue)),
          state(std::make_shared<RoutingState>())
    {
        if (!appInstance)
        {
            throw winrt::hresult_invalid_argument(
                L"An AppInstance is required for activation routing.");
        }

        const std::weak_ptr<RoutingState> lifetime = state;
        activationToken = appInstance.Activated(
            [lifetime](
                auto&&,
                const winrt::Microsoft::Windows::AppLifecycle::AppActivationArguments&
                    activation) noexcept {
                if (const std::shared_ptr<RoutingState> locked = lifetime.lock())
                {
                    locked->route(activation);
                }
            });
        activationRegistered = true;
    }

    ~Impl()
    {
        stop();
    }

    void stop() noexcept
    {
        state->stop();

        const std::scoped_lock lock(registrationMutex);
        if (!activationRegistered || !appInstance)
        {
            return;
        }
        try
        {
            appInstance.Activated(activationToken);
        }
        catch (...)
        {
        }
        activationRegistered = false;
    }

    winrt::Microsoft::Windows::AppLifecycle::AppInstance appInstance{nullptr};
    std::shared_ptr<RoutingState> state;
    std::mutex registrationMutex;
    winrt::event_token activationToken{};
    bool activationRegistered = false;
};

UiActivationRouterWindows::UiActivationRouterWindows(
    winrt::Microsoft::Windows::AppLifecycle::AppInstance appInstance)
    : impl_(std::make_unique<Impl>(std::move(appInstance)))
{
}

UiActivationRouterWindows::~UiActivationRouterWindows()
{
    stop();
}

std::shared_ptr<UiActivationMailbox> UiActivationRouterWindows::mailbox() const noexcept
{
    return impl_ ? impl_->state->activationMailbox : nullptr;
}

void UiActivationRouterWindows::stop() noexcept
{
    if (impl_)
    {
        impl_->stop();
    }
}

} // namespace opa::windows
