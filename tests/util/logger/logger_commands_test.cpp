/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "util/logger/Logger.hpp"
#include "util/logger/LoggerCommands.hpp"
#include "util/logger/LoggerSinks.hpp"
#include "util/logger/StreamText.hpp"

#include <boost/test/unit_test.hpp>

#include <algorithm>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>

namespace
{

using util::logger::Logger;
using util::logger::LogService;
using util::logger::logLevelToString;
using util::logger::loggerHelpText;
using util::logger::normalizeCrLf;
using util::logger::parseLogLevel;
using util::logger::processLoggerCommand;

} // namespace

BOOST_AUTO_TEST_SUITE(logger_commands_suite)

BOOST_AUTO_TEST_CASE(parse_and_format_all_log_levels)
{
    BOOST_CHECK(parseLogLevel("trace") == LogService::LogLevel::TRACE);
    BOOST_CHECK(parseLogLevel("DEBUG") == LogService::LogLevel::DEBUG);
    BOOST_CHECK(parseLogLevel("Info") == LogService::LogLevel::INFO);
    BOOST_CHECK(parseLogLevel("warn") == LogService::LogLevel::WARNING);
    BOOST_CHECK(parseLogLevel("warning") == LogService::LogLevel::WARNING);
    BOOST_CHECK(parseLogLevel("ERROR") == LogService::LogLevel::ERROR);
    BOOST_CHECK(parseLogLevel("critical") == LogService::LogLevel::CRITICAL);
    BOOST_CHECK(parseLogLevel("off") == LogService::LogLevel::OFF);

    BOOST_CHECK_THROW(static_cast<void>(parseLogLevel("bogus")), std::invalid_argument);

    BOOST_CHECK_EQUAL(logLevelToString(LogService::LogLevel::TRACE), "Trace");
    BOOST_CHECK_EQUAL(logLevelToString(LogService::LogLevel::DEBUG), "Debug");
    BOOST_CHECK_EQUAL(logLevelToString(LogService::LogLevel::INFO), "Info");
    BOOST_CHECK_EQUAL(logLevelToString(LogService::LogLevel::WARNING), "Warning");
    BOOST_CHECK_EQUAL(logLevelToString(LogService::LogLevel::ERROR), "Error");
    BOOST_CHECK_EQUAL(logLevelToString(LogService::LogLevel::CRITICAL), "Critical");
    BOOST_CHECK_EQUAL(logLevelToString(LogService::LogLevel::OFF), "Off");
}

BOOST_AUTO_TEST_CASE(process_logger_commands_sll_gll_help)
{
    std::ostringstream oss;
    auto logs = std::make_shared<LogService>(util::logger::InitParams{util::logger::sinks::ostream(oss)});
    Logger modA{logs, "ModA"};
    Logger modB{logs, "ModB"};

    const std::string help = loggerHelpText();
    BOOST_CHECK(help.find("sll") != std::string::npos);
    BOOST_CHECK(help.find("gll") != std::string::npos);
    BOOST_CHECK_EQUAL(processLoggerCommand(*logs, "help"), help);

    BOOST_CHECK(!processLoggerCommand(*logs, "").empty());
    BOOST_CHECK(!processLoggerCommand(*logs, "   ").empty());

    const std::string sllOk = processLoggerCommand(*logs, "sll ModA Debug");
    BOOST_CHECK(sllOk.find("Debug") != std::string::npos);
    BOOST_CHECK(logs->getLogLevel("ModA") == LogService::LogLevel::DEBUG);

    const std::string gllOne = processLoggerCommand(*logs, "gll ModA");
    BOOST_CHECK(gllOne.find("ModA") != std::string::npos);
    BOOST_CHECK(gllOne.find("Debug") != std::string::npos);

    const std::string gllAll = processLoggerCommand(*logs, "gll");
    BOOST_CHECK(gllAll.find("ModA") != std::string::npos);
    BOOST_CHECK(gllAll.find("ModB") != std::string::npos);

    const std::string sllUnknown = processLoggerCommand(*logs, "sll NoSuchMod Info");
    BOOST_CHECK(sllUnknown.find("NoSuchMod") != std::string::npos || !sllUnknown.empty());

    const std::string gllUnknown = processLoggerCommand(*logs, "gll NoSuchMod");
    BOOST_CHECK(!gllUnknown.empty());

    const std::string badArgs = processLoggerCommand(*logs, "sll ModA");
    BOOST_CHECK(!badArgs.empty());

    const std::string badCmd = processLoggerCommand(*logs, "unknown_cmd");
    BOOST_CHECK(!badCmd.empty());

    const auto names = logs->registeredLoggerNames();
    BOOST_CHECK(std::find(names.begin(), names.end(), "ModA") != names.end());
    BOOST_CHECK(std::find(names.begin(), names.end(), "ModB") != names.end());

    BOOST_CHECK_THROW(logs->setLogLevel("Missing", LogService::LogLevel::INFO), std::logic_error);
    BOOST_CHECK_THROW(static_cast<void>(logs->getLogLevel("Missing")), std::logic_error);

    auto def = logs->defaultLogger();
    def.setLogLevel(LogService::LogLevel::TRACE);
    def.log(LogService::LogLevel::INFO, "hello {}", 42);
    BOOST_CHECK(oss.str().find("hello 42") != std::string::npos);
}

BOOST_AUTO_TEST_CASE(normalize_crlf_handles_lf_and_crlf)
{
    BOOST_CHECK_EQUAL(normalizeCrLf(""), "");
    BOOST_CHECK_EQUAL(normalizeCrLf("a\nb\n"), "a\r\nb\r\n");
    BOOST_CHECK_EQUAL(normalizeCrLf("a\r\nb\r\n"), "a\r\nb\r\n");
    BOOST_CHECK_EQUAL(normalizeCrLf("a\nb\r\nc"), "a\r\nb\r\nc");
}

BOOST_AUTO_TEST_SUITE_END()
