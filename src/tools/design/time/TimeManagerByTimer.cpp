/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tools/design/time/TimeManagerByTimer.hpp"

#include "tools/design/config/Node.hpp"
#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/factory/Register.hpp"
#include "util/chrono/Delay.hpp"

#include <stdexcept>

namespace tools::design::time
{

TimeManagerByTimer::TimeManagerByTimer(os::timer::ITimer& timer, std::size_t maxArmed) :
    TimeManagerBase(maxArmed),
    _timer(timer),
    _midIncrement(std::chrono::nanoseconds{0})
{
    refreshMidIncrement();
    _timer.addListener(*this);
    startWorker("TimeManagerByTimer");
}

TimeManagerByTimer::TimeManagerByTimer(const ApplicationServices& app,
                                       const config::Node& node) :
    TimeManagerByTimer(
        ([&app]() -> os::timer::ITimer&
         {
             if (app.timer == nullptr)
             {
                 throw std::logic_error(
                     "TimeManagerByTimer: ApplicationServices::timer not configured");
             }
             return *app.timer;
         }()),
        node.contains("MaxArmed") ? node["MaxArmed"].value<unsigned int>() : 256u)
{
}

TimeManagerByTimer::~TimeManagerByTimer()
{
    stopWorker();
    _timer.removeListener(*this);
}

void TimeManagerByTimer::refreshMidIncrement()
{
    _midIncrement = util::chrono::Delay{_timer.period().toNanoseconds() / 2};
}

util::chrono::Date TimeManagerByTimer::getDate() const
{
    const std::lock_guard lock(_dateMutex);
    return _currentDate;
}

void TimeManagerByTimer::setDate(util::chrono::Date date)
{
    const std::lock_guard lock(_dateMutex);
    _currentDate = date;
    _dateCv.notify_all();
}

void TimeManagerByTimer::sleep(util::chrono::Delay delay)
{
    std::unique_lock lock(_dateMutex);
    const auto deadline = _currentDate + delay;
    _dateCv.wait(lock, [this, deadline]()
                 { return _currentDate >= deadline; });
}

util::chrono::Date TimeManagerByTimer::now() const
{
    return getDate();
}

util::chrono::Date TimeManagerByTimer::dueThreshold() const
{
    return getDate() + _midIncrement;
}

void TimeManagerByTimer::waitForDeadline(std::unique_lock<std::mutex>& lock,
                                         const util::chrono::Date& deadline)
{
    _cv.wait(lock, [this, &deadline]()
             { return isQuitting() || dueThreshold() >= deadline; });
}

void TimeManagerByTimer::onTick(util::chrono::Delay elapsed)
{
    {
        const std::lock_guard lock(_dateMutex);
        _currentDate += elapsed;
        _dateCv.notify_all();
    }
    notifyScheduleChanged();
}

} // namespace tools::design::time

FOUNDATION_FACTORY_REGISTER(tools::design::time::TimeManagerByTimer,
                            "tools::design::time::TimeManagerByTimer",
                            tools_design_time_TimeManagerByTimer)
