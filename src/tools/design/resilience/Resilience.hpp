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

/** @brief Exponential backoff reconnection, heartbeat, and watchdog monitoring. */
namespace tools::design::resilience
{

using namespace util::chrono::literals;

/** @brief ConnectionState. */
enum class ConnectionState
{
    Connected,
    Disconnected,
    Reconnecting
};

/** @brief Backoff, retry, heartbeat, and watchdog parameters for link resilience. */
struct ResilienceConfig
{
    /** @brief reconnectInitial. */
    util::chrono::Delay reconnectInitial{200_ms};
    /** @brief reconnectMax. */
    util::chrono::Delay reconnectMax{5_s};
    /** @brief reconnectBackoff. */
    double reconnectBackoff{2.0};
    /** @brief maxRetries. */
    std::uint32_t maxRetries{0};
    /** @brief ioTimeout. */
    util::chrono::Delay ioTimeout{500_ms};
    /** @brief heartbeatPeriod. */
    util::chrono::Delay heartbeatPeriod{1_s};
    /** @brief watchdogTimeout. */
    util::chrono::Delay watchdogTimeout{3_s};
};

[[nodiscard]] ResilienceConfig loadResilienceConfig(const tools::design::config::Node& node);

/** @brief Computes bounded exponential backoff delays and retry eligibility. */
class ReconnectPolicy
{
public:
    /** @brief ReconnectPolicy. */
    explicit ReconnectPolicy(const ResilienceConfig& config = {});

    /** @brief config. */
    [[nodiscard]] const ResilienceConfig& config() const noexcept;
    /** @brief shouldRetry. */
    [[nodiscard]] bool shouldRetry(std::uint32_t failedAttempts) const noexcept;
    /** @brief nextDelay. */
    [[nodiscard]] util::chrono::Delay nextDelay(std::uint32_t failedAttempts) const noexcept;

private:
    ResilienceConfig _config;
};

/** @brief Tracks connection state transitions, activity timestamps, heartbeats, and retries. */
class ResilienceMonitor
{
public:
    /** @brief ResilienceMonitor. */
    explicit ResilienceMonitor(const ResilienceConfig& config = {},
                               util::chrono::Date now  = util::chrono::Date::now());

    /** @brief state. */
    [[nodiscard]] ConnectionState state() const noexcept;
    /** @brief config. */
    [[nodiscard]] const ResilienceConfig& config() const noexcept;
    /** @brief policy. */
    [[nodiscard]] const ReconnectPolicy& policy() const noexcept;
    /** @brief failedAttempts. */
    [[nodiscard]] std::uint32_t failedAttempts() const noexcept;

    /** @brief markConnected. */
    void markConnected(util::chrono::Date now = util::chrono::Date::now());
    /** @brief markDisconnected. */
    void markDisconnected(util::chrono::Date now = util::chrono::Date::now());
    /** @brief beginReconnectAttempt. */
    [[nodiscard]] bool beginReconnectAttempt(util::chrono::Date now = util::chrono::Date::now());

    /** @brief recordActivity. */
    void recordActivity(util::chrono::Date now = util::chrono::Date::now()) noexcept;
    /** @brief recordHeartbeatSent. */
    void recordHeartbeatSent(util::chrono::Date now = util::chrono::Date::now()) noexcept;

    /** @brief heartbeatDue. */
    [[nodiscard]] bool heartbeatDue(util::chrono::Date now = util::chrono::Date::now()) const noexcept;
    /** @brief watchdogExpired. */
    [[nodiscard]] bool watchdogExpired(util::chrono::Date now = util::chrono::Date::now()) const noexcept;
    /** @brief retryDelay. */
    [[nodiscard]] util::chrono::Delay retryDelay() const noexcept;

    /** @brief stateChanged. */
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
