/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file TimeManagerBase.hpp
 * @brief Shared scheduling engine for TimeManager implementations.
 */
#pragma once

#include "os/thread/Thread.h"
#include "tools/design/factory/IObject.hpp"
#include "tools/design/time/ITimeManager.hpp"
#include "util/chrono/Delay.hpp"

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <type_traits>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <unordered_map>
#include <vector>

namespace tools::design::time
{

template <typename TimePoint>
/** @brief CRTP/template base implementing deadline scheduling for @ref tools::design::time::ITimeManager. */
class TimeManagerBase : public tools::design::factory::IObject,
                        public ITimeManager,
                        protected os::thread::Thread
{
public:
    /** @brief TimeManagerBase. */
    explicit TimeManagerBase(std::size_t maxArmed = 256) : _maxArmed(maxArmed) {}
    ~TimeManagerBase() override = default;

    /** @brief arm. */
    void arm(TimeRequest& request) override
    {
        ensureStopped(request);
        ensureHasTarget(request);
        armInternal(request, request.delay());
    }

    /** @brief forceArm. */
    void forceArm(TimeRequest& request) override
    {
        ensureHasTarget(request);
        if (request.isRunning())
        {
            cancel(request);
        }
        else if (request.isSuspended())
        {
            std::lock_guard lock(_mutex);
            auto& slot = _slots[&request];
            ++slot.generation;
            slot.armed = false;
            request.setStatus(TimeRequestStatus::Stopped);
        }
        armInternal(request, request.delay());
    }

    /** @brief cancel. */
    void cancel(TimeRequest& request) override
    {
        std::unique_lock lock(_mutex);
        if (!request.isRunning() && !request.isSuspended())
        {
            throw std::logic_error("ITimeManager::cancel: request not active");
        }
        invalidateAndWait(lock, request, TimeRequestStatus::Stopped);
    }

    /** @brief suspend. */
    void suspend(TimeRequest& request) override
    {
        const TimePoint nowPoint = now();
        std::unique_lock lock(_mutex);

        if (!request.isRunning())
        {
            throw std::logic_error("ITimeManager::suspend: request not running");
        }

        const auto it = _slots.find(&request);
        if (it == _slots.end() || !it->second.armed)
        {
            throw std::logic_error("ITimeManager::suspend: request not armed");
        }

        const auto remaining = computeRemaining(nowPoint, it->second.deadline);
        request.setRemaining(remaining);
        invalidateAndWait(lock, request, TimeRequestStatus::Suspended);
    }

    /** @brief resume. */
    void resume(TimeRequest& request) override
    {
        if (!request.isSuspended())
        {
            throw std::logic_error("ITimeManager::resume: request not suspended");
        }
        ensureHasTarget(request);
        armInternal(request, request.remaining());
    }

protected:
    /** @brief defaultTimePoint. */
    [[nodiscard]] static TimePoint defaultTimePoint() noexcept
    {
        if constexpr (std::is_same_v<TimePoint, std::chrono::steady_clock::time_point>)
        {
            return TimePoint{};
        }
        else
        {
            return util::chrono::Date{std::chrono::system_clock::time_point{}};
        }
    }

    /** @brief addDelay. */
    [[nodiscard]] static TimePoint addDelay(const TimePoint& tp, util::chrono::Delay delay) noexcept
    {
        if constexpr (std::is_same_v<TimePoint, std::chrono::steady_clock::time_point>)
        {
            return tp + delay.toNanoseconds();
        }
        else
        {
            return tp + delay;
        }
    }

    /** @brief Per-request scheduling metadata (deadline, generation, and armed flag). */
    struct Slot
    {
        /** @brief deadline. */
        TimePoint deadline{defaultTimePoint()};
        /** @brief generation. */
        std::uint64_t generation{0};
        /** @brief armed. */
        bool armed{false};
    };

    /** @brief Priority-queue entry ordering armed timeouts by earliest deadline. */
    struct ArmedEntry
    {
        /** @brief request. */
        TimeRequest* request{nullptr};
        /** @brief deadline. */
        TimePoint deadline{defaultTimePoint()};
        /** @brief generation. */
        std::uint64_t generation{0};

        /** @brief Overloaded operator>. */
        [[nodiscard]] bool operator>(const ArmedEntry& other) const noexcept
        {
            return deadline > other.deadline;
        }
    };

    /** @brief now. */
    [[nodiscard]] virtual TimePoint now() const = 0;
    /** @brief dueThreshold. */
    [[nodiscard]] virtual TimePoint dueThreshold() const = 0;
    /** @brief waitForDeadline. */
    virtual void waitForDeadline(std::unique_lock<std::mutex>& lock, const TimePoint& deadline) = 0;

    /** @brief startWorker. */
    void startWorker(const char* name)
    {
        this->setName(name);
        this->start();
    }

    /** @brief stopWorker. */
    void stopWorker()
    {
        {
            std::lock_guard lock(_mutex);
            _quit = true;
            while (!_queue.empty())
            {
                const auto entry = _queue.top();
                _queue.pop();

                const auto it = _slots.find(entry.request);
                if (it != _slots.end() && it->second.armed && it->second.generation == entry.generation)
                {
                    it->second.armed = false;
                    if (entry.request->isRunning() || entry.request->isSuspended())
                    {
                        entry.request->setStatus(TimeRequestStatus::Stopped);
                    }
                }
            }
            _slots.clear();
        }
        _cv.notify_all();
        this->join();
    }

    /** @brief notifyScheduleChanged. */
    void notifyScheduleChanged()
    {
        _cv.notify_all();
    }

    /** @brief isQuitting. */
    [[nodiscard]] bool isQuitting() const noexcept
    {
        return _quit;
    }

    /** @brief _cv. */
    std::condition_variable _cv;

private:
    static inline thread_local TimeManagerBase* g_activeWorker = nullptr;

    [[nodiscard]] static util::chrono::Delay computeRemaining(const TimePoint& nowPoint,
                                                             const TimePoint& deadline)
    {
        if (!(deadline > nowPoint))
        {
            return util::chrono::Delay{std::chrono::nanoseconds{0}};
        }
        if constexpr (std::is_same_v<TimePoint, std::chrono::steady_clock::time_point>)
        {
            return util::chrono::Delay{
                std::chrono::duration_cast<std::chrono::nanoseconds>(deadline - nowPoint)};
        }
        else
        {
            return deadline - nowPoint;
        }
    }

    void invalidateAndWait(std::unique_lock<std::mutex>& lock,
                           TimeRequest& request,
                           TimeRequestStatus nextStatus)
    {
        auto& slot = _slots[&request];
        ++slot.generation;
        slot.armed = false;
        request.setStatus(nextStatus);
        _cv.notify_all();

        if (g_activeWorker != this)
        {
            _doneCv.wait(lock, [this, &request]()
                         { return _inFlightRequest != &request; });
        }
    }

    void enqueueLocked(TimeRequest& request, Slot& slot, const TimePoint& deadline)
    {
        if (_queue.size() >= _maxArmed)
        {
            throw std::runtime_error("TimeManager: timer pool saturated");
        }
        request.attachManager(this);
        request.setStatus(TimeRequestStatus::Running);
        slot.deadline = deadline;
        slot.armed    = true;
        _queue.push(ArmedEntry{&request, deadline, slot.generation});
        _cv.notify_all();
    }

    void armInternal(TimeRequest& request, util::chrono::Delay delay)
    {
        const TimePoint deadline = addDelay(now(), delay);
        std::lock_guard lock(_mutex);
        enqueueLocked(request, _slots[&request], deadline);
    }

    void expireRequest(TimeRequest& request, std::uint64_t generation)
    {
        request.dispatch();

        const TimePoint nextDeadline = addDelay(now(), request.delay());

        std::lock_guard lock(_mutex);
        auto& slot = _slots[&request];
        if (!slot.armed || slot.generation != generation || !request.isRunning())
        {
            return;
        }

        if (request.isRetriggerable())
        {
            enqueueLocked(request, slot, nextDeadline);
            return;
        }

        slot.armed = false;
        request.setStatus(TimeRequestStatus::Stopped);
    }

    void body() override
    {
        struct ActiveWorkerGuard
        {
            explicit ActiveWorkerGuard(TimeManagerBase* self) noexcept { g_activeWorker = self; }
            ~ActiveWorkerGuard() { g_activeWorker = nullptr; }
        } workerGuard{this};

        while (true)
        {
            ArmedEntry entry{};

            {
                std::unique_lock lock(_mutex);

                _cv.wait(lock, [this]()
                         { return _quit || !_queue.empty(); });
                if (_queue.empty())
                {
                    return;
                }

                entry = _queue.top();
                if (entry.deadline > dueThreshold())
                {
                    waitForDeadline(lock, entry.deadline);
                    continue;
                }

                _queue.pop();

                const auto it = _slots.find(entry.request);
                if (it == _slots.end() || !it->second.armed ||
                    it->second.generation != entry.generation || !entry.request->isRunning())
                {
                    continue;
                }

                _inFlightRequest = entry.request;
            }

            struct InFlightGuard
            {
                TimeManagerBase& self;
                ~InFlightGuard()
                {
                    {
                        std::lock_guard lock(self._mutex);
                        self._inFlightRequest = nullptr;
                    }
                    self._doneCv.notify_all();
                }
            } guard{*this};

            expireRequest(*entry.request, entry.generation);
        }
    }

    std::size_t _maxArmed;
    std::mutex _mutex;
    std::condition_variable _doneCv;
    std::priority_queue<ArmedEntry, std::vector<ArmedEntry>, std::greater<>> _queue;
    std::unordered_map<TimeRequest*, Slot> _slots;
    TimeRequest* _inFlightRequest{nullptr};
    bool _quit{false};
};

} // namespace tools::design::time
