#include "app/windows/ui_activation_mailbox.h"

#include <utility>

namespace opa::windows {

bool UiActivationMailbox::enqueue(application::LaunchRequest request)
{
    WakeCallback wake;
    {
        const std::scoped_lock lock(mutex_);
        if (stopped_)
        {
            return false;
        }
        pending_.push_back(request);
        wake = wakeCallback_;
    }
    if (wake)
    {
        try
        {
            wake();
        }
        catch (...)
        {
        }
    }
    return true;
}

std::vector<application::LaunchRequest> UiActivationMailbox::drain()
{
    std::vector<application::LaunchRequest> result;
    const std::scoped_lock lock(mutex_);
    result.reserve(pending_.size());
    while (!pending_.empty())
    {
        result.push_back(pending_.front());
        pending_.pop_front();
    }
    return result;
}

void UiActivationMailbox::setWakeCallback(WakeCallback callback)
{
    WakeCallback wake;
    {
        const std::scoped_lock lock(mutex_);
        if (stopped_)
        {
            return;
        }
        wakeCallback_ = std::move(callback);
        if (!pending_.empty())
        {
            wake = wakeCallback_;
        }
    }
    if (wake)
    {
        try
        {
            wake();
        }
        catch (...)
        {
        }
    }
}

void UiActivationMailbox::stop() noexcept
{
    const std::scoped_lock lock(mutex_);
    stopped_ = true;
    pending_.clear();
    wakeCallback_ = {};
}

bool UiActivationMailbox::stopped() const noexcept
{
    const std::scoped_lock lock(mutex_);
    return stopped_;
}

std::size_t UiActivationMailbox::size() const noexcept
{
    const std::scoped_lock lock(mutex_);
    return pending_.size();
}

} // namespace opa::windows
