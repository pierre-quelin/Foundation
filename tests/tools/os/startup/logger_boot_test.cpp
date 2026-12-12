/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tools/os/startup/LoggerBoot.hpp"

#include <boost/test/unit_test.hpp>

#include <stdexcept>
#include <string>
#include <vector>

namespace
{

using tools::os::startup::LoggerBoot;
using tools::os::startup::makeLoggerBoot;

} // namespace

BOOST_AUTO_TEST_SUITE(logger_boot_suite)

BOOST_AUTO_TEST_CASE(logger_boot_console_and_tcp_tokens)
{
    const LoggerBoot consoleOnly = makeLoggerBoot({"console"});
    BOOST_CHECK_EQUAL(consoleOnly.sinks.size(), 1u);
    BOOST_CHECK(consoleOnly.tcpHubs.empty());

    const LoggerBoot withTcp = makeLoggerBoot({"console", "tcp:29450"});
    BOOST_CHECK_EQUAL(withTcp.sinks.size(), 2u);
    BOOST_CHECK_EQUAL(withTcp.tcpHubs.size(), 1u);
}

BOOST_AUTO_TEST_CASE(logger_boot_rejects_invalid_tokens)
{
    BOOST_CHECK_THROW((void)makeLoggerBoot({"unknown_sink"}), std::runtime_error);
    BOOST_CHECK_THROW((void)makeLoggerBoot({"tcp:"}), std::runtime_error);
    BOOST_CHECK_THROW((void)makeLoggerBoot({"tcp:0"}), std::runtime_error);
    BOOST_CHECK_THROW((void)makeLoggerBoot({"tcp:65535"}), std::runtime_error);
    BOOST_CHECK_THROW((void)makeLoggerBoot({"tcp:notaport"}), std::runtime_error);
}

BOOST_AUTO_TEST_SUITE_END()
