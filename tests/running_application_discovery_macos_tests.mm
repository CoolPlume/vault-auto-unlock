#include "platform/macos/process_verify.h"

#import <AppKit/AppKit.h>

#include <algorithm>
#include <charconv>
#include <cerrno>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <thread>

#include <signal.h>
#include <unistd.h>

namespace
{

using namespace std::chrono_literals;

bool Expect(const bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAIL: " << message << '\n';
    }
    return condition;
}

bool ProcessExists(const pid_t processId)
{
    errno = 0;
    return kill(processId, 0) == 0 || errno == EPERM;
}

pid_t ReadPublishedProcessId(const char* markerPath)
{
    std::ifstream marker(markerPath);
    const std::string contents{
        std::istreambuf_iterator<char>(marker), std::istreambuf_iterator<char>()};
    if (contents.size() < 2 || contents.back() != '\n')
    {
        return 0;
    }

    const char* const begin = contents.data();
    const char* const end = begin + contents.size() - 1;
    pid_t processId = 0;
    const auto [parsedEnd, error] = std::from_chars(begin, end, processId);
    if (error != std::errc() || parsedEnd != end || processId <= 0)
    {
        return 0;
    }
    return processId;
}

} // namespace

int main(const int argumentCount, char** arguments)
{
    @autoreleasepool
    {
        if (argumentCount != 2)
        {
            std::cerr << "FAIL: missing probe application bundle\n";
            return 64;
        }

        NSString* markerPath = [NSTemporaryDirectory()
            stringByAppendingPathComponent:
                [NSString stringWithFormat:@"vault-auto-unlock-running-app-%@.marker",
                                           NSUUID.UUID.UUIDString]];
        const char* markerFileSystemPath = markerPath.fileSystemRepresentation;
        unlink(markerFileSystemPath);

        constexpr std::string_view kBundleIdentifier =
            "com.ziruo.vaultautounlock.tests.running-application-probe";
        // Prime discovery so a run-loop-stale implementation fails after launch.
        static_cast<void>(
            opa::macos::detail::GetUnverifiedRunningApplicationProcesses(
                kBundleIdentifier));

        NSURL* applicationURL =
            [NSURL fileURLWithPath:[NSString stringWithUTF8String:arguments[1]]];
        NSWorkspaceOpenConfiguration* configuration =
            [NSWorkspaceOpenConfiguration configuration];
        configuration.activates = NO;
        configuration.addsToRecentItems = NO;
        configuration.createsNewApplicationInstance = YES;
        configuration.arguments = @[ @"--marker", markerPath ];
        [NSWorkspace.sharedWorkspace openApplicationAtURL:applicationURL
                                            configuration:configuration
                                        completionHandler:nil];

        bool markerObserved = false;
        bool launchedProcessObserved = false;
        pid_t markerProcessId = 0;
        const auto deadline = std::chrono::steady_clock::now() + 2s;
        while (std::chrono::steady_clock::now() < deadline)
        {
            markerObserved = access(markerFileSystemPath, F_OK) == 0;
            if (markerObserved && markerProcessId <= 0)
            {
                markerProcessId = ReadPublishedProcessId(markerFileSystemPath);
            }
            const auto discovered =
                opa::macos::detail::GetUnverifiedRunningApplicationProcesses(
                    kBundleIdentifier);
            launchedProcessObserved =
                markerProcessId > 0 &&
                std::ranges::any_of(discovered, [markerProcessId](const auto& process) {
                    return process.processId == markerProcessId;
                });
            if (markerObserved && launchedProcessObserved)
            {
                break;
            }
            std::this_thread::sleep_for(5ms);
        }

        bool ok =
            Expect(markerObserved,
                   "probe application starts while the headless main thread blocks");
        ok = Expect(launchedProcessObserved,
                    "process discovery observes the exact launched process without a "
                    "main run loop") &&
             ok;

        bool fixtureExited = false;
        if (markerProcessId > 0)
        {
            const auto cleanupDeadline = std::chrono::steady_clock::now() + 2s;
            while (ProcessExists(markerProcessId) &&
                   std::chrono::steady_clock::now() < cleanupDeadline)
            {
                std::this_thread::sleep_for(10ms);
            }
            fixtureExited = !ProcessExists(markerProcessId);
        }
        unlink(markerFileSystemPath);
        ok = Expect(fixtureExited,
                    "probe application exits within the cleanup deadline") &&
             ok;

        if (!ok)
        {
            return 1;
        }
        std::cout << "All macOS running application discovery tests passed.\n";
        return 0;
    }
}
