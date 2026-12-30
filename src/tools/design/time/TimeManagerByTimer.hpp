/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file TimeManagerByTimer.hpp
 * @brief TimeManager driven by periodic ITimer ticks.
 */
#pragma once

#include "os/timer/ITimer.h"
#include "tools/design/time/TimeManagerBase.hpp"

#include <condition_variable>
#include <cstddef>
#include <mutex>

namespace tools::design
{
struct ApplicationServices;
}

namespace tools::design::config
{
class Node;
}

namespace tools::design::time
{

/**
 * @brief Production TimeManager — functional time advances on ITimer ticks.
 */
class TimeManagerByTimer : public TimeManagerBase<util::chrono::Date>,
                           private os::timer::ITimerListener
{
public:
    /** @brief TimeManagerByTimer. */
    explicit TimeManagerByTimer(os::timer::ITimer& timer, std::size_t maxArmed = 256);
    /** @brief TimeManagerByTimer. */
    TimeManagerByTimer(const ApplicationServices& app, const config::Node& node);

    ~TimeManagerByTimer() override;

    [[nodiscard]] util::chrono::Date getDate() const override;
    void setDate(util::chrono::Date date) override;
    void sleep(util::chrono::Delay delay) override;

protected:
    /** @brief now. */
    [[nodiscard]] util::chrono::Date now() const override;
    /** @brief dueThreshold. */
    [[nodiscard]] util::chrono::Date dueThreshold() const override;
    /** @brief waitForDeadline. */
    void waitForDeadline(std::unique_lock<std::mutex>& lock,
                         const util::chrono::Date& deadline) override;

private:
    void onTick(util::chrono::Delay elapsed) override;
    void refreshMidIncrement();

    os::timer::ITimer& _timer;
    util::chrono::Delay _midIncrement{std::chrono::nanoseconds{0}};

    mutable std::mutex _dateMutex;
    std::condition_variable _dateCv;
    util::chrono::Date _currentDate{std::chrono::system_clock::time_point{}};
};

} // namespace tools::design::time
