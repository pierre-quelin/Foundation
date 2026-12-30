/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file EventScheduler.hpp
 * @brief FIFO event scheduler on a dedicated thread (Foundation Phase 3).
 */
#pragma once

#include "tools/design/factory/IObject.hpp"
#include "os/thread/Thread.h"
#include "util/chrono/Delay.hpp"

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <functional>
#include <future>
#include <mutex>
#include <string>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>

namespace tools::design::config
{
class Node;
}

namespace tools::design
{
struct ApplicationServices;
}

namespace tools::design::scheduler
{

/**
 * @brief Serializes asynchronous work (state-machine events, handlers) on a dedicated thread.
 *
 * Call start() then schedule() from any thread. The destructor stops and joins
 * the worker before destroying scheduler state.
 *
 * @note When @c maxPending() tasks are already queued, schedule() throws
 *       std::runtime_error (back-pressure). Call synchronise() or increase
 *       MaxEventCount before posting more work.
 */
class EventScheduler : public tools::design::factory::IObject, public os::thread::Thread
{
public:
    /** @brief EventScheduler. */
    explicit EventScheduler(std::size_t maxPending = 256, const std::string& name = "EventScheduler");
    /** @brief EventScheduler. */
    EventScheduler(const tools::design::ApplicationServices& app,
                   const tools::design::config::Node& node);
    ~EventScheduler() override;

    EventScheduler(const EventScheduler&)            = delete;
    EventScheduler& operator=(const EventScheduler&) = delete;
    EventScheduler(EventScheduler&&)                 = delete;
    EventScheduler& operator=(EventScheduler&&)      = delete;

    using Thread::start;

    template <typename F>
    /** @brief schedule. */
    void schedule(F&& work)
    {
        enqueue(std::function<void()>(std::forward<F>(work)));
    }

    /** @brief Schedules a call to @p obj.*method with bound arguments. */
    template <typename C, typename M, typename... Args>
    void schedule(M C::* method, C& obj, Args&&... args)
    {
        enqueue([&, method, bound = std::make_tuple(std::forward<Args>(args)...)]() mutable
                { std::apply(
                      [&](auto&&... a)
                      { (obj.*method)(std::forward<decltype(a)>(a)...); },
                      bound); });
    }

    /**
     * @brief Waits until the queue is empty and no callback is running.
     * @return false on timeout.
     */
    [[nodiscard]] bool synchronise(util::chrono::Delay timeout = util::chrono::Delay::max());

    /** @brief Stops accepting work and ends the worker loop. */
    void quit();

    /** @brief maxPending. */
    [[nodiscard]] std::size_t maxPending() const noexcept { return _maxPending; }

    /** @brief Returns true when called from this scheduler's worker thread. */
    [[nodiscard]] bool isCurrentThread() const noexcept;

    /**
     * @brief Executes @p work synchronously on the scheduler thread.
     *
     * Runs inline if already on the worker thread (preventing self-deadlock),
     * otherwise schedules and blocks until completion.
     */
    template <typename F>
    auto invoke(F&& work) -> std::invoke_result_t<F>
    {
        using R = std::invoke_result_t<F>;
        if (isCurrentThread())
        {
            return std::forward<F>(work)();
        }

        std::promise<R> done;
        auto fut = done.get_future();
        schedule([fn = std::forward<F>(work), &done]() mutable
                 {
                     try
                     {
                         if constexpr (std::is_void_v<R>)
                         {
                             fn();
                             done.set_value();
                         }
                         else
                         {
                             done.set_value(fn());
                         }
                     }
                     catch (...)
                     {
                         done.set_exception(std::current_exception());
                     }
                 });
        return fut.get();
    }

protected:
    void body() override;

private:
    void enqueue(std::function<void()> task);

    [[nodiscard]] bool isDrained() const
    {
        return _queue.empty() && !_processing;
    }

    std::size_t _maxPending;
    mutable std::mutex _mutex;
    std::condition_variable _cv;
    std::deque<std::function<void()>> _queue;
    bool _quit{false};
    bool _processing{false};
    std::atomic<std::thread::id> _workerThreadId{};
};

} // namespace tools::design::scheduler
