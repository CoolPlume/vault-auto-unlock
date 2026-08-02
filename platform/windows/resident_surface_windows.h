#pragma once

#include <functional>
#include <memory>
#include <string>

namespace opa::windows
{

struct ResidentSurfaceActions
{
    std::function<void()> refresh;
    std::function<void()> openManagementWindow;
    std::function<void()> unlockNow;
    std::function<void()> directQuit;
    std::function<void()> systemShutdown;
};

struct ResidentSurfacePresentation
{
    bool unlockEnabled = false;
    std::string lastResult;
};

// Create, move, use, and destroy the surface on the application's UI thread.
class WindowsResidentSurface final
{
  public:
    explicit WindowsResidentSurface(ResidentSurfaceActions actions);
    ~WindowsResidentSurface();

    WindowsResidentSurface(const WindowsResidentSurface&) = delete;
    WindowsResidentSurface& operator=(const WindowsResidentSurface&) = delete;
    WindowsResidentSurface(WindowsResidentSurface&& other) noexcept;
    WindowsResidentSurface& operator=(WindowsResidentSurface&& other) noexcept;

    void show();
    void update(const ResidentSurfacePresentation& presentation);
    void notify(std::string title, std::string message, bool warning = false);
    void hide() noexcept;
    [[nodiscard]] bool visible() const noexcept;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace opa::windows
