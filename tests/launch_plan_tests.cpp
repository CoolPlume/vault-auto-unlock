#include "app/windows/application_runtime_windows.h"
#include "application/launch/launch_plan.h"

#include <chrono>
#include <iostream>
#include <optional>
#include <string_view>
#include <vector>

namespace
{

using namespace std::chrono_literals;

int failures = 0;

#define CHECK(condition)                                                               \
    do                                                                                 \
    {                                                                                  \
        if (!(condition))                                                              \
        {                                                                              \
            std::cerr << __FILE__ << ':' << __LINE__                                   \
                      << ": CHECK failed: " << #condition << '\n';                     \
            ++failures;                                                                \
        }                                                                              \
    } while (false)

void TestLaunchPlanContract()
{
    using opa::application::LaunchCommand;
    using opa::application::LaunchTarget;

    const auto implicit = opa::application::ParseLaunchRequest(std::nullopt);
    CHECK(implicit.command == LaunchCommand::Gui);
    CHECK(implicit.implicit);

    const auto explicitGui = opa::application::ParseLaunchRequest("gui");
    CHECK(explicitGui.command == LaunchCommand::Gui);
    CHECK(!explicitGui.implicit);

    const auto invalid = opa::application::ParseLaunchRequest("unknown");
    CHECK(invalid.command == LaunchCommand::Invalid);
    CHECK(!invalid.implicit);

    CHECK(opa::application::ParseLaunchCommand("gui") == LaunchCommand::Gui);
    CHECK(opa::application::ParseLaunchCommand("setup") == LaunchCommand::Setup);
    CHECK(opa::application::ParseLaunchCommand("tray") == LaunchCommand::Tray);
    CHECK(opa::application::ParseLaunchCommand("startup") == LaunchCommand::Startup);
    CHECK(opa::application::ParseLaunchCommand("probe") == LaunchCommand::Probe);
    CHECK(opa::application::ParseLaunchCommand("test") == LaunchCommand::Test);
    CHECK(opa::application::ParseLaunchCommand("autounlock") ==
          LaunchCommand::AutoUnlock);
    CHECK(opa::application::ParseLaunchCommand("unknown") == LaunchCommand::Invalid);

    opa::domain::AppSettings settings;
    auto plan = opa::application::PlanStartup(settings);
    CHECK(!plan.residentMode);
    CHECK(!plan.automaticUnlock);
    CHECK(!plan.exitAfterUnlock);

    settings.loginUnlock = true;
    plan = opa::application::PlanStartup(settings);
    CHECK(!plan.residentMode);
    CHECK(!plan.automaticUnlock);
    CHECK(!plan.exitAfterUnlock);

    settings.plaintextRiskAcknowledged = true;
    plan = opa::application::PlanStartup(settings);
    CHECK(!plan.residentMode);
    CHECK(plan.automaticUnlock);
    CHECK(plan.exitAfterUnlock);

    settings.residentStartup = true;
    plan = opa::application::PlanStartup(settings);
    CHECK(plan.residentMode);
    CHECK(plan.automaticUnlock);
    CHECK(!plan.exitAfterUnlock);

    settings.loginUnlock = false;
    plan = opa::application::PlanStartup(settings);
    CHECK(plan.residentMode);
    CHECK(!plan.automaticUnlock);
    CHECK(!plan.exitAfterUnlock);

    CHECK(opa::application::ClassifyLaunch(implicit).target ==
          LaunchTarget::ManagementOverview);
    CHECK(opa::application::ClassifyLaunch(explicitGui).target ==
          LaunchTarget::ManagementOverview);
    CHECK(
        opa::application::ClassifyLaunch(opa::application::ParseLaunchRequest("setup"))
            .target == LaunchTarget::ManagementSetup);
    CHECK(opa::application::ClassifyLaunch(opa::application::ParseLaunchRequest("tray"))
              .target == LaunchTarget::ResidentHost);

    for (const std::string_view command : {"probe", "test", "autounlock", "unknown"})
    {
        CHECK(opa::application::ClassifyLaunch(
                  opa::application::ParseLaunchRequest(command))
                  .target == LaunchTarget::Headless);
    }

    const auto startup = opa::application::ParseLaunchRequest("startup");
    auto decision = opa::application::ClassifyLaunch(startup, {});
    CHECK(decision.target == LaunchTarget::Headless);
    CHECK(decision.request.command == LaunchCommand::Startup);
    CHECK(!decision.startup.residentMode);

    const opa::application::StartupPlan loginUnlockOnly{
        .residentMode = false, .automaticUnlock = true, .exitAfterUnlock = true};
    decision = opa::application::ClassifyLaunch(startup, loginUnlockOnly);
    CHECK(decision.target == LaunchTarget::Headless);
    CHECK(decision.startup.automaticUnlock);
    CHECK(decision.startup.exitAfterUnlock);

    const opa::application::StartupPlan residentOnly{
        .residentMode = true, .automaticUnlock = false, .exitAfterUnlock = false};
    decision = opa::application::ClassifyLaunch(startup, residentOnly);
    CHECK(decision.target == LaunchTarget::ResidentHost);
    CHECK(decision.startup.residentMode);

    const opa::application::StartupPlan residentAndLoginUnlock{
        .residentMode = true, .automaticUnlock = true, .exitAfterUnlock = false};
    decision = opa::application::ClassifyLaunch(startup, residentAndLoginUnlock);
    CHECK(decision.target == LaunchTarget::ResidentHost);
    CHECK(decision.startup.automaticUnlock);
}

class FakeLaunchExecutor final : public opa::application::LaunchExecutor
{
  public:
    [[nodiscard]] int runHeadless(
        const opa::application::LaunchDecision& decision) override
    {
        ++headlessRuns;
        lastTarget = decision.target;
        return headlessExitCode;
    }

    [[nodiscard]] int runUiHosted(
        const opa::application::LaunchDecision& decision) override
    {
        ++uiRuns;
        lastTarget = decision.target;
        return uiExitCode;
    }

    int headlessExitCode = 64;
    int uiExitCode = 17;
    int headlessRuns = 0;
    int uiRuns = 0;
    std::optional<opa::application::LaunchTarget> lastTarget;
};

void TestLaunchDispatchContract()
{
    using opa::application::ClassifyLaunch;
    using opa::application::DispatchLaunch;
    using opa::application::LaunchTarget;
    using opa::application::ParseLaunchRequest;
    using opa::application::StartupPlan;

    FakeLaunchExecutor executor;
    for (const auto& decision : {ClassifyLaunch(ParseLaunchRequest("probe")),
                                 ClassifyLaunch(ParseLaunchRequest("test")),
                                 ClassifyLaunch(ParseLaunchRequest("autounlock")),
                                 ClassifyLaunch(ParseLaunchRequest("unknown")),
                                 ClassifyLaunch(ParseLaunchRequest("startup")),
                                 ClassifyLaunch(ParseLaunchRequest("startup"),
                                                StartupPlan{false, true, true})})
    {
        CHECK(DispatchLaunch(decision, executor) == 64);
        CHECK(executor.lastTarget == LaunchTarget::Headless);
    }
    CHECK(executor.headlessRuns == 6);
    CHECK(executor.uiRuns == 0);

    for (const auto& decision : {ClassifyLaunch(ParseLaunchRequest(std::nullopt)),
                                 ClassifyLaunch(ParseLaunchRequest("gui")),
                                 ClassifyLaunch(ParseLaunchRequest("setup")),
                                 ClassifyLaunch(ParseLaunchRequest("tray")),
                                 ClassifyLaunch(ParseLaunchRequest("startup"),
                                                StartupPlan{true, false, false}),
                                 ClassifyLaunch(ParseLaunchRequest("startup"),
                                                StartupPlan{true, true, false})})
    {
        CHECK(DispatchLaunch(decision, executor) == 17);
        CHECK(decision.target != LaunchTarget::Headless);
    }
    CHECK(executor.headlessRuns == 6);
    CHECK(executor.uiRuns == 6);

    // Dispatch owns no exit-code semantics; these values mirror the CLI contract.
    constexpr int successExitCode = 0;
    constexpr int failureExitCode = 4;
    constexpr int cancelledExitCode = 14;
    constexpr int timeoutExitCode = 7;
    const auto headlessDecision = ClassifyLaunch(ParseLaunchRequest("autounlock"));
    const auto uiDecision = ClassifyLaunch(ParseLaunchRequest("setup"));
    const std::vector<int> forwardedExitCodes{successExitCode, failureExitCode,
                                              cancelledExitCode, timeoutExitCode};

    FakeLaunchExecutor headlessExecutor;
    for (const int exitCode : forwardedExitCodes)
    {
        headlessExecutor.headlessExitCode = exitCode;
        const int runsBefore = headlessExecutor.headlessRuns;
        CHECK(DispatchLaunch(headlessDecision, headlessExecutor) == exitCode);
        CHECK(headlessExecutor.headlessRuns == runsBefore + 1);
        CHECK(headlessExecutor.uiRuns == 0);
        CHECK(headlessExecutor.lastTarget == LaunchTarget::Headless);
    }

    FakeLaunchExecutor uiExecutor;
    for (const int exitCode : forwardedExitCodes)
    {
        uiExecutor.uiExitCode = exitCode;
        const int runsBefore = uiExecutor.uiRuns;
        CHECK(DispatchLaunch(uiDecision, uiExecutor) == exitCode);
        CHECK(uiExecutor.headlessRuns == 0);
        CHECK(uiExecutor.uiRuns == runsBefore + 1);
        CHECK(uiExecutor.lastTarget == LaunchTarget::ManagementSetup);
    }
}

void TestResidentStartupLoginUnlockWaitsForInitializationProbe()
{
    bool operationBusy = true;
    int startAttempts = 0;
    int acceptedStarts = 0;
    std::optional<std::chrono::seconds> observedTimeout;
    opa::windows::detail::LoginUnlockStartupQueue queue(
        [&](const std::optional<std::chrono::seconds> timeout) {
            ++startAttempts;
            observedTimeout = timeout;
            if (operationBusy)
            {
                return false;
            }
            ++acceptedStarts;
            return true;
        });

    CHECK(queue.request(30s));
    CHECK(startAttempts == 1);
    CHECK(acceptedStarts == 0);
    CHECK(observedTimeout == 30s);

    // A duplicate activation cannot add a second Login Unlock to this process.
    CHECK(!queue.request(90s));
    operationBusy = false;
    queue.operationCompleted();
    CHECK(startAttempts == 2);
    CHECK(acceptedStarts == 1);
    CHECK(observedTimeout == 30s);

    queue.operationCompleted();
    CHECK(startAttempts == 2);
    CHECK(acceptedStarts == 1);
}

void TestResidentStartupLoginUnlockStartsImmediatelyWhenIdle()
{
    int acceptedStarts = 0;
    opa::windows::detail::LoginUnlockStartupQueue queue(
        [&](const std::optional<std::chrono::seconds> timeout) {
            CHECK(timeout == 0s);
            ++acceptedStarts;
            return true;
        });

    CHECK(queue.request(0s));
    CHECK(acceptedStarts == 1);
    CHECK(!queue.request(1s));
    queue.operationCompleted();
    CHECK(acceptedStarts == 1);
}

void TestResidentStartupLoginUnlockIsDiscardedDuringShutdown()
{
    int startAttempts = 0;
    opa::windows::detail::LoginUnlockStartupQueue pendingQueue(
        [&](std::optional<std::chrono::seconds>) {
            ++startAttempts;
            return false;
        });

    CHECK(pendingQueue.request(0s));
    CHECK(startAttempts == 1);
    pendingQueue.stop();
    pendingQueue.operationCompleted();
    CHECK(startAttempts == 1);
    CHECK(!pendingQueue.request(0s));

    opa::windows::detail::LoginUnlockStartupQueue stoppedBeforeRequest(
        [&](std::optional<std::chrono::seconds>) {
            ++startAttempts;
            return true;
        });
    stoppedBeforeRequest.stop();
    CHECK(!stoppedBeforeRequest.request(0s));
    CHECK(startAttempts == 1);
}

} // namespace

int main()
{
    TestLaunchPlanContract();
    TestLaunchDispatchContract();
    TestResidentStartupLoginUnlockWaitsForInitializationProbe();
    TestResidentStartupLoginUnlockStartsImmediatelyWhenIdle();
    TestResidentStartupLoginUnlockIsDiscardedDuringShutdown();

    if (failures != 0)
    {
        std::cerr << failures << " test(s) failed\n";
        return 1;
    }
    std::cout << "All launch plan tests passed\n";
    return 0;
}
