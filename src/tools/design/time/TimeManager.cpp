/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/time/ITimeManager.hpp"
#include "os/thread/Thread.h"

#include <chrono>
#include <cstdint>
#include <stdexcept>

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

ITimeManager* activeTimeManager() noexcept
{
    auto* services = design::tryCurrent();
    return services != nullptr ? services->timeManager.get() : nullptr;
}

util::chrono::Delay currentTime() noexcept
{
    if (auto* tm = activeTimeManager(); tm != nullptr)
    {
        return tm->now();
    }
    static const std::int64_t FallbackEpochNs = steadyNowNs();
    return util::chrono::Delay::fromNanoseconds(steadyNowNs() - FallbackEpochNs);
}

void sleepFor(util::chrono::Delay delay)
{
    if (auto* tm = activeTimeManager(); tm != nullptr)
    {
        tm->sleep(delay);
        return;
    }
    os::thread::Thread::sleep_for(delay);
}

void ITimeManager::ensureStopped(const TimeRequest& request)
{
    if (request.isRunning() || request.isSuspended())
    {
        throw std::logic_error("ITimeManager::arm: request not stopped");
    }
}

void ITimeManager::ensureNotRunning(const TimeRequest& request)
{
    if (request.isRunning())
    {
        throw std::logic_error("ITimeManager::arm: request already running");
    }
}

void ITimeManager::ensureHasTarget(const TimeRequest& request)
{
    if (!request.hasTarget())
    {
        throw std::logic_error("ITimeManager::arm: request has no target");
    }
}

} // namespace tools::design::time
