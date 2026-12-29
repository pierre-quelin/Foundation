/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file Resilience.hpp
 * @brief Transport-agnostic reconnection, timeout, heartbeat, and watchdog primitives.
 */

#pragma once

#include "tools/design/config/Node.hpp"
#include "tools/design/signal/Signal.hpp"
#include "util/chrono/Date.hpp"
#include "util/chrono/Delay.hpp"

#include <cstdint>

namespace tools::design::resilience
{

using namespace util::chrono::literals;

enum class ConnectionState
{
    Connected,
    Disconnected,
    Reconnecting
};

struct ResilienceConfig
{
    util::chrono::Delay reconnectInitial{200_ms};
    util::chrono::Delay reconnectMax{5_s};
    double reconnectBackoff{2.0};
    std::uint32_t maxRetries{0};
    util::chrono::Delay ioTimeout{500_ms};
    util::chrono::Delay heartbeatPeriod{1_s};
    util::chrono::Delay watchdogTimeout{3_s};
};

[[nodiscard]] ResilienceConfig loadResilienceConfig(const tools::design::config::Node& node);

class ReconnectPolicy
{
public:
    explicit ReconnectPolicy(const ResilienceConfig& config = {});

    [[nodiscard]] const ResilienceConfig& config() const noexcept;
    [[nodiscard]] bool shouldRetry(std::uint32_t failedAttempts) const noexcept;
    [[nodiscard]] util::chrono::Delay nextDelay(std::uint32_t failedAttempts) const noexcept;

private:
    ResilienceConfig _config;
};

class ResilienceMonitor
{
public:
    explicit ResilienceMonitor(const ResilienceConfig& config = {},
                               util::chrono::Date now  = util::chrono::Date::now());

    [[nodiscard]] ConnectionState state() const noexcept;
    [[nodiscard]] const ResilienceConfig& config() const noexcept;
    [[nodiscard]] const ReconnectPolicy& policy() const noexcept;
    [[nodiscard]] std::uint32_t failedAttempts() const noexcept;

    void markConnected(util::chrono::Date now = util::chrono::Date::now());
    void markDisconnected(util::chrono::Date now = util::chrono::Date::now());
    [[nodiscard]] bool beginReconnectAttempt(util::chrono::Date now = util::chrono::Date::now());

    void recordActivity(util::chrono::Date now = util::chrono::Date::now()) noexcept;
    void recordHeartbeatSent(util::chrono::Date now = util::chrono::Date::now()) noexcept;

    [[nodiscard]] bool heartbeatDue(util::chrono::Date now = util::chrono::Date::now()) const noexcept;
    [[nodiscard]] bool watchdogExpired(util::chrono::Date now = util::chrono::Date::now()) const noexcept;
    [[nodiscard]] util::chrono::Delay retryDelay() const noexcept;

    tools::design::signal::Signal<void(ConnectionState)> stateChanged;

private:
    void transitionTo(ConnectionState next);

    ResilienceConfig _config;
    ReconnectPolicy _policy;
    ConnectionState _state{ConnectionState::Disconnected};
    std::uint32_t _failedAttempts{0};
    util::chrono::Date _lastActivity;
    util::chrono::Date _lastHeartbeat;
};

} // namespace tools::design::resilience
