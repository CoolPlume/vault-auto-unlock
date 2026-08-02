#pragma once

#include "domain/settings.h"

#include <optional>
#include <string_view>

namespace opa::application
{

enum class LaunchCommand
{
    Gui,
    Setup,
    Tray,
    Startup,
    Probe,
    Test,
    AutoUnlock,
    Invalid,
};

struct LaunchRequest
{
    LaunchCommand command = LaunchCommand::Gui;
    bool implicit = true;
};

struct StartupPlan
{
    bool residentMode = false;
    bool automaticUnlock = false;
    bool exitAfterUnlock = false;
};

enum class LaunchTarget
{
    Headless,
    ManagementOverview,
    ManagementSetup,
    ResidentHost,
};

struct LaunchDecision
{
    LaunchTarget target = LaunchTarget::ManagementOverview;
    LaunchRequest request;
    StartupPlan startup;
};

class LaunchExecutor
{
  public:
    virtual ~LaunchExecutor() = default;

    [[nodiscard]] virtual int runHeadless(const LaunchDecision& decision) = 0;
    [[nodiscard]] virtual int runUiHosted(const LaunchDecision& decision) = 0;
};

[[nodiscard]] LaunchCommand ParseLaunchCommand(std::string_view command) noexcept;
[[nodiscard]] LaunchRequest ParseLaunchRequest(
    std::optional<std::string_view> command) noexcept;
[[nodiscard]] StartupPlan PlanStartup(const domain::AppSettings& settings) noexcept;
[[nodiscard]] LaunchDecision ClassifyLaunch(LaunchRequest request,
                                            StartupPlan startup = {}) noexcept;
[[nodiscard]] int DispatchLaunch(const LaunchDecision& decision,
                                 LaunchExecutor& executor);

} // namespace opa::application
