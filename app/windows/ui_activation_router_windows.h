#pragma once

#include "app/windows/ui_activation_mailbox.h"

#include <memory>

#include <winrt/Microsoft.Windows.AppLifecycle.h>

namespace opa::windows
{

class UiActivationRouterWindows final
{
  public:
    explicit UiActivationRouterWindows(
        winrt::Microsoft::Windows::AppLifecycle::AppInstance appInstance);
    ~UiActivationRouterWindows();

    UiActivationRouterWindows(const UiActivationRouterWindows&) = delete;
    UiActivationRouterWindows& operator=(const UiActivationRouterWindows&) = delete;
    UiActivationRouterWindows(UiActivationRouterWindows&&) = delete;
    UiActivationRouterWindows& operator=(UiActivationRouterWindows&&) = delete;

    [[nodiscard]] std::shared_ptr<UiActivationMailbox> mailbox() const noexcept;
    void stop() noexcept;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace opa::windows
