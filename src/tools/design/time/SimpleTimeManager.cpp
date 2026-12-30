/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 */

#include "tools/design/time/SimpleTimeManager.hpp"

#include "tools/design/config/Node.hpp"
#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/factory/Register.hpp"

namespace tools::design::time
{

SimpleTimeManager::SimpleTimeManager(std::size_t maxArmed) : TimeManagerBase(maxArmed)
{
    startWorker("SimpleTimeManager");
}

SimpleTimeManager::SimpleTimeManager(const ApplicationServices& app,
                                     const config::Node& node) :
    TimeManagerBase(node.contains("MaxArmed") ? node["MaxArmed"].value<unsigned int>() : 256u)
{
    (void)app;
    startWorker("SimpleTimeManager");
}

SimpleTimeManager::~SimpleTimeManager()
{
    stopWorker();
}

util::chrono::Date SimpleTimeManager::getDate() const
{
    const std::lock_guard lock(_dateMutex);
    const auto elapsed = std::chrono::steady_clock::now() - _epochSteady;
    return _epochDate + util::chrono::Delay{
                            std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed)};
}

void SimpleTimeManager::setDate(util::chrono::Date date)
{
    const std::lock_guard lock(_dateMutex);
    _epochDate   = date;
    _epochSteady = std::chrono::steady_clock::now();
}

void SimpleTimeManager::sleep(util::chrono::Delay delay)
{
    os::thread::Thread::sleep_for(delay);
}

std::chrono::steady_clock::time_point SimpleTimeManager::now() const
{
    return std::chrono::steady_clock::now();
}

std::chrono::steady_clock::time_point SimpleTimeManager::dueThreshold() const
{
    return std::chrono::steady_clock::now();
}

void SimpleTimeManager::waitForDeadline(std::unique_lock<std::mutex>& lock,
                                        const std::chrono::steady_clock::time_point& deadline)
{
    _cv.wait_until(lock, deadline);
}

} // namespace tools::design::time

FOUNDATION_FACTORY_REGISTER(tools::design::time::SimpleTimeManager,
                            "tools::design::time::SimpleTimeManager",
                            tools_design_time_SimpleTimeManager)
