#include "application/launch/launch_plan.h"

namespace opa::application
{

LaunchCommand ParseLaunchCommand(const std::string_view command) noexcept
{
    if (command == "gui")
    {
        return LaunchCommand::Gui;
    }
    if (command == "setup")
    {
        return LaunchCommand::Setup;
    }
    if (command == "tray")
    {
        return LaunchCommand::Tray;
    }
    if (command == "startup")
    {
        return LaunchCommand::Startup;
    }
    if (command == "probe")
    {
        return LaunchCommand::Probe;
    }
    if (command == "test")
    {
        return LaunchCommand::Test;
    }
    if (command == "autounlock")
    {
        return LaunchCommand::AutoUnlock;
    }
    return LaunchCommand::Invalid;
}

LaunchRequest ParseLaunchRequest(const std::optional<std::string_view> command) noexcept
{
    if (!command)
    {
        return LaunchRequest{};
    }
    return LaunchRequest{ParseLaunchCommand(*command), false};
}

StartupPlan PlanStartup(const domain::AppSettings& settings) noexcept
{
    StartupPlan result;
    result.residentMode = settings.residentStartup;
    result.automaticUnlock =
        settings.loginUnlock && settings.plaintextRiskAcknowledged;
    result.exitAfterUnlock = result.automaticUnlock && !settings.residentStartup;
    return result;
}

LaunchDecision ClassifyLaunch(const LaunchRequest request,
                              const StartupPlan startup) noexcept
{
    LaunchTarget target = LaunchTarget::Headless;
    switch (request.command)
    {
    case LaunchCommand::Gui:
        target = LaunchTarget::ManagementOverview;
        break;
    case LaunchCommand::Setup:
        target = LaunchTarget::ManagementSetup;
        break;
    case LaunchCommand::Tray:
        target = LaunchTarget::ResidentHost;
        break;
    case LaunchCommand::Startup:
        target =
            startup.residentMode ? LaunchTarget::ResidentHost : LaunchTarget::Headless;
        break;
    case LaunchCommand::Probe:
    case LaunchCommand::Test:
    case LaunchCommand::AutoUnlock:
    case LaunchCommand::Invalid:
        target = LaunchTarget::Headless;
        break;
    }
    return LaunchDecision{target, request, startup};
}

int DispatchLaunch(const LaunchDecision& decision, LaunchExecutor& executor)
{
    if (decision.target == LaunchTarget::Headless)
    {
        return executor.runHeadless(decision);
    }
    return executor.runUiHosted(decision);
}

} // namespace opa::application
