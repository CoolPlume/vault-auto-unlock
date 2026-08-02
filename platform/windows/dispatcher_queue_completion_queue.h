#pragma once

#include "management/scheduled_management_operation_host.h"

#include <memory>

#include <winrt/Microsoft.UI.Dispatching.h>

namespace opa::windows
{

class DispatcherQueueCompletionQueue final
    : public management::ManagementCompletionQueue
{
  public:
    explicit DispatcherQueueCompletionQueue(
        winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcherQueue);
    ~DispatcherQueueCompletionQueue() override;

    DispatcherQueueCompletionQueue(const DispatcherQueueCompletionQueue&) = delete;
    DispatcherQueueCompletionQueue& operator=(const DispatcherQueueCompletionQueue&) =
        delete;

    [[nodiscard]] bool tryEnqueue(Task task) noexcept override;
    void close() noexcept;

  private:
    struct State;
    std::shared_ptr<State> state_;
};

} // namespace opa::windows
