#pragma once

#include "application/launch/launch_plan.h"

#include <cstddef>
#include <deque>
#include <functional>
#include <mutex>
#include <vector>

namespace opa::windows {

class UiActivationMailbox final {
public:
    using WakeCallback = std::function<void()>;

    [[nodiscard]] bool enqueue(application::LaunchRequest request);
    [[nodiscard]] std::vector<application::LaunchRequest> drain();
    void setWakeCallback(WakeCallback callback);
    void stop() noexcept;

    [[nodiscard]] bool stopped() const noexcept;
    [[nodiscard]] std::size_t size() const noexcept;

private:
    mutable std::mutex mutex_;
    std::deque<application::LaunchRequest> pending_;
    WakeCallback wakeCallback_;
    bool stopped_ = false;
};

} // namespace opa::windows
