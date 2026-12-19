/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tools/os/timer/Timer.h"

#include "util/chrono/Delay.hpp"

#include <boost/test/unit_test.hpp>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

using namespace tools::os::timer;
using namespace util::chrono;
using namespace util::chrono::literals;

namespace
{

struct TickCounter : ITimerListener
{
    void onTick(Delay elapsed) override
    {
        std::lock_guard lock(mutex);
        ++tickCount;
        totalElapsed += elapsed;
    }

    [[nodiscard]] int ticks() const
    {
        std::lock_guard lock(mutex);
        return tickCount;
    }

    [[nodiscard]] Delay elapsed() const
    {
        std::lock_guard lock(mutex);
        return totalElapsed;
    }

    mutable std::mutex mutex;
    int tickCount{0};
    Delay totalElapsed{std::chrono::nanoseconds{0}};
};

class ManualTimer final : public ITimer
{
public:
    void start() override { _running = true; }
    void stop() override { _running = false; }
    [[nodiscard]] bool running() const noexcept override { return _running; }
    void setPeriod(Delay period) override { _period = period; }
    [[nodiscard]] Delay period() const noexcept override { return _period; }

    void tick() { notifyListeners(1_ms); }

private:
    bool _running{false};
    Delay _period{std::chrono::nanoseconds{0}};
};

class BlockingListener final : public ITimerListener
{
public:
    void onTick(Delay) override
    {
        std::unique_lock lock(_mutex);
        ++_tickCount;
        _entered = true;
        _cv.notify_all();
        _cv.wait(lock, [this]() { return _released; });
    }

    void waitUntilEntered()
    {
        std::unique_lock lock(_mutex);
        _cv.wait(lock, [this]() { return _entered; });
    }

    void release()
    {
        {
            std::lock_guard lock(_mutex);
            _released = true;
        }
        _cv.notify_all();
    }

    [[nodiscard]] int tickCount() const
    {
        const std::lock_guard lock(_mutex);
        return _tickCount;
    }

private:
    mutable std::mutex _mutex;
    std::condition_variable _cv;
    bool _entered{false};
    bool _released{false};
    int _tickCount{0};
};

} // namespace

BOOST_AUTO_TEST_CASE(timer_remove_listener_waits_for_in_flight_callback)
{
    ManualTimer timer;
    BlockingListener listener;
    timer.addListener(listener);

    std::thread notifier([&timer]() { timer.tick(); });
    listener.waitUntilEntered();

    std::atomic<bool> removed{false};
    std::thread remover([&timer, &listener, &removed]() {
        timer.removeListener(listener);
        removed.store(true);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds{20});
    BOOST_CHECK(!removed.load());

    listener.release();
    notifier.join();
    remover.join();
    BOOST_CHECK(removed.load());

    timer.tick();
    BOOST_CHECK_EQUAL(listener.tickCount(), 1);
}

BOOST_AUTO_TEST_CASE(timer_notifies_while_running)
{
    Timer timer;
    TickCounter counter;
    timer.setPeriod(20_ms);
    timer.addListener(counter);
    timer.start();

    std::this_thread::sleep_for(std::chrono::milliseconds{70});

    timer.stop();
    BOOST_CHECK_GE(counter.ticks(), 2);
    BOOST_CHECK_GE(counter.elapsed().toNanoseconds().count(), (40_ms).toNanoseconds().count());
}

BOOST_AUTO_TEST_CASE(timer_stop_suppresses_notifications)
{
    Timer timer;
    TickCounter counter;
    timer.setPeriod(10_ms);
    timer.addListener(counter);
    timer.start();

    std::this_thread::sleep_for(std::chrono::milliseconds{35});
    timer.stop();

    const int ticksAfterStop = counter.ticks();
    std::this_thread::sleep_for(std::chrono::milliseconds{40});
    BOOST_CHECK_EQUAL(counter.ticks(), ticksAfterStop);
}

BOOST_AUTO_TEST_CASE(timer_period_is_configurable)
{
    Timer timer;
    timer.setPeriod(5_ms);
    BOOST_CHECK_GE(timer.period().toNanoseconds().count(), (5_ms).toNanoseconds().count());
}

// Disabled until DrivenTimer is integrated into the timer package.
/*
BOOST_AUTO_TEST_CASE(driven_timer_tick_and_lifecycle)
{
    DrivenTimer timer;
    TickCounter counter;
    timer.addListener(counter);
    timer.setPeriod(10_ms);
    BOOST_CHECK_EQUAL(timer.period().toNanoseconds().count(), (10_ms).toNanoseconds().count());
    BOOST_CHECK(!timer.running());

    timer.tick(10_ms);
    BOOST_CHECK_EQUAL(counter.tickCount.load(), 0);

    timer.start();
    BOOST_CHECK(timer.running());
    timer.tick(10_ms);
    timer.tick(10_ms);
    BOOST_CHECK_EQUAL(counter.tickCount.load(), 2);

    timer.stop();
    BOOST_CHECK(!timer.running());
    timer.tick(10_ms);
    BOOST_CHECK_EQUAL(counter.tickCount.load(), 2);
}
*/
