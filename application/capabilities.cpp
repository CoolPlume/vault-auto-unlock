#include "application/capabilities.h"

#include <condition_variable>
#include <mutex>

namespace opa::application
{

MonotonicClock::time_point SystemMonotonicClock::now() const noexcept
{
    return std::chrono::steady_clock::now();
}

bool SystemMonotonicClock::waitFor(const std::chrono::milliseconds duration,
                                   const std::stop_token stopToken)
{
    if (stopToken.stop_requested())
    {
        return false;
    }

    std::mutex mutex;
    std::unique_lock lock(mutex);
    std::condition_variable_any wake;
    static_cast<void>(wake.wait_for(lock, stopToken, duration, [] { return false; }));
    return !stopToken.stop_requested();
}

} // namespace opa::application
