#include "app/windows/ui_activation_mailbox.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <iostream>
#include <thread>
#include <vector>

namespace
{

int failures = 0;

#define CHECK(condition)                                                               \
    do                                                                                 \
    {                                                                                  \
        if (!(condition))                                                              \
        {                                                                              \
            std::cerr << __FILE__ << ':' << __LINE__                                   \
                      << ": CHECK failed: " << #condition << '\n';                     \
            ++failures;                                                                \
        }                                                                              \
    } while (false)

void TestFifoAndDrain()
{
    using opa::application::LaunchCommand;
    using opa::application::LaunchRequest;

    opa::windows::UiActivationMailbox mailbox;
    const std::array expected{
        LaunchRequest{LaunchCommand::Gui, true},
        LaunchRequest{LaunchCommand::Setup, false},
        LaunchRequest{LaunchCommand::Tray, false},
        LaunchRequest{LaunchCommand::Startup, true},
    };

    for (const auto request : expected)
    {
        CHECK(mailbox.enqueue(request));
    }
    CHECK(mailbox.size() == expected.size());

    const auto drained = mailbox.drain();
    CHECK(drained.size() == expected.size());
    for (std::size_t index = 0; index < expected.size() && index < drained.size();
         ++index)
    {
        CHECK(drained[index].command == expected[index].command);
        CHECK(drained[index].implicit == expected[index].implicit);
    }
    CHECK(mailbox.size() == 0);
    CHECK(mailbox.drain().empty());
}

void TestWakeCallback()
{
    using opa::application::LaunchCommand;

    opa::windows::UiActivationMailbox mailbox;
    CHECK(mailbox.enqueue({LaunchCommand::Gui, true}));

    std::atomic<int> wakeCount = 0;
    mailbox.setWakeCallback([&wakeCount] { wakeCount.fetch_add(1); });
    CHECK(wakeCount.load() == 1);

    CHECK(mailbox.enqueue({LaunchCommand::Setup, false}));
    CHECK(wakeCount.load() == 2);
    CHECK(mailbox.drain().size() == 2);

    CHECK(mailbox.enqueue({LaunchCommand::Tray, false}));
    CHECK(wakeCount.load() == 3);
}

void TestStopClearsAndRejects()
{
    using opa::application::LaunchCommand;

    opa::windows::UiActivationMailbox mailbox;
    std::atomic<int> wakeCount = 0;
    mailbox.setWakeCallback([&wakeCount] { wakeCount.fetch_add(1); });
    CHECK(mailbox.enqueue({LaunchCommand::Gui, true}));
    CHECK(mailbox.enqueue({LaunchCommand::Setup, false}));
    CHECK(mailbox.size() == 2);
    CHECK(wakeCount.load() == 2);

    mailbox.stop();
    CHECK(mailbox.stopped());
    CHECK(mailbox.size() == 0);
    CHECK(mailbox.drain().empty());
    CHECK(!mailbox.enqueue({LaunchCommand::Tray, false}));
    CHECK(wakeCount.load() == 2);

    mailbox.setWakeCallback([&wakeCount] { wakeCount.fetch_add(100); });
    CHECK(wakeCount.load() == 2);
    mailbox.stop();
    CHECK(mailbox.stopped());
}

void TestConcurrentProducersAndDrain()
{
    using opa::application::LaunchCommand;
    using opa::application::LaunchRequest;

    constexpr std::array producerCommands{
        LaunchCommand::Gui,
        LaunchCommand::Setup,
        LaunchCommand::Tray,
        LaunchCommand::Probe,
    };
    constexpr int requestsPerProducer = 256;
    constexpr std::size_t expectedCount =
        producerCommands.size() * static_cast<std::size_t>(requestsPerProducer);

    opa::windows::UiActivationMailbox mailbox;
    std::atomic<int> wakeCount = 0;
    mailbox.setWakeCallback([&wakeCount] { wakeCount.fetch_add(1); });

    std::atomic<bool> start = false;
    std::atomic<int> activeProducers = static_cast<int>(producerCommands.size());
    std::atomic<int> rejected = 0;
    std::vector<std::thread> producers;
    producers.reserve(producerCommands.size());
    for (const LaunchCommand command : producerCommands)
    {
        producers.emplace_back(
            [&mailbox, &start, &activeProducers, &rejected, command] {
                while (!start.load(std::memory_order_acquire))
                {
                    std::this_thread::yield();
                }
                for (int index = 0; index < requestsPerProducer; ++index)
                {
                    const LaunchRequest request{command, index % 2 == 0};
                    if (!mailbox.enqueue(request))
                    {
                        rejected.fetch_add(1);
                    }
                }
                activeProducers.fetch_sub(1, std::memory_order_release);
            });
    }

    std::vector<LaunchRequest> collected;
    collected.reserve(expectedCount);
    start.store(true, std::memory_order_release);
    while (activeProducers.load(std::memory_order_acquire) != 0 || mailbox.size() != 0)
    {
        auto batch = mailbox.drain();
        if (batch.empty())
        {
            std::this_thread::yield();
            continue;
        }
        collected.insert(collected.end(), batch.begin(), batch.end());
    }
    for (auto& producer : producers)
    {
        producer.join();
    }
    auto tail = mailbox.drain();
    collected.insert(collected.end(), tail.begin(), tail.end());

    CHECK(rejected.load() == 0);
    CHECK(collected.size() == expectedCount);
    CHECK(wakeCount.load() == static_cast<int>(expectedCount));
    CHECK(mailbox.size() == 0);

    for (const LaunchCommand command : producerCommands)
    {
        int commandCount = 0;
        for (const auto request : collected)
        {
            if (request.command != command)
            {
                continue;
            }
            CHECK(request.implicit == (commandCount % 2 == 0));
            ++commandCount;
        }
        CHECK(commandCount == requestsPerProducer);
    }
}

} // namespace

int main()
{
    TestFifoAndDrain();
    TestWakeCallback();
    TestStopClearsAndRejects();
    TestConcurrentProducersAndDrain();

    if (failures != 0)
    {
        std::cerr << failures << " test(s) failed\n";
        return 1;
    }
    std::cout << "Windows UI activation mailbox tests passed.\n";
    return 0;
}
