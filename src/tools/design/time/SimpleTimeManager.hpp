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
#include "util/chrono/Date.hpp"

#include <chrono>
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
 * @brief Default TimeManager for early factory instantiation (no app.timer required).
 */
class SimpleTimeManager : public TimeManagerBase<std::chrono::steady_clock::time_point>
{
public:
    /** @brief SimpleTimeManager. */
    explicit SimpleTimeManager(std::size_t maxArmed = 256);
    /** @brief SimpleTimeManager. */
    SimpleTimeManager(const ApplicationServices& app, const config::Node& node);

    ~SimpleTimeManager() override;

    [[nodiscard]] util::chrono::Date getDate() const override;
    void setDate(util::chrono::Date date) override;
    void sleep(util::chrono::Delay delay) override;

protected:
    /** @brief now. */
    [[nodiscard]] std::chrono::steady_clock::time_point now() const override;
    /** @brief dueThreshold. */
    [[nodiscard]] std::chrono::steady_clock::time_point dueThreshold() const override;
    /** @brief waitForDeadline. */
    void waitForDeadline(std::unique_lock<std::mutex>& lock,
                         const std::chrono::steady_clock::time_point& deadline) override;

private:
    mutable std::mutex _dateMutex;
    util::chrono::Date _epochDate{std::chrono::system_clock::time_point{}};
    std::chrono::steady_clock::time_point _epochSteady{std::chrono::steady_clock::now()};
};

} // namespace tools::design::time
