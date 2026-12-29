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
#if !defined(_WIN32)
#include "os/serport/FactorySerport.hpp"
#include "os/serport/Serport.h"
#endif
#include "tools/design/ipc/TransportByMqtt.hpp"
#include "os/socket/TcpSocket.hpp"
#include "os/socket/UdpSocket.hpp"
#include "tools/design/resilience/Resilience.hpp"

#include <boost/test/unit_test.hpp>

#if !defined(_WIN32)
#include <fcntl.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include <string_view>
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

BOOST_AUTO_TEST_CASE(runtime_transports_update_resilience_monitor)
{
    auto udp = os::socket::UdpSocket::open();
    BOOST_REQUIRE(udp.valid());
    udp.close();
    BOOST_CHECK(udp.resilience().state() == ConnectionState::Disconnected);

    char dummy[4]{};
    BOOST_CHECK_EQUAL(udp.recv(dummy, sizeof(dummy)), -1);
    BOOST_CHECK(udp.resilience().state() == ConnectionState::Disconnected);

    auto mqttCfg = createLocalFromString(R"({
      "Mqtt": {
        "Broker": "tcp://127.0.0.1:1883",
        "ClientId": "resilience-test",
        "Resilience": {
          "ReconnectInitial": "2s",
          "ReconnectMax": "12s",
          "IoTimeout": "3s"
        }
      }
    })");
    tools::design::ApplicationServices app;
    tools::design::ipc::TransportByMqtt mqtt(app, mqttCfg->root()["Mqtt"]);
    BOOST_CHECK(mqtt.resilience().config().reconnectInitial == 2_s);
    BOOST_CHECK(mqtt.resilience().config().reconnectMax == 12_s);
    BOOST_CHECK(mqtt.resilience().config().ioTimeout == 3_s);

#if !defined(_WIN32)
    os::serport::Serport missing("/dev/nonexistent_foundation_tty");
    BOOST_CHECK(!missing.isReady());
    BOOST_CHECK(missing.resilience().state() == ConnectionState::Disconnected);

    int master = ::posix_openpt(O_RDWR | O_NOCTTY);
    BOOST_REQUIRE_GE(master, 0);
    BOOST_REQUIRE_EQUAL(::grantpt(master), 0);
    BOOST_REQUIRE_EQUAL(::unlockpt(master), 0);
    const char* slaveName = ::ptsname(master);
    BOOST_REQUIRE(slaveName != nullptr);

    auto serCfg = createLocalFromString(std::string(R"({
      "Port": {
        "DeviceName": ")") + slaveName + R"(",
        "Resilience": {
          "ReconnectInitial": "150ms",
          "MaxRetries": 4
        }
      }
    })");
    os::serport::FactorySerport port(app, serCfg->root()["Port"]);
    BOOST_REQUIRE(port.isReady());
    BOOST_CHECK(port.resilience().state() == ConnectionState::Connected);
    BOOST_CHECK(port.resilience().config().reconnectInitial == 150_ms);
    BOOST_CHECK_EQUAL(port.resilience().config().maxRetries, 4U);

    const char tx[] = "OK";
    const auto wres = port.write(tx, 2U);
    BOOST_CHECK(wres.ok());
    BOOST_CHECK_EQUAL(wres.value, 2U);

    ::close(master);
    const auto failRead = port.read(dummy, sizeof(dummy), 100_ms);
    if (!failRead.ok() && failRead.error == os::serport::SerialError::IoFailure)
    {
        BOOST_CHECK(port.resilience().state() == ConnectionState::Reconnecting);
        BOOST_CHECK_EQUAL(port.resilience().failedAttempts(), 1U);
    }
#endif
}

#if !defined(_WIN32)
BOOST_AUTO_TEST_CASE(tcp_loopback_updates_resilience_activity_and_disconnect)
{
    struct ExposedTcpSocket final : os::socket::TcpSocket
    {
        explicit ExposedTcpSocket(Handle handle) :
            os::socket::TcpSocket(handle)
        {
        }
    };

    int fds[2]{-1, -1};
    BOOST_REQUIRE_EQUAL(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds), 0);

    ExposedTcpSocket sock(fds[0]);
    const int peerFd = fds[1];

    ResilienceConfig cfg;
    cfg.watchdogTimeout = 100_ms;
    const Date past     = Date::now() - 1_s;
    sock.resilience()   = ResilienceMonitor{cfg, past};
    sock.resilience().markConnected(past);
    BOOST_REQUIRE(sock.resilience().watchdogExpired());

    BOOST_REQUIRE(sock.sendAll("PING"));
    BOOST_CHECK(!sock.resilience().watchdogExpired());

    char rxFromSock[4]{};
    BOOST_CHECK_EQUAL(::recv(peerFd, rxFromSock, sizeof(rxFromSock), 0), 4);
    BOOST_CHECK(std::string_view(rxFromSock, 4) == "PING");

    sock.resilience().recordActivity(past);
    BOOST_REQUIRE(sock.resilience().watchdogExpired());

    BOOST_REQUIRE_EQUAL(::send(peerFd, "PONG", 4, 0), 4);
    char rxBuf[4]{};
    BOOST_CHECK_EQUAL(sock.recv(rxBuf, sizeof(rxBuf)), 4);
    BOOST_CHECK(std::string_view(rxBuf, 4) == "PONG");
    BOOST_CHECK(!sock.resilience().watchdogExpired());

    ::close(peerFd);
    BOOST_CHECK_EQUAL(sock.recv(rxBuf, sizeof(rxBuf)), 0);
    BOOST_CHECK(sock.resilience().state() == ConnectionState::Disconnected);
}
#endif

BOOST_AUTO_TEST_SUITE_END()
