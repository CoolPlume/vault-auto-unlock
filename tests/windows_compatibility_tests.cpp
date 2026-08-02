#include "platform/windows/windows_compatibility.h"

#include <iostream>

namespace
{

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

} // namespace

int main()
{
    using opa::application::ClassifyLaunch;
    using opa::application::ParseLaunchRequest;
    using opa::application::StartupPlan;
    using opa::windows::CompatibilityAdvisoryTarget;
    using opa::windows::EvaluateWindowsSupport;
    using opa::windows::MeetsValidatedWindowsBaseline;
    using opa::windows::MeetsMinimumWindowsVersion;
    using opa::windows::SelectCompatibilityAdvisoryTarget;
    using opa::windows::WindowsSupportLevel;
    using opa::windows::WindowsVersion;

    CHECK(!MeetsValidatedWindowsBaseline({}));
    CHECK(!MeetsMinimumWindowsVersion({}));
    CHECK(!MeetsMinimumWindowsVersion({10, 19044, true}));
    CHECK(MeetsMinimumWindowsVersion({10, 19045, true}));
    CHECK(EvaluateWindowsSupport({}) == WindowsSupportLevel::Unsupported);
    CHECK(EvaluateWindowsSupport({10, 19044, true}) ==
          WindowsSupportLevel::Unsupported);
    CHECK(EvaluateWindowsSupport({10, 19045, true}) ==
          WindowsSupportLevel::Advisory);
    CHECK(!MeetsValidatedWindowsBaseline({10, 26100, true}));
    CHECK(EvaluateWindowsSupport({10, 26199, true}) ==
          WindowsSupportLevel::Advisory);
    CHECK(MeetsValidatedWindowsBaseline({10, 26200, true}));
    CHECK(EvaluateWindowsSupport({10, 26200, true}) ==
          WindowsSupportLevel::Validated);
    CHECK(MeetsValidatedWindowsBaseline({10, 30000, true}));
    CHECK(MeetsValidatedWindowsBaseline({11, 1, true}));

    const auto gui = ClassifyLaunch(ParseLaunchRequest("gui"));
    const auto probe = ClassifyLaunch(ParseLaunchRequest("probe"));
    const auto loginUnlock =
        ClassifyLaunch(ParseLaunchRequest("startup"), StartupPlan{false, true, true});
    const auto resident =
        ClassifyLaunch(ParseLaunchRequest("startup"), StartupPlan{true, false, false});

    CHECK(SelectCompatibilityAdvisoryTarget(false, gui) ==
          CompatibilityAdvisoryTarget::Silent);
    CHECK(SelectCompatibilityAdvisoryTarget(true, gui) ==
          CompatibilityAdvisoryTarget::ManagementWindow);
    CHECK(SelectCompatibilityAdvisoryTarget(true, probe) ==
          CompatibilityAdvisoryTarget::StandardError);
    CHECK(SelectCompatibilityAdvisoryTarget(true, loginUnlock) ==
          CompatibilityAdvisoryTarget::Silent);
    CHECK(SelectCompatibilityAdvisoryTarget(true, resident) ==
          CompatibilityAdvisoryTarget::Silent);

    return failures == 0 ? 0 : 1;
}
