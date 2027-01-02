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

#include <chrono>

namespace tools::design::time
{

namespace
{

[[nodiscard]] std::int64_t steadyNowNs() noexcept
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

} // namespace

SimpleTimeManager::SimpleTimeManager(std::size_t maxArmed) :
    TimeManagerBase(maxArmed),
    _epochSteadyNs(steadyNowNs())
{
    startWorker("SimpleTimeManager");
}

SimpleTimeManager::SimpleTimeManager(const ApplicationServices& app,
                                     const config::Node& node) :
    TimeManagerBase(node.contains("MaxArmed") ? node["MaxArmed"].value<unsigned int>() : 256u),
    _epochSteadyNs(steadyNowNs())
{
    (void)app;
    startWorker("SimpleTimeManager");
}

SimpleTimeManager::~SimpleTimeManager()
{
    stopWorker();
}

util::chrono::Delay SimpleTimeManager::now() const
{
    return util::chrono::Delay::fromNanoseconds(steadyNowNs() - _epochSteadyNs);
}

void SimpleTimeManager::sleep(util::chrono::Delay delay)
{
    os::thread::Thread::sleep_for(delay);
}

util::chrono::Delay SimpleTimeManager::dueThreshold() const
{
    return now();
}

void SimpleTimeManager::waitForDeadline(std::unique_lock<std::mutex>& lock,
                                        const util::chrono::Delay& deadline)
{
    const auto current = now();
    if (deadline > current)
    {
        (void)(deadline - current).waitOn(_cv, lock);
    }
}

} // namespace tools::design::time

FOUNDATION_FACTORY_REGISTER(tools::design::time::SimpleTimeManager,
                            "tools::design::time::SimpleTimeManager",
                            tools_design_time_SimpleTimeManager)
