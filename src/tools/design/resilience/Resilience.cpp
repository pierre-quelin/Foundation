/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file Resilience.cpp
 */

#include "tools/design/resilience/Resilience.hpp"

#include <algorithm>
#include <cmath>

namespace tools::design::resilience
{

namespace
{

[[nodiscard]] util::chrono::Delay clampNonNegative(util::chrono::Delay delay) noexcept
{
    return delay < 0_ms ? 0_ms : delay;
}

} // namespace

/** @brief loadResilienceConfig. */
ResilienceConfig loadResilienceConfig(const tools::design::config::Node& node)
{
    ResilienceConfig cfg;
    if (!node.is_object() || !node.contains("Resilience"))
    {
        return cfg;
    }

    const auto section   = node["Resilience"];
    cfg.reconnectInitial = clampNonNegative(
        section.value_or<util::chrono::Delay>("ReconnectInitial", cfg.reconnectInitial));
    cfg.reconnectMax = clampNonNegative(
        section.value_or<util::chrono::Delay>("ReconnectMax", cfg.reconnectMax));
    if (cfg.reconnectMax < cfg.reconnectInitial)
    {
        cfg.reconnectMax = cfg.reconnectInitial;
    }

    const double factor  = section.value_or<double>("ReconnectBackoff", cfg.reconnectBackoff);
    cfg.reconnectBackoff = (std::isfinite(factor) && factor >= 1.0) ? factor : 1.0;

    const int retries = section.value_or<int>("MaxRetries", static_cast<int>(cfg.maxRetries));
    cfg.maxRetries    = static_cast<std::uint32_t>(std::max(0, retries));

    cfg.ioTimeout = clampNonNegative(
        section.value_or<util::chrono::Delay>("IoTimeout", cfg.ioTimeout));
    cfg.heartbeatPeriod = clampNonNegative(
        section.value_or<util::chrono::Delay>("Heartbeat", cfg.heartbeatPeriod));
    cfg.watchdogTimeout = clampNonNegative(
        section.value_or<util::chrono::Delay>("WatchdogTimeout", cfg.watchdogTimeout));
    return cfg;
}

ReconnectPolicy::ReconnectPolicy(const ResilienceConfig& config) :
    _config(config)
{
    _config.reconnectInitial = clampNonNegative(_config.reconnectInitial);
    _config.reconnectMax     = clampNonNegative(_config.reconnectMax);
    if (_config.reconnectMax < _config.reconnectInitial)
    {
        _config.reconnectMax = _config.reconnectInitial;
    }
    if (!std::isfinite(_config.reconnectBackoff) || _config.reconnectBackoff < 1.0)
    {
        _config.reconnectBackoff = 1.0;
    }
}

const ResilienceConfig& ReconnectPolicy::config() const noexcept
{
    return _config;
}

bool ReconnectPolicy::shouldRetry(std::uint32_t failedAttempts) const noexcept
{
    return _config.maxRetries == 0 || failedAttempts < _config.maxRetries;
}

util::chrono::Delay ReconnectPolicy::nextDelay(std::uint32_t failedAttempts) const noexcept
{
    const double base   = static_cast<double>(_config.reconnectInitial.toNanoseconds().count());
    const double cap    = static_cast<double>(_config.reconnectMax.toNanoseconds().count());
    const double scaled = base * std::pow(_config.reconnectBackoff, static_cast<double>(failedAttempts));
    if (!std::isfinite(scaled) || scaled >= cap)
    {
        return _config.reconnectMax;
    }
    return util::chrono::Delay{std::chrono::nanoseconds{static_cast<std::int64_t>(std::llround(scaled))}};
}

ResilienceMonitor::ResilienceMonitor(const ResilienceConfig& config, util::chrono::Date now) :
    _config(config),
    _policy(config),
    _lastActivity(now),
    _lastHeartbeat(now)
{
}

ConnectionState ResilienceMonitor::state() const noexcept
{
    return _state;
}

const ResilienceConfig& ResilienceMonitor::config() const noexcept
{
    return _policy.config();
}

const ReconnectPolicy& ResilienceMonitor::policy() const noexcept
{
    return _policy;
}

std::uint32_t ResilienceMonitor::failedAttempts() const noexcept
{
    return _failedAttempts;
}

void ResilienceMonitor::transitionTo(ConnectionState next)
{
    if (_state == next)
    {
        return;
    }
    _state = next;
    stateChanged(next);
}

void ResilienceMonitor::markConnected(util::chrono::Date now)
{
    _failedAttempts = 0;
    _lastActivity   = now;
    _lastHeartbeat  = now;
    transitionTo(ConnectionState::Connected);
}

void ResilienceMonitor::markDisconnected([[maybe_unused]] util::chrono::Date now)
{
    transitionTo(ConnectionState::Disconnected);
}

bool ResilienceMonitor::beginReconnectAttempt([[maybe_unused]] util::chrono::Date now)
{
    if (!_policy.shouldRetry(_failedAttempts))
    {
        transitionTo(ConnectionState::Disconnected);
        return false;
    }
    ++_failedAttempts;
    transitionTo(ConnectionState::Reconnecting);
    return true;
}

void ResilienceMonitor::recordActivity(util::chrono::Date now) noexcept
{
    _lastActivity = now;
}

void ResilienceMonitor::recordHeartbeatSent(util::chrono::Date now) noexcept
{
    _lastHeartbeat = now;
}

bool ResilienceMonitor::heartbeatDue(util::chrono::Date now) const noexcept
{
    const auto period = _policy.config().heartbeatPeriod;
    if (_state != ConnectionState::Connected || period <= 0_ms)
    {
        return false;
    }
    return now.since(_lastHeartbeat) >= period;
}

bool ResilienceMonitor::watchdogExpired(util::chrono::Date now) const noexcept
{
    const auto timeout = _policy.config().watchdogTimeout;
    if (_state != ConnectionState::Connected || timeout <= 0_ms)
    {
        return false;
    }
    return now.since(_lastActivity) >= timeout;
}

util::chrono::Delay ResilienceMonitor::retryDelay() const noexcept
{
    const std::uint32_t idx = _failedAttempts > 0 ? (_failedAttempts - 1U) : 0U;
    return _policy.nextDelay(idx);
}

} // namespace tools::design::resilience
