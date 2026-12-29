/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file resilience_test.cpp
 */

#include "tools/design/config/Config.hpp"
#include "tools/design/resilience/Resilience.hpp"

#include <boost/test/unit_test.hpp>

#include <vector>

namespace
{

using namespace util::chrono::literals;
using tools::design::config::createLocalFromString;
using tools::design::resilience::ConnectionState;
using tools::design::resilience::loadResilienceConfig;
using tools::design::resilience::ReconnectPolicy;
using tools::design::resilience::ResilienceConfig;
using tools::design::resilience::ResilienceMonitor;
using util::chrono::Date;

} // namespace

BOOST_AUTO_TEST_SUITE(resilience_suite)

BOOST_AUTO_TEST_CASE(loads_config_and_computes_capped_exponential_backoff)
{
    auto center = createLocalFromString(R"({
      "SerialLink": {
        "Resilience": {
          "ReconnectInitial": "100ms",
          "ReconnectMax": "350ms",
          "ReconnectBackoff": 2.0,
          "MaxRetries": 3,
          "IoTimeout": "250ms",
          "Heartbeat": "500ms",
          "WatchdogTimeout": "1500ms"
        }
      }
    })");

    const auto cfg = loadResilienceConfig(center->root()["SerialLink"]);
    BOOST_CHECK(cfg.reconnectInitial == 100_ms);
    BOOST_CHECK(cfg.reconnectMax == 350_ms);
    BOOST_CHECK_CLOSE(cfg.reconnectBackoff, 2.0, 1e-6);
    BOOST_CHECK_EQUAL(cfg.maxRetries, 3U);
    BOOST_CHECK(cfg.ioTimeout == 250_ms);
    BOOST_CHECK(cfg.heartbeatPeriod == 500_ms);
    BOOST_CHECK(cfg.watchdogTimeout == 1500_ms);

    ReconnectPolicy policy(cfg);
    BOOST_CHECK(policy.nextDelay(0) == 100_ms);
    BOOST_CHECK(policy.nextDelay(1) == 200_ms);
    BOOST_CHECK(policy.nextDelay(2) == 350_ms);
    BOOST_CHECK(policy.shouldRetry(2));
    BOOST_CHECK(!policy.shouldRetry(3));
}

BOOST_AUTO_TEST_CASE(monitor_tracks_transitions_heartbeats_and_watchdog)
{
    ResilienceConfig cfg;
    cfg.reconnectInitial = 100_ms;
    cfg.reconnectMax     = 400_ms;
    cfg.reconnectBackoff = 2.0;
    cfg.maxRetries       = 2;
    cfg.heartbeatPeriod  = 500_ms;
    cfg.watchdogTimeout  = 1200_ms;

    const Date t0 = Date::now();
    ResilienceMonitor mon(cfg, t0);

    std::vector<ConnectionState> seen;
    auto conn = mon.stateChanged.connect([&](ConnectionState st) { seen.push_back(st); });

    mon.markConnected(t0);
    BOOST_CHECK(!mon.heartbeatDue(t0 + 499_ms));
    BOOST_CHECK(mon.heartbeatDue(t0 + 500_ms));
    mon.recordHeartbeatSent(t0 + 500_ms);
    BOOST_CHECK(!mon.heartbeatDue(t0 + 999_ms));

    BOOST_CHECK(!mon.watchdogExpired(t0 + 1199_ms));
    BOOST_CHECK(mon.watchdogExpired(t0 + 1200_ms));
    mon.recordActivity(t0 + 1100_ms);
    BOOST_CHECK(!mon.watchdogExpired(t0 + 1200_ms));

    mon.markDisconnected(t0 + 2_s);
    BOOST_CHECK(mon.beginReconnectAttempt(t0 + 2_s));
    BOOST_CHECK(mon.retryDelay() == 100_ms);
    BOOST_CHECK(mon.beginReconnectAttempt(t0 + 3_s));
    BOOST_CHECK(mon.retryDelay() == 200_ms);
    BOOST_CHECK(!mon.beginReconnectAttempt(t0 + 4_s));
    BOOST_CHECK(mon.state() == ConnectionState::Disconnected);

    BOOST_REQUIRE_EQUAL(seen.size(), 4U);
    BOOST_CHECK(seen[0] == ConnectionState::Connected);
    BOOST_CHECK(seen[1] == ConnectionState::Disconnected);
    BOOST_CHECK(seen[2] == ConnectionState::Reconnecting);
    BOOST_CHECK(seen[3] == ConnectionState::Disconnected);

    (void)conn;
}

BOOST_AUTO_TEST_SUITE_END()
