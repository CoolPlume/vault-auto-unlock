#include "platform/windows/window_placement_windows.h"

#include <array>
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

void CheckPlacement(const opa::domain::WindowPlacement& actual,
                    const opa::domain::WindowPlacement& expected)
{
    if (actual == expected)
    {
        return;
    }
    std::cerr << "Placement mismatch: actual={" << actual.valid << ", " << actual.x
              << ", " << actual.y << ", " << actual.width << ", " << actual.height
              << ", " << actual.dpi << "}, expected={" << expected.valid << ", "
              << expected.x << ", " << expected.y << ", " << expected.width << ", "
              << expected.height << ", " << expected.dpi << "}\n";
    ++failures;
}

void CheckVisibleInside(const opa::domain::WindowPlacement& placement,
                        const opa::windows::WindowWorkArea& workArea)
{
    CHECK(placement.valid);
    CHECK(placement.x >= workArea.x);
    CHECK(placement.y >= workArea.y);
    CHECK(placement.width > 0);
    CHECK(placement.height > 0);
    CHECK(placement.dpi == (workArea.dpi == 0 ? 96U : workArea.dpi));
    CHECK(placement.x + placement.width <= workArea.x + workArea.width);
    CHECK(placement.y + placement.height <= workArea.y + workArea.height);
}

void TestInvalidWorkAreaReturnsInvalidDefault()
{
    const opa::domain::WindowPlacement saved{true, 10, 20, 800, 600};
    for (const opa::windows::WindowWorkArea workArea : {
             opa::windows::WindowWorkArea{0, 0, 0, 1080, 96},
             opa::windows::WindowWorkArea{0, 0, 1920, 0, 96},
             opa::windows::WindowWorkArea{0, 0, -1, 1080, 96},
             opa::windows::WindowWorkArea{0, 0, 1920, -1, 96},
         })
    {
        CheckPlacement(opa::windows::ResolveWindowPlacement(saved, workArea), {});
    }
}

void TestDefaultPlacementAndFallbackDpi()
{
    const opa::domain::WindowPlacement unsaved;
    const opa::windows::WindowWorkArea desktop{0, 0, 1920, 1080, 96};
    CheckPlacement(opa::windows::ResolveWindowPlacement(unsaved, desktop),
                   {true, 480, 200, 960, 680, 96});

    const opa::windows::WindowWorkArea zeroDpi{0, 0, 1920, 1080, 0};
    CheckPlacement(opa::windows::ResolveWindowPlacement(unsaved, zeroDpi),
                   {true, 480, 200, 960, 680, 96});

    const opa::windows::WindowWorkArea small{100, 50, 800, 600, 96};
    CheckPlacement(opa::windows::ResolveWindowPlacement(unsaved, small),
                   {true, 160, 95, 680, 510, 96});

    const opa::windows::WindowWorkArea tiny{-50, 25, 500, 300, 192};
    CheckPlacement(opa::windows::ResolveWindowPlacement(unsaved, tiny),
                   {true, -50, 25, 500, 300, 192});
}

void TestDpiScaling()
{
    const opa::domain::WindowPlacement unsaved;
    const opa::windows::WindowWorkArea dpi144{100, -100, 2560, 1440, 144};
    CheckPlacement(opa::windows::ResolveWindowPlacement(unsaved, dpi144),
                   {true, 660, 110, 1440, 1020, 144});

    const opa::windows::WindowWorkArea dpi192{-3840, 0, 3840, 2160, 192};
    CheckPlacement(opa::windows::ResolveWindowPlacement(unsaved, dpi192),
                   {true, -2880, 400, 1920, 1360, 192});

    const opa::domain::WindowPlacement undersized{true, -3000, 500, 100, 100};
    CheckPlacement(opa::windows::ResolveWindowPlacement(undersized, dpi192),
                   {true, -3000, 500, 1280, 960, 192});

    const opa::domain::WindowPlacement from96Dpi{true, 100, 50, 960, 680, 96};
    CheckPlacement(opa::windows::ResolveWindowPlacement(from96Dpi, dpi144),
                   {true, 100, 50, 1440, 1020, 144});

    const opa::domain::WindowPlacement legacyWithoutDpi{true, 100, 50, 960, 680};
    CheckPlacement(opa::windows::ResolveWindowPlacement(legacyWithoutDpi, dpi144),
                   {true, 100, 50, 960, 720, 144});
}

void TestSavedPlacementClampsToWorkArea()
{
    const opa::windows::WindowWorkArea leftMonitor{-1920, 0, 1920, 1080, 96};

    CheckPlacement(opa::windows::ResolveWindowPlacement({true, -5000, -500, 800, 600},
                                                        leftMonitor),
                   {true, -1920, 0, 800, 600, 96});
    CheckPlacement(
        opa::windows::ResolveWindowPlacement({true, 500, 2000, 800, 600}, leftMonitor),
        {true, -800, 480, 800, 600, 96});
    CheckPlacement(opa::windows::ResolveWindowPlacement({true, -5000, -500, 4000, 3000},
                                                        leftMonitor),
                   {true, -1920, 0, 1920, 1080, 96});

    const opa::windows::WindowWorkArea dpi144{1920, 0, 2560, 1440, 144};
    const opa::domain::WindowPlacement alreadyVisible{true, 2100, 100, 1200, 900, 144};
    CheckPlacement(opa::windows::ResolveWindowPlacement(alreadyVisible, dpi144),
                   alreadyVisible);
}

void TestSelectedMonitorWorkAreasRemainVisible()
{
    struct Scenario
    {
        opa::domain::WindowPlacement saved;
        opa::windows::WindowWorkArea selectedWorkArea;
    };

    const std::array scenarios{
        Scenario{{true, 5000, 3000, 1000, 700}, {-2560, -200, 2560, 1440, 144}},
        Scenario{{true, -4000, 2000, 900, 700}, {0, 0, 1920, 1040, 96}},
        Scenario{{true, 5000, -5000, 900, 1000}, {1920, -100, 1200, 1920, 120}},
    };

    for (const auto& scenario : scenarios)
    {
        const auto resolved = opa::windows::ResolveWindowPlacement(
            scenario.saved, scenario.selectedWorkArea);
        CheckVisibleInside(resolved, scenario.selectedWorkArea);
    }
}

} // namespace

int main()
{
    TestInvalidWorkAreaReturnsInvalidDefault();
    TestDefaultPlacementAndFallbackDpi();
    TestDpiScaling();
    TestSavedPlacementClampsToWorkArea();
    TestSelectedMonitorWorkAreasRemainVisible();

    if (failures != 0)
    {
        std::cerr << failures << " test(s) failed\n";
        return 1;
    }
    std::cout << "Windows window placement tests passed.\n";
    return 0;
}
