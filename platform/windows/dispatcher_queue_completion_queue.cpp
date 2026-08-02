#include "platform/windows/dispatcher_queue_completion_queue.h"

#include <atomic>
#include <utility>

namespace opa::windows
{

struct DispatcherQueueCompletionQueue::State
{
    explicit State(winrt::Microsoft::UI::Dispatching::DispatcherQueue value) noexcept
        : dispatcherQueue(std::move(value))
    {
    }

    winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcherQueue{nullptr};
    std::atomic_bool accepting = true;
};

DispatcherQueueCompletionQueue::DispatcherQueueCompletionQueue(
    winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcherQueue)
    : state_(std::make_shared<State>(std::move(dispatcherQueue)))
{
}

DispatcherQueueCompletionQueue::~DispatcherQueueCompletionQueue()
{
    close();
}

bool DispatcherQueueCompletionQueue::tryEnqueue(Task task) noexcept
{
    const std::shared_ptr<State> state = state_;
    if (!state || !task || !state->accepting.load(std::memory_order_acquire) ||
        !state->dispatcherQueue)
    {
        return false;
    }

    try
    {
        const std::weak_ptr<State> lifetime = state;
        return state->dispatcherQueue.TryEnqueue(
            [lifetime, task = std::move(task)]() mutable {
                const std::shared_ptr<State> locked = lifetime.lock();
                if (!locked || !locked->accepting.load(std::memory_order_acquire))
                {
                    return;
                }
                task();
            });
    }
    catch (...)
    {
        return false;
    }
}

void DispatcherQueueCompletionQueue::close() noexcept
{
    if (const std::shared_ptr<State> state = state_)
    {
        state->accepting.store(false, std::memory_order_release);
    }
}

} // namespace opa::windows
