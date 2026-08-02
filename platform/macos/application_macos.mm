#include "platform/macos/application_macos.h"

#import "app/macos/SwiftUI/OPALocalization.h"

#include "app/macos/command_runtime_macos.h"
#include "application/launch/launch_plan.h"
#include "entrypoints/cli/cli_contract.h"
#include "platform/macos/macos_compatibility.h"
#include "platform/macos/management_window_macos.h"
#include "platform/macos/ui_smoke_mode_macos.h"

#import <Foundation/Foundation.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

namespace
{

constexpr int kDefaultAutoUnlockTimeout = 90;
constexpr int kDefaultTestTimeout = 30;
constexpr int kMinimumTimeout = 10;
constexpr int kMaximumTimeout = 180;

int RunProbe(opa::macos::MacCommandRuntime& runtime)
{
    auto observed = runtime.probe();
    if (!observed)
    {
        runtime.recordLastResult(opa::cli::StatusCode(observed.error().code));
        return opa::cli::ExitCode(observed.error().code);
    }
    const opa::domain::UnlockDiagnostics& diagnostics =
        observed->diagnostics;
    const std::string status =
        "probe_verified_" +
        std::to_string(diagnostics.verifiedProcessCount) +
        "_windows_" +
        std::to_string(diagnostics.visibleWindowCount) + "_secure_" +
        std::to_string(diagnostics.rawPasswordElementCount) + "_buttons_" +
        std::to_string(diagnostics.submitElementCount) + "_compatible_" +
        std::to_string(diagnostics.compatibleTargetCount);
    runtime.recordLastResult(status);
    std::cout << status << '\n';
    return diagnostics.verifiedProcessCount == 0 ? 17 : 0;
}

int RunAutoUnlock(
    opa::macos::MacCommandRuntime& runtime,
    const int timeout_seconds)
{
    auto result = runtime.unlock(std::chrono::seconds(
        std::clamp(timeout_seconds, kMinimumTimeout, kMaximumTimeout)));
    if (!result)
    {
        runtime.recordLastResult(opa::cli::StatusCode(result.error().code));
        return opa::cli::ExitCode(result.error().code);
    }
    runtime.recordLastResult(opa::cli::StatusCode(*result));
    return opa::cli::ExitCode(*result);
}

[[nodiscard]] int ParseTimeout(const int argument_count, char** arguments,
                               const int default_value)
{
    for (int index = 1; index + 1 < argument_count; ++index)
    {
        if (std::strcmp(arguments[index], "--timeout") != 0)
        {
            continue;
        }
        char* end = nullptr;
        const long parsed = std::strtol(arguments[index + 1], &end, 10);
        if (end != nullptr && *end == '\0' && parsed > 0)
        {
            return static_cast<int>(
                std::clamp<long>(parsed, kMinimumTimeout, kMaximumTimeout));
        }
    }
    return default_value;
}

} // namespace

namespace opa::platform
{

int Run(const int argument_count, char** arguments)
{
    @autoreleasepool
    {
        if (opa::macos::HasInvalidMacUiSmokeTestConfiguration())
        {
            std::cerr << OPA_LOCALIZED(
                @"隔离 UI 冒烟目录无效；为避免访问真实设置或系统集成，程序已拒绝启动。").UTF8String
                      << '\n';
            return opa::cli::ExitCode(
                opa::application::ErrorCode::PlatformInitialization);
        }
        opa::macos::MacCommandRuntime commandRuntime;
        auto storage = commandRuntime.prepareStorage();
        if (!storage)
        {
            commandRuntime.recordLastResult(
                opa::cli::StatusCode(storage.error().code));
            return opa::cli::ExitCode(storage.error().code);
        }

        const std::optional<std::string_view> commandText = argument_count <= 1
            ? std::nullopt
            : std::optional<std::string_view>(arguments[1]);
        const opa::application::LaunchRequest request =
            opa::application::ParseLaunchRequest(commandText);
        const opa::application::LaunchDecision decision =
            opa::application::ClassifyLaunch(request);
        if (opa::macos::SelectMacOSCompatibilityAdvisoryTarget(
                opa::macos::RequiresMacOSCompatibilityAdvisory(), decision) ==
            opa::macos::MacOSCompatibilityAdvisoryTarget::StandardError)
        {
            opa::macos::WriteMacOSCompatibilityAdvisoryToStandardError();
        }
        const opa::application::LaunchCommand command = request.command;
        if (command == opa::application::LaunchCommand::Gui ||
            command == opa::application::LaunchCommand::Setup ||
            command == opa::application::LaunchCommand::Tray ||
            command == opa::application::LaunchCommand::Startup)
        {
            opa::macos::ManagementWindowOptions options;
            options.focusPassword =
                command == opa::application::LaunchCommand::Setup;
            options.startHidden =
                command == opa::application::LaunchCommand::Tray;
            options.startupMode =
                command == opa::application::LaunchCommand::Startup;
            options.detectLoginItemLaunch = request.implicit;
            return opa::macos::RunManagementApplication(options);
        }

        if (command != opa::application::LaunchCommand::AutoUnlock &&
            command != opa::application::LaunchCommand::Test &&
            command != opa::application::LaunchCommand::Probe)
        {
            commandRuntime.recordLastResult("invalid_command");
            return 64;
        }

        const auto accessibility = commandRuntime.observeAccessibility();
        if (accessibility.historyError)
        {
            std::cerr << OPA_LOCALIZED(@"辅助功能历史诊断：").UTF8String
                      << accessibility.historyError->diagnostic;
            if (accessibility.historyError->nativeCode != 0)
            {
                std::cerr << " (" << accessibility.historyError->nativeCode << ')';
            }
            std::cerr << '\n';
        }
        if (!accessibility.trusted)
        {
            commandRuntime.recordLastResult(
                opa::cli::StatusCode(opa::application::ErrorCode::PermissionRequired));
            if (opa::macos::AccessibilityGuidanceFor(accessibility) ==
                opa::macos::AccessibilityGuidance::PermissionRecovery)
            {
                std::cerr << OPA_LOCALIZED(
                    @"辅助功能权限已失效。请在“系统设置 > 隐私与安全性 > 辅助功能”中删除旧的 OnePasswordAutoUnlock 条目，再添加 /Applications/Vault Auto Unlock.app。").UTF8String
                          << '\n';
            }
            else
            {
                std::cerr << OPA_LOCALIZED(
                    @"请打开管理窗口完成首次辅助功能授权。").UTF8String
                          << '\n';
            }
            return 70;
        }

        if (command == opa::application::LaunchCommand::Probe)
        {
            return RunProbe(commandRuntime);
        }

        const int timeout = ParseTimeout(argument_count, arguments,
                                         command ==
                                                 opa::application::LaunchCommand::Test
                                             ? kDefaultTestTimeout
                                             : kDefaultAutoUnlockTimeout);
        return RunAutoUnlock(commandRuntime, timeout);
    }
}

} // namespace opa::platform
