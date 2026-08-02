#import <Foundation/Foundation.h>

#import "app/macos/SwiftUI/OPALocalization.h"

#include "platform/macos/macos_compatibility.h"

#include <unistd.h>

#include <cstring>

namespace opa::macos
{

bool MeetsValidatedMacOSBaseline(const MacOSVersion& version) noexcept
{
    return version.available &&
           version.major >= kValidatedMacOSMajorVersion;
}

MacOSVersion CurrentMacOSVersion() noexcept
{
    @autoreleasepool
    {
        const NSOperatingSystemVersion version =
            NSProcessInfo.processInfo.operatingSystemVersion;
        return MacOSVersion{
            static_cast<std::uint32_t>(version.majorVersion),
            static_cast<std::uint32_t>(version.minorVersion),
            static_cast<std::uint32_t>(version.patchVersion),
            true};
    }
}

bool RequiresMacOSCompatibilityAdvisory() noexcept
{
    return !MeetsValidatedMacOSBaseline(CurrentMacOSVersion());
}

MacOSCompatibilityAdvisoryTarget SelectMacOSCompatibilityAdvisoryTarget(
    const bool advisoryRequired,
    const application::LaunchDecision& decision) noexcept
{
    if (!advisoryRequired || decision.target == application::LaunchTarget::ResidentHost)
    {
        return MacOSCompatibilityAdvisoryTarget::Silent;
    }
    if (decision.target != application::LaunchTarget::Headless)
    {
        return MacOSCompatibilityAdvisoryTarget::ManagementWindow;
    }
    if (decision.request.implicit ||
        decision.request.command == application::LaunchCommand::Startup)
    {
        return MacOSCompatibilityAdvisoryTarget::Silent;
    }
    return MacOSCompatibilityAdvisoryTarget::StandardError;
}

void WriteMacOSCompatibilityAdvisoryToStandardError() noexcept
{
    NSString* localized = OPA_LOCALIZED(
        @"警告：macOS 15 Sequoia 允许运行但未经测试；macOS 26 Tahoe 或更高版本是已验证基线。应用将继续运行。");
    const char* message = localized.UTF8String;
    if (message == nullptr) {
        return;
    }
    const ssize_t ignored = write(STDERR_FILENO, message, strlen(message));
    static_cast<void>(ignored);
}

} // namespace opa::macos
