#include "platform/windows/window_placement_windows.h"

#include <algorithm>
#include <cstdint>

namespace opa::windows
{
namespace
{

constexpr int kDefaultWidth = 960;
constexpr int kDefaultHeight = 680;
constexpr int kMinimumWidth = 640;
constexpr int kMinimumHeight = 480;
constexpr unsigned int kDefaultDpi = 96;

[[nodiscard]] int Scale(const int value, const unsigned int dpi) noexcept
{
    const std::int64_t effectiveDpi = dpi == 0 ? kDefaultDpi : dpi;
    return static_cast<int>((static_cast<std::int64_t>(value) * effectiveDpi + 48) /
                            kDefaultDpi);
}

[[nodiscard]] int ScaleBetween(const int value, const unsigned int sourceDpi,
                               const unsigned int targetDpi) noexcept
{
    const std::int64_t source = sourceDpi == 0 ? targetDpi : sourceDpi;
    return static_cast<int>(
        (static_cast<std::int64_t>(value) * targetDpi + source / 2) / source);
}

} // namespace

domain::WindowPlacement ResolveWindowPlacement(const domain::WindowPlacement& saved,
                                               const WindowWorkArea& workArea) noexcept
{
    if (workArea.width <= 0 || workArea.height <= 0)
    {
        return {};
    }

    const unsigned int targetDpi = workArea.dpi == 0 ? kDefaultDpi : workArea.dpi;

    const int minimumWidth = std::min(Scale(kMinimumWidth, targetDpi), workArea.width);
    const int minimumHeight =
        std::min(Scale(kMinimumHeight, targetDpi), workArea.height);
    const int defaultMaximumWidth = std::max(1, workArea.width * 85 / 100);
    const int defaultMaximumHeight = std::max(1, workArea.height * 85 / 100);

    int width = 0;
    int height = 0;
    int x = 0;
    int y = 0;
    if (saved.valid)
    {
        width = std::clamp(ScaleBetween(saved.width, saved.dpi, targetDpi),
                           minimumWidth, workArea.width);
        height = std::clamp(ScaleBetween(saved.height, saved.dpi, targetDpi),
                            minimumHeight, workArea.height);
        x = std::clamp(saved.x, workArea.x, workArea.x + workArea.width - width);
        y = std::clamp(saved.y, workArea.y, workArea.y + workArea.height - height);
    }
    else
    {
        width = std::clamp(Scale(kDefaultWidth, targetDpi), minimumWidth,
                           std::max(minimumWidth, defaultMaximumWidth));
        height = std::clamp(Scale(kDefaultHeight, targetDpi), minimumHeight,
                            std::max(minimumHeight, defaultMaximumHeight));
        x = workArea.x + (workArea.width - width) / 2;
        y = workArea.y + (workArea.height - height) / 2;
    }

    return domain::WindowPlacement{true, x, y, width, height, targetDpi};
}

} // namespace opa::windows
