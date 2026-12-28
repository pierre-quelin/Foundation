/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "os/socket/Runtime.hpp"
#include "os/socket/UdpSocket.hpp"
#include "util/logger/Logger.hpp"

#include <boost/test/unit_test.hpp>
#include <spdlog/sinks/ostream_sink.h>

#include <array>
#include <cstdint>
#include <memory>
#include <sstream>
#include <string>

namespace
{

using util::logger::Logger;
using util::logger::LogService;

} // namespace

BOOST_AUTO_TEST_CASE(wire_trace_lazy_not_evaluated_below_trace)
{
    std::ostringstream oss;
    auto sink    = std::make_shared<spdlog::sinks::ostream_sink_mt>(oss);
    auto service = std::make_shared<LogService>(util::logger::InitParams{sink});
    Logger log(service, service->allocateUniqueLoggerName("test.wire.lazy"));

    log.setLogLevel(LogService::LogLevel::DEBUG);
    BOOST_TEST(!log.isTraceEnabled());

    int calls = 0;
    log.traceLazy([&]() -> std::string {
        ++calls;
        return "should-not-run";
    });
    BOOST_TEST(calls == 0);
    BOOST_TEST(oss.str().empty());

    log.setLogLevel(LogService::LogLevel::TRACE);
    BOOST_TEST(log.isTraceEnabled());

    log.traceLazy([&]() -> std::string {
        ++calls;
        return "lazy-evaluated";
    });
    BOOST_TEST(calls == 1);
    BOOST_TEST(oss.str().find("lazy-evaluated") != std::string::npos);
}

BOOST_AUTO_TEST_CASE(wire_trace_dump_bounded_at_trace)
{
    std::ostringstream oss;
    auto sink    = std::make_shared<spdlog::sinks::ostream_sink_mt>(oss);
    auto service = std::make_shared<LogService>(util::logger::InitParams{sink});
    Logger log(service, service->allocateUniqueLoggerName("test.wire.dump"));

    std::array<std::uint8_t, 80> payload{};
    for (std::size_t i = 0; i < payload.size(); ++i)
    {
        payload[i] = static_cast<std::uint8_t>(i);
    }

    log.setLogLevel(LogService::LogLevel::DEBUG);
    log.traceWire("TX", payload.data(), payload.size(), 8);
    BOOST_TEST(oss.str().empty());

    log.setLogLevel(LogService::LogLevel::TRACE);
    log.traceWire("TX", nullptr, 4, 8);
    log.traceWire("TX", payload.data(), 0, 8);
    BOOST_TEST(oss.str().empty());

    log.traceWire("TX", payload.data(), payload.size(), 8);
    const std::string truncated = oss.str();
    BOOST_TEST(truncated.find("TX 80B (first 8B):") != std::string::npos);
    BOOST_TEST(truncated.find("...") != std::string::npos);
}

BOOST_AUTO_TEST_CASE(wire_trace_udp_socket_hook)
{
    os::socket::Runtime runtime;
    BOOST_REQUIRE(runtime.isInitialized());

    std::ostringstream oss;
    auto sink    = std::make_shared<spdlog::sinks::ostream_sink_mt>(oss);
    auto service = std::make_shared<LogService>(util::logger::InitParams{sink});
    Logger wireLog(service, service->allocateUniqueLoggerName("test.socket.udp"));

    auto rx = os::socket::UdpSocket::bind(0, std::make_unique<Logger>(wireLog));
    auto tx = os::socket::UdpSocket::open(std::make_unique<Logger>(wireLog));
    if (!rx.valid() || !tx.valid())
    {
        return;
    }

    wireLog.setLogLevel(LogService::LogLevel::DEBUG);
    (void)tx.sendTo("hi", "127.0.0.1", 9);
    BOOST_TEST(oss.str().empty());

    wireLog.setLogLevel(LogService::LogLevel::TRACE);
    (void)tx.sendTo("ok", "127.0.0.1", 9);
    BOOST_TEST(oss.str().find("TX 2B:") != std::string::npos);
}

BOOST_AUTO_TEST_CASE(wire_trace_full_dump_by_default)
{
    std::ostringstream oss;
    auto sink    = std::make_shared<spdlog::sinks::ostream_sink_mt>(oss);
    auto service = std::make_shared<LogService>(util::logger::InitParams{sink});
    Logger log(service, service->allocateUniqueLoggerName("test.wire.full"));

    std::array<std::uint8_t, 80> payload{};
    for (std::size_t i = 0; i < payload.size(); ++i)
    {
        payload[i] = static_cast<std::uint8_t>(i);
    }

    log.setLogLevel(LogService::LogLevel::TRACE);
    log.traceWire("TX", payload.data(), payload.size());

    const std::string output = oss.str();
    BOOST_TEST(output.find("TX 80B:") != std::string::npos);
    BOOST_TEST(output.find("00 01") != std::string::npos);
    BOOST_TEST(output.find("4E 4F") != std::string::npos);
    BOOST_TEST(output.find("...") == std::string::npos);
    BOOST_TEST(output.find('\n') == output.size() - 1);
}

BOOST_AUTO_TEST_CASE(wire_trace_socket_isolation)
{
    os::socket::Runtime runtime;
    BOOST_REQUIRE(runtime.isInitialized());

    std::ostringstream oss;
    auto sink     = std::make_shared<spdlog::sinks::ostream_sink_mt>(oss);
    auto service  = std::make_shared<LogService>(util::logger::InitParams{sink});
    Logger traced(service, service->allocateUniqueLoggerName("sock.a"));
    Logger silenced(service, service->allocateUniqueLoggerName("sock.b"));

    traced.setLogLevel(LogService::LogLevel::TRACE);
    silenced.setLogLevel(LogService::LogLevel::DEBUG);

    auto sockA = os::socket::UdpSocket::open(std::make_unique<Logger>(traced));
    auto sockB = os::socket::UdpSocket::open(std::make_unique<Logger>(silenced));
    if (!sockA.valid() || !sockB.valid())
    {
        return;
    }

    (void)sockA.sendTo("AA", "127.0.0.1", 9);
    (void)sockB.sendTo("BB", "127.0.0.1", 9);

    const std::string out = oss.str();
    BOOST_TEST(out.find("41 41") != std::string::npos);
    BOOST_TEST(out.find("42 42") == std::string::npos);
}
