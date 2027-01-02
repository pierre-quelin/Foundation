/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file SimpleTimeManager.hpp
 * @brief Autonomous TimeManager — no Timer dependency at instantiation.
 *
 * Breaks the bootstrap dependency: factory can create a TimeManager before
 * ApplicationServices::timer is configured. At boot, replace with
 * TimeManagerByTimer when a shared Timer is injected.
 */
#pragma once

#include "tools/design/time/TimeManagerBase.hpp"

#include <cstddef>
#include <cstdint>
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
 * @brief Default TimeManager for early factory instantiation (no app.timer required).
 */
class SimpleTimeManager : public TimeManagerBase
{
public:
    /** @brief SimpleTimeManager. */
    explicit SimpleTimeManager(std::size_t maxArmed = 256);
    /** @brief SimpleTimeManager. */
    SimpleTimeManager(const ApplicationServices& app, const config::Node& node);

    ~SimpleTimeManager() override;

    [[nodiscard]] util::chrono::Delay now() const override;
    void sleep(util::chrono::Delay delay) override;

protected:
    /** @brief dueThreshold. */
    [[nodiscard]] util::chrono::Delay dueThreshold() const override;
    /** @brief waitForDeadline. */
    void waitForDeadline(std::unique_lock<std::mutex>& lock,
                         const util::chrono::Delay& deadline) override;

private:
    std::int64_t _epochSteadyNs{0};
};

} // namespace tools::design::time
