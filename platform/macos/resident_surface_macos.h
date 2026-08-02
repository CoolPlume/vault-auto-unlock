#pragma once

#include <functional>
#include <memory>
#include <string>

namespace opa::macos
{

struct ResidentSurfaceActions
{
    std::function<void()> refresh;
    std::function<void()> openManagementWindow;
    std::function<void()> unlockNow;
    std::function<void()> directQuit;
};

struct ResidentSurfacePresentation
{
    bool unlockEnabled = false;
    std::string lastResult;
};

class MacResidentSurface final
{
  public:
    explicit MacResidentSurface(ResidentSurfaceActions actions);
    ~MacResidentSurface();

    MacResidentSurface(const MacResidentSurface&) = delete;
    MacResidentSurface& operator=(const MacResidentSurface&) = delete;
    MacResidentSurface(MacResidentSurface&& other) noexcept;
    MacResidentSurface& operator=(MacResidentSurface&& other) noexcept;

    void show();
    void update(const ResidentSurfacePresentation& presentation);
    void hide() noexcept;
    [[nodiscard]] bool visible() const noexcept;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace opa::macos
