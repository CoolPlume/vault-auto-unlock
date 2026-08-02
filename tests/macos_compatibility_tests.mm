#include "platform/macos/macos_compatibility.h"

#include "application/launch/launch_plan.h"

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
                      << ": CHECK failed: " << #condition << '\n';                      \
            ++failures;                                                               \
        }                                                                              \
    } while (false)

} // namespace

int main()
{
    using opa::application::ClassifyLaunch;
    using opa::application::ParseLaunchRequest;
    using opa::application::StartupPlan;
    using opa::macos::MacOSCompatibilityAdvisoryTarget;
    using opa::macos::MacOSVersion;
    using opa::macos::MeetsValidatedMacOSBaseline;
    using opa::macos::SelectMacOSCompatibilityAdvisoryTarget;

    CHECK(!MeetsValidatedMacOSBaseline({}));
    CHECK(!MeetsValidatedMacOSBaseline(MacOSVersion{15, 6, 0, true}));
    CHECK(!MeetsValidatedMacOSBaseline(MacOSVersion{25, 9, 0, true}));
    CHECK(MeetsValidatedMacOSBaseline(MacOSVersion{26, 0, 0, true}));
    CHECK(MeetsValidatedMacOSBaseline(MacOSVersion{27, 1, 0, true}));

    const auto gui = ClassifyLaunch(ParseLaunchRequest("gui"));
    const auto probe = ClassifyLaunch(ParseLaunchRequest("probe"));
    const auto loginUnlock =
        ClassifyLaunch(ParseLaunchRequest("startup"), StartupPlan{false, true, true});
    const auto resident =
        ClassifyLaunch(ParseLaunchRequest("startup"), StartupPlan{true, false, false});

    CHECK(SelectMacOSCompatibilityAdvisoryTarget(false, gui) ==
          MacOSCompatibilityAdvisoryTarget::Silent);
    CHECK(SelectMacOSCompatibilityAdvisoryTarget(true, gui) ==
          MacOSCompatibilityAdvisoryTarget::ManagementWindow);
    CHECK(SelectMacOSCompatibilityAdvisoryTarget(true, probe) ==
          MacOSCompatibilityAdvisoryTarget::StandardError);
    CHECK(SelectMacOSCompatibilityAdvisoryTarget(true, loginUnlock) ==
          MacOSCompatibilityAdvisoryTarget::Silent);
    CHECK(SelectMacOSCompatibilityAdvisoryTarget(true, resident) ==
          MacOSCompatibilityAdvisoryTarget::Silent);

    return failures == 0 ? 0 : 1;
}
