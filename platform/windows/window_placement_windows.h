#pragma once

#include "domain/settings.h"

namespace opa::windows
{

struct WindowWorkArea
{
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    unsigned int dpi = 96;
};

[[nodiscard]] domain::WindowPlacement ResolveWindowPlacement(
    const domain::WindowPlacement& saved, const WindowWorkArea& workArea) noexcept;

} // namespace opa::windows
