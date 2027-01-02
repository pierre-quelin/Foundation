/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file ITimeManager.hpp
 * @brief Time manager interface and ambient time service helpers.
 */
#pragma once

#include "tools/design/time/TimeRequest.hpp"
#include "util/chrono/Delay.hpp"

#include <condition_variable>
#include <mutex>

namespace tools::design::time
{

/**
 * @brief Manages armed TimeRequest instances and the monotonic application time base.
 *
 * All functional timeouts, delays, and elapsed-time checks go through ITimeManager
 * (fed by ITimer ticks in TimeManagerByTimer so pausing or swapping the timer
 * scales/freezes application time).
 * Human wall-clock dates belong in util::chrono::Date and util::chrono::Local.
 *
 * Implementations:
 * - SimpleTimeManager — autonomous; factory-instantiable without Timer (bootstrap).
 * - TimeManagerByTimer — advances on ITimer ticks.
 * Owned by ApplicationServices::timeManager at boot.
 */
class ITimeManager
{
public:
    virtual ~ITimeManager() = default;

    /** @brief arm. */
    virtual void arm(TimeRequest& request)     = 0;
    /** @brief forceArm. */
    virtual void forceArm(TimeRequest& request) = 0;
    /** @brief cancel. */
    virtual void cancel(TimeRequest& request)  = 0;
    /** @brief suspend. */
    virtual void suspend(TimeRequest& request) = 0;
    /** @brief resume. */
    virtual void resume(TimeRequest& request)  = 0;

    /** @brief Monotonic elapsed time since TimeManager creation. */
    [[nodiscard]] virtual util::chrono::Delay now() const = 0;

    /**
     * @brief Blocks until monotonic time advances by @p delay.
     *
     * SimpleTimeManager — steady clock since instantiation.
     * TimeManagerByTimer — waits on ITimer ticks (not IThread::sleep_for).
     */
    virtual void sleep(util::chrono::Delay delay) = 0;

protected:
    /** @brief ensureStopped. */
    static void ensureStopped(const TimeRequest& request);
    /** @brief ensureNotRunning. */
    static void ensureNotRunning(const TimeRequest& request);
    /** @brief ensureHasTarget. */
    static void ensureHasTarget(const TimeRequest& request);
    /** @brief attach. */
    static void attach(TimeRequest& request, ITimeManager* manager);
    /** @brief setStatus. */
    static void setStatus(TimeRequest& request, TimeRequestStatus status);
    /** @brief remaining. */
    [[nodiscard]] static util::chrono::Delay remaining(const TimeRequest& request);
    /** @brief setRemaining. */
    static void setRemaining(TimeRequest& request, util::chrono::Delay remaining);
    /** @brief dispatch. */
    static void dispatch(TimeRequest& request);
};

/** @brief Returns the installed ApplicationServices::timeManager, or nullptr if unset. */
[[nodiscard]] ITimeManager* activeTimeManager() noexcept;

/**
 * @brief Returns monotonic time from activeTimeManager(), or an internal steady clock fallback.
 */
[[nodiscard]] util::chrono::Delay currentTime() noexcept;

/**
 * @brief Sleeps via activeTimeManager(), falling back to Thread::sleep_for() when unset.
 */
void sleepFor(util::chrono::Delay delay);

/**
 * @brief Waits on @p cv until @p pred holds or @p timeout elapses on activeTimeManager().
 *
 * Polls in 1 ms slices while a TimeManager is active so paused or scaled ITimer
 * ticks govern deadline expiration. Falls back to Delay::waitOn() when unset.
 */
template <typename Predicate>
bool waitFor(std::condition_variable& cv,
             std::unique_lock<std::mutex>& lock,
             util::chrono::Delay timeout,
             Predicate pred)
{
    if (timeout == util::chrono::Delay::max())
    {
        cv.wait(lock, pred);
        return true;
    }
    auto* tm = activeTimeManager();
    if (tm == nullptr)
    {
        return timeout.waitOn(cv, lock, pred);
    }
    const auto deadline = tm->now() + timeout;
    const auto slice    = util::chrono::Delay::fromMilliseconds(1);
    while (!pred())
    {
        if (tm->now() >= deadline)
        {
            return false;
        }
        const auto remaining = deadline - tm->now();
        (void)(remaining < slice ? remaining : slice).waitOn(cv, lock, pred);
    }
    return true;
}

} // namespace tools::design::time
